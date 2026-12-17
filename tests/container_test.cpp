#include "cocoon/container.hpp"

#include <gtest/gtest.h>
#include <unistd.h>

#include <algorithm>
#include <array>
#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "cocoon/utils/scope_guard.hpp"

using cocoon::ChildCreationMethod;

namespace {

// Every test runs once per creation method, so both clone3 and the clone fallback are covered.
// Namespaces need root, and the container needs the Alpine rootfs, so the tests skip without
// either.
class RunContainer : public testing::TestWithParam<ChildCreationMethod> {
 protected:
  void SetUp() override {
    if (geteuid() != 0) {
      GTEST_SKIP() << "needs root: sudo ./build/tests/cocoon_tests";
    }
    if (!std::filesystem::is_directory(COCOON_ROOTFS_DIR)) {
      GTEST_SKIP() << "needs the rootfs: ./scripts/setup_rootfs.sh";
    }
  }

  // every container runs in the Alpine rootfs
  static int Run(cocoon::ContainerConfig cfg) {
    cfg.rootfs = COCOON_ROOTFS_DIR;
    return cocoon::run_container(cfg, GetParam());
  }

  static int RunShell(const std::string& script) {
    cocoon::ContainerConfig cfg;
    cfg.command = {"/bin/sh", "-c", script};
    return Run(cfg);
  }

  // Runs the container with its stdout going into a pipe, and returns what it printed. The child
  // inherits fd 1, so pointing fd 1 at the pipe is enough. Output must fit in the pipe buffer
  // (64 KiB), since nobody reads it until the container exits.
  static std::string RunCapturingStdout(const cocoon::ContainerConfig& cfg) {
    std::array<int, 2> fds{};
    if (pipe(fds.data()) < 0) {
      ADD_FAILURE() << "pipe failed";
      return "";
    }
    cocoon::ScopeGuard close_read([&] { close(fds[0]); });

    int code = 0;
    {
      fflush(stdout);
      const int saved_stdout = dup(STDOUT_FILENO);
      dup2(fds[1], STDOUT_FILENO);
      close(fds[1]);
      // restore stdout even if Run throws, closing our last copy of the write end, so read()
      // sees EOF
      cocoon::ScopeGuard restore([&] {
        dup2(saved_stdout, STDOUT_FILENO);
        close(saved_stdout);
      });
      code = Run(cfg);
    }
    // only now: gtest prints failures to stdout, which went into the pipe until here
    EXPECT_EQ(code, 0);

    std::string out;
    std::array<char, 4096> buf{};
    ssize_t n = 0;
    while ((n = read(fds[0], buf.data(), buf.size())) > 0) {
      out.append(buf.data(), static_cast<size_t>(n));
    }
    return out;
  }
};

std::vector<std::string> SortedLines(const std::string& text) {
  std::vector<std::string> lines;
  std::istringstream in(text);
  for (std::string line; std::getline(in, line);) {
    lines.push_back(line);
  }
  std::sort(lines.begin(), lines.end());
  return lines;
}

std::string HostHostname() {
  std::array<char, 256> name{};
  gethostname(name.data(), name.size());
  return name.data();
}

}  // namespace

TEST_P(RunContainer, ReturnsTheCommandsExitCode) {
  EXPECT_EQ(RunShell("exit 0"), 0);
  EXPECT_EQ(RunShell("exit 7"), 7);
}

TEST_P(RunContainer, MissingCommandIs127) {
  cocoon::ContainerConfig cfg;
  cfg.command = {"/does/not/exist"};
  EXPECT_EQ(Run(cfg), 127);
}

TEST_P(RunContainer, FindsCommandInPath) {
  cocoon::ContainerConfig cfg;
  cfg.command = {"true"};
  EXPECT_EQ(Run(cfg), 0);
}

// The command is PID 1, and PID 1 ignores signals sent from inside its own namespace, so
// `kill -9 $$` would do nothing. A CPU limit makes the kernel itself send SIGKILL instead.
TEST_P(RunContainer, KilledBySignalIs128PlusN) {
  EXPECT_EQ(RunShell("ulimit -t 1; while :; do :; done"), 128 + 9);
}

TEST_P(RunContainer, CommandIsPid1) { EXPECT_EQ(RunShell("[ $$ = 1 ]"), 0); }

TEST_P(RunContainer, SetsHostname) {
  cocoon::ContainerConfig cfg;
  cfg.command = {"/bin/sh", "-c", "[ \"$(cat /proc/sys/kernel/hostname)\" = box ]"};
  cfg.hostname = "box";
  EXPECT_EQ(Run(cfg), 0);
}

TEST_P(RunContainer, LeavesHostHostnameAlone) {
  std::string before = HostHostname();
  cocoon::ContainerConfig cfg;
  cfg.command = {"true"};
  cfg.hostname = "box";
  Run(cfg);
  EXPECT_EQ(HostHostname(), before);
}

// The rootfs path exists on the host (SetUp checks it) but not inside Alpine.
TEST_P(RunContainer, CannotSeeHostFilesystem) {
  EXPECT_EQ(RunShell(std::string("[ ! -e ") + COCOON_ROOTFS_DIR + " ]"), 0);
}

// pivot_root(".", ".") stacks the host's root on top of ours at "/". Without the unmount there
// would be two mounts there.
TEST_P(RunContainer, OldRootIsDetached) {
  EXPECT_EQ(RunShell("[ \"$(awk '$5 == \"/\"' /proc/self/mountinfo | wc -l)\" = 1 ]"), 0);
}

// With the host's /proc, PID 1 would be the host's init.
TEST_P(RunContainer, ProcBelongsToContainer) {
  EXPECT_EQ(RunShell("[ \"$(cat /proc/1/comm)\" = sh ]"), 0);
}

// The cgroup namespace is rooted at the container's own cgroup, so it sees itself at "/".
// Without it this shows the host path, e.g. "0::/cocoon_4242".
TEST_P(RunContainer, CgroupNamespaceHidesHostTree) {
  cocoon::ContainerConfig cfg;
  cfg.command = {"cat", "/proc/self/cgroup"};
  EXPECT_EQ(RunCapturingStdout(cfg), "0::/\n");
}

TEST_P(RunContainer, DevHasOnlyOurDevices) {
  EXPECT_EQ(RunShell("[ \"$(ls /dev | tr '\\n' ' ')\" = "
                     "'fd full null random stderr stdin stdout tty urandom zero ' ]"),
            0);
  EXPECT_EQ(RunShell("echo hi > /dev/null"), 0);
}

// `env` runs directly, not through sh, since sh adds variables of its own (PWD, ...).
TEST_P(RunContainer, HasOnlyTheDefaultEnvironment) {
  cocoon::ContainerConfig cfg;
  cfg.command = {"env"};
  cfg.hostname = "box";
  EXPECT_EQ(SortedLines(RunCapturingStdout(cfg)),
            (std::vector<std::string>{
                "HOME=/root",
                "HOSTNAME=box",
                "PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
            }));
}

TEST_P(RunContainer, UserEnvAddsAndOverrides) {
  cocoon::ContainerConfig cfg;
  cfg.command = {"env"};
  cfg.hostname = "box";
  cfg.env = {"FOO=bar", "HOME=/tmp"};
  EXPECT_EQ(SortedLines(RunCapturingStdout(cfg)),
            (std::vector<std::string>{
                "FOO=bar",
                "HOME=/tmp",
                "HOSTNAME=box",
                "PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin",
            }));
}

INSTANTIATE_TEST_SUITE_P(AllMethods, RunContainer,
                         testing::Values(ChildCreationMethod::kAuto, ChildCreationMethod::kClone3,
                                         ChildCreationMethod::kClone),
                         [](const testing::TestParamInfo<ChildCreationMethod>& info) {
                           switch (info.param) {
                             case ChildCreationMethod::kAuto:
                               return "Auto";
                             case ChildCreationMethod::kClone3:
                               return "Clone3";
                             case ChildCreationMethod::kClone:
                               return "Clone";
                           }
                           return "Unknown";
                         });
