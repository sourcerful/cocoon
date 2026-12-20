/// @file
/// Parent side: start the container and wait for it.

#include "cocoon/container.hpp"

#include <fcntl.h>        // O_CLOEXEC
#include <linux/sched.h>  // clone_args
#include <sched.h>        // clone(), CLONE_*
#include <sys/syscall.h>  // SYS_clone3
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <new>
#include <stdexcept>
#include <system_error>
#include <utility>
#include <vector>

#include "cocoon/cgroup.hpp"
#include "cocoon/child_stack.hpp"
#include "cocoon/error.hpp"
#include "cocoon/rootfs.hpp"
#include "cocoon/utils/fd.hpp"
#include "cocoon/utils/scope_guard.hpp"

namespace cocoon {

namespace {

/// New PID, mount, UTS (hostname), IPC and network namespaces for the child.
constexpr std::uint64_t kNamespaceFlags =
    CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWNET;
constexpr std::size_t kChildStackSize = static_cast<std::size_t>(1024 * 1024);
/// Exit code when the child fails before exec, like Docker's "the runtime itself failed".
constexpr int kSetupFailed = 125;
/// Exit code when exec fails, like a shell's "command not found".
constexpr int kExecFailed = 127;
/// The container's PATH, Docker's default. The host's PATH may not fit the rootfs.
constexpr const char* kDefaultPath = "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin";

/// The child's work, shared by both creation paths: wait to be put in the cgroup (clone path
/// only), enter a cgroup namespace rooted at that cgroup, set the hostname, enter the rootfs, then
/// become the command.
/// Never returns and never throws: nobody in the child would catch it. Errors go to stderr and
/// end the child with kSetupFailed or kExecFailed.
/// @param sync_read   the sync pipe's read end, or -1 when there is none (clone3 path)
/// @param sync_write  its write end, or -1
[[noreturn]] void ChildMain(const ContainerConfig& cfg, int sync_read = -1,
                            int sync_write = -1) noexcept {
  if (sync_read >= 0) {
    // drop our copy of the write end, or read() never sees EOF if the parent dies
    close(sync_write);

    // one byte means "you're in the cgroup". EOF means the parent failed or died: don't run
    // the command without its limits.
    char proceed = 0;
    if (read(sync_read, &proceed, 1) != 1) {
      fprintf(stderr, "cocoon: parent failed before the container was set up\n");
      _exit(kSetupFailed);
    }
    close(sync_read);
  }

  // we're in our cgroup now, so it becomes the namespace's root: /proc/self/cgroup shows "0::/"
  // and the host's cgroup tree stays hidden
  if (unshare(CLONE_NEWCGROUP) < 0) {
    perror("unshare(CLONE_NEWCGROUP)");
    _exit(kSetupFailed);
  }

  if (sethostname(cfg.hostname.data(), cfg.hostname.size()) < 0) {
    perror("sethostname");
    _exit(kSetupFailed);
  }

  // ChildMain can't let an exception out, but it can catch one
  try {
    enter_rootfs(cfg.rootfs);
  } catch (const std::exception& e) {
    fprintf(stderr, "cocoon: %s\n", e.what());
    _exit(kSetupFailed);
  }

  // start from an empty environment, so nothing leaks in from the host
  if (clearenv() != 0) {
    fprintf(stderr, "cocoon: clearenv failed\n");
    _exit(kSetupFailed);
  }
  const std::array<std::pair<const char*, const char*>, 3> env{{
      {"PATH", kDefaultPath},
      {"HOME", "/root"},
      {"HOSTNAME", cfg.hostname.c_str()},
  }};
  for (const auto& [name, value] : env) {
    if (setenv(name, value, 1) < 0) {
      const int err = errno;
      fprintf(stderr, "cocoon: setenv %s: %s\n", name, strerror(err));
      _exit(kSetupFailed);
    }
  }
  // then the user's --env entries, which win over the defaults. putenv keeps the pointer
  // instead of copying, which is fine: cfg outlives everything until exec, and is never written.
  for (const auto& entry : cfg.env) {
    if (putenv(const_cast<char*>(entry.c_str())) != 0) {
      const int err = errno;
      fprintf(stderr, "cocoon: putenv %s: %s\n", entry.c_str(), strerror(err));
      _exit(kSetupFailed);
    }
  }

  // execvp wants one pointer per argument(array of strings), ending with nullptr.
  std::vector<char*> argv;
  try {
    for (const auto& arg : cfg.command) {
      argv.emplace_back(const_cast<char*>(arg.c_str()));
    }
    argv.emplace_back(nullptr);
  } catch (const std::bad_alloc& e) {
    fprintf(stderr, "cocoon: %s\n", e.what());
    _exit(kSetupFailed);
  }

  execvp(argv[0], argv.data());
  perror("execvp");  // only reached if exec failed
  _exit(kExecFailed);
}

/// What clone() hands the child through its void*.
struct ChildArgs {
  const ContainerConfig* cfg;
  int sync_read;
  int sync_write;
};

/// clone() calls an int(void*), so this turns the void* back into the child's arguments.
int CloneTrampoline(void* arg) noexcept {
  const auto* args = static_cast<const ChildArgs*>(arg);
  ChildMain(*args->cfg, args->sync_read, args->sync_write);
}

/// Starts the child with the raw clone3 syscall (glibc has no wrapper). It needs no stack:
/// without CLONE_VM the child runs on its own copy of ours. CLONE_INTO_CGROUP creates it
/// inside @p cgroup, so it never runs without its limits.
/// Flow:
/// 1. Create clone_args struct (comes from linux/sched.h),
///    sets it's flags - namespace flags + CLONE_INTO_CGROUP (only supported since kernel 5.7)
/// 2. calls clone3 syscall, since clone3 doesn't have a libc wrapper.
/// 3. child process calls ChildMain upon creation, being already created with a cgroup, skipping
///    the pipe sync usage.
/// @throws std::system_error if clone3 fails (EINVAL if the kernel lacks CLONE_INTO_CGROUP)
pid_t CreateWithClone3(const ContainerConfig& cfg, const CgroupScope& cgroup) {
  clone_args args{};
  args.flags = kNamespaceFlags | CLONE_INTO_CGROUP;
  args.exit_signal = SIGCHLD;  // so waitpid() sees it as a normal child
  args.cgroup = static_cast<std::uint64_t>(cgroup.fd());

  long pid = syscall(SYS_clone3, &args, sizeof(args));
  if (pid < 0) {
    cocoon::throw_system_error("clone3");
  }
  if (pid == 0) {
    ChildMain(cfg);  // we're the child
  }
  return static_cast<pid_t>(pid);
}

/// Starts the child with glibc's clone(), which needs a stack for the child.
/// The stack is unmapped when this returns, but only in the parent: the child has its own copy.
/// The child waits on a sync pipe until the parent has moved it into @p cgroup.
/// Flow:
/// 1. Create the sync pipe between father and child using pipe2() syscall
/// 2. Put the created fds into a RAII managed object, for safety.
/// 3. Create child process stack since libc clone() requires it.
/// 4. Create the child process using clone() in new namespaces and pass it configurations and
/// pipe's fds.
///    It works by using an own made "CloneTrampoline" function, since clone expects void*, and
///    "ChildMain" is being used by both clone3 and clone.
/// 5. Close read fd of the pipe, since it's for the child process, use ScopeGuard to protect and
/// possible
///    errors, if they rise, kill child process and wait.
/// 6. Add child process to pre created cgroup, and alert the child it can proceed. disarm the scope
/// guard.
/// @throws std::system_error if clone, the pipe or the cgroup move fails; the child is killed
///   and reaped then
pid_t CreateWithClone(const ContainerConfig& cfg, const CgroupScope& cgroup) {
  std::array<int, 2> fds{};
  if (pipe2(fds.data(), O_CLOEXEC) < 0) {
    cocoon::throw_system_error("pipe2");
  }
  UniqueFd sync_read(fds[0]);
  UniqueFd sync_write(fds[1]);

  ChildStack stack(kChildStackSize);
  ChildArgs args{&cfg, sync_read.get(), sync_write.get()};
  pid_t pid = clone(CloneTrampoline, stack.top(), kNamespaceFlags | SIGCHLD, &args);
  if (pid < 0) {
    cocoon::throw_system_error("clone");
  }
  // if anything below throws, don't leave the child blocked on the pipe forever
  ScopeGuard reap([&] {
    kill(pid, SIGKILL);
    waitpid(pid, nullptr, 0);
  });

  // close read end of pipe for father process
  sync_read.reset();

  cgroup.add_process(pid);
  if (write(sync_write.get(), "x", 1) != 1) {
    cocoon::throw_system_error("write sync pipe");
  }
  reap.disarm();
  return pid;
}

/// Turns waitpid's status into one exit code, the way a shell does.
/// @return the exit code if the child exited, or 128 + N if signal N killed it
int ExitCode(int status) {
  if (WIFEXITED(status)) {
    return WEXITSTATUS(status);
  }
  if (WIFSIGNALED(status)) {
    return 128 + WTERMSIG(status);  // 128 is the first bit of the signal bit area
  }

  // stopped/continued only show up with WUNTRACED/WCONTINUED, which we never pass
  throw std::logic_error("waitpid: child neither exited nor was killed");
}

}  // namespace

int run_container(const ContainerConfig& cfg, ChildCreationMethod method) {
  // made before the child, removed after it's reaped (destroyed after waitpid below)
  CgroupScope cgroup(cfg);
  pid_t pid = 0;

  if (method == ChildCreationMethod::kClone) {
    pid = CreateWithClone(cfg, cgroup);
  } else {
    try {
      pid = CreateWithClone3(cfg, cgroup);
    } catch (const std::system_error& e) {
      // ENOSYS: kernel older than 5.3. EPERM: some seccomp filters block clone3.
      // E2BIG or EINVAL: clone3 exists but CLONE_INTO_CGROUP doesn't (kernel 5.3 to 5.6). Those
      // kernels see a clone_args bigger than they know, with the cgroup field set, as E2BIG.
      int err = e.code().value();
      bool fall_back = method == ChildCreationMethod::kAuto &&
                       (err == ENOSYS || err == EPERM || err == E2BIG || err == EINVAL);
      if (!fall_back) {
        throw;  // throw current catched exception
      }
      // retry clone with glibc clone() wrapper
      pid = CreateWithClone(cfg, cgroup);
    }
  }

  int status = 0;
  if (waitpid(pid, &status, 0) < 0) {
    cocoon::throw_system_error("waitpid");
  }
  return ExitCode(status);
}

}  // namespace cocoon
