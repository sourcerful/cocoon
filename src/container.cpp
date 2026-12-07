/// @file
/// Parent side: start the container and wait for it.

#include "cocoon/container.hpp"

#include <linux/sched.h>  // clone_args
#include <sched.h>        // clone(), CLONE_*
#include <sys/syscall.h>  // SYS_clone3
#include <sys/wait.h>
#include <unistd.h>

#include <array>
#include <cerrno>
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

#include "cocoon/child_stack.hpp"
#include "cocoon/error.hpp"
#include "cocoon/rootfs.hpp"

namespace cocoon {

namespace {

/// New PID, mount, UTS (hostname), IPC and network namespaces for the child.
constexpr std::uint64_t kNamespaceFlags =
    CLONE_NEWPID | CLONE_NEWNS | CLONE_NEWUTS | CLONE_NEWIPC | CLONE_NEWNET;
constexpr std::size_t kChildStackSize = 1024 * 1024;
/// Exit code when the child fails before exec, like Docker's "the runtime itself failed".
constexpr int kSetupFailed = 125;
/// Exit code when exec fails, like a shell's "command not found".
constexpr int kExecFailed = 127;
/// The container's PATH, Docker's default. The host's PATH may not fit the rootfs.
constexpr const char* kDefaultPath = "/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin";

/// The child's work, shared by both creation paths: set the hostname, enter the rootfs, then
/// become the command.
/// Never returns and never throws: nobody in the child would catch it. Errors go to stderr and
/// end the child with kSetupFailed or kExecFailed.
[[noreturn]] void ChildMain(const ContainerConfig& cfg) noexcept {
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

/// clone() calls an int(void*), so this turns the void* back into the config.
int CloneTrampoline(void* arg) noexcept { ChildMain(*static_cast<const ContainerConfig*>(arg)); }

/// Starts the child with the raw clone3 syscall (glibc has no wrapper). It needs no stack:
/// without CLONE_VM the child runs on its own copy of ours.
/// @throws std::system_error if clone3 fails
pid_t CreateWithClone3(const ContainerConfig& cfg) {
  clone_args args{};
  args.flags = kNamespaceFlags;
  args.exit_signal = SIGCHLD;  // so waitpid() sees it as a normal child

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
/// @throws std::system_error if clone fails
pid_t CreateWithClone(const ContainerConfig& cfg) {
  ChildStack stack(kChildStackSize);
  // clone() takes a void*; the child only reads the config, so dropping const is safe
  pid_t pid = clone(CloneTrampoline, stack.top(), kNamespaceFlags | SIGCHLD,
                    const_cast<ContainerConfig*>(&cfg));
  if (pid < 0) {
    cocoon::throw_system_error("clone");
  }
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
  pid_t pid = 0;

  if (method == ChildCreationMethod::kClone) {
    pid = CreateWithClone(cfg);
  } else {
    try {
      pid = CreateWithClone3(cfg);
    } catch (const std::system_error& e) {
      // ENOSYS: kernel older than 5.3. EPERM: some seccomp filters block clone3.
      int err = e.code().value();
      bool fall_back = method == ChildCreationMethod::kAuto && (err == ENOSYS || err == EPERM);
      if (!fall_back) {
        throw;  // throw current catched exception
      }
      // retry clone with glibc clone() wrapper
      pid = CreateWithClone(cfg);
    }
  }

  int status = 0;
  if (waitpid(pid, &status, 0) < 0) {
    cocoon::throw_system_error("waitpid");
  }
  return ExitCode(status);
}

}  // namespace cocoon
