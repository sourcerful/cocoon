#include "cocoon/container.hpp"

#include <gtest/gtest.h>
#include <unistd.h>

#include <array>
#include <string>

using cocoon::ChildCreationMethod;

namespace {

// Every test runs once per creation method, so both clone3 and the clone fallback are covered.
// Namespaces need root, so the tests skip unless run with sudo.
class RunContainer : public testing::TestWithParam<ChildCreationMethod> {
 protected:
  void SetUp() override {
    if (geteuid() != 0) {
      GTEST_SKIP() << "needs root: sudo ./build/tests/cocoon_tests";
    }
  }

  static int Run(const cocoon::ContainerConfig& cfg) {
    return cocoon::run_container(cfg, GetParam());
  }

  static int RunShell(const std::string& script) {
    cocoon::ContainerConfig cfg;
    cfg.command = {"/bin/sh", "-c", script};
    return Run(cfg);
  }
};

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
