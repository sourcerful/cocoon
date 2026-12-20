#include "cocoon/cgroup.hpp"

#include <gtest/gtest.h>
#include <signal.h>
#include <sys/wait.h>
#include <unistd.h>

#include <cerrno>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <system_error>

namespace {

// Creating cgroups needs root, so these skip without sudo.
class CgroupScopeTest : public testing::Test {
 protected:
  void SetUp() override {
    if (geteuid() != 0) {
      GTEST_SKIP() << "needs root: sudo ./build/tests/cocoon_tests";
    }
  }
};

std::string ReadFile(const std::filesystem::path& file) {
  std::ifstream in(file);
  std::stringstream ss;
  ss << in.rdbuf();
  return ss.str();
}

}  // namespace

TEST_F(CgroupScopeTest, WritesLimits) {
  cocoon::ContainerConfig cfg;
  cfg.memory_max_bytes = 64 * 1024 * 1024;
  cfg.pids_max = 10;
  cfg.cpu_max = cocoon::CpuLimit{50000, 100000};
  cocoon::CgroupScope cgroup(cfg);

  EXPECT_EQ(ReadFile(cgroup.path() / "memory.max"), "67108864\n");
  EXPECT_EQ(ReadFile(cgroup.path() / "pids.max"), "10\n");
  EXPECT_EQ(ReadFile(cgroup.path() / "cpu.max"), "50000 100000\n");
}

TEST_F(CgroupScopeTest, UnsetLimitsStayAtMax) {
  cocoon::ContainerConfig cfg;
  cfg.pids_max = 10;
  cocoon::CgroupScope cgroup(cfg);

  EXPECT_EQ(ReadFile(cgroup.path() / "memory.max"), "max\n");
}

TEST_F(CgroupScopeTest, RemovesDirectoryOnDestruction) {
  std::filesystem::path path;
  {
    cocoon::CgroupScope cgroup(cocoon::ContainerConfig{});
    path = cgroup.path();
    EXPECT_TRUE(std::filesystem::is_directory(path));
  }
  EXPECT_FALSE(std::filesystem::exists(path));
}

TEST_F(CgroupScopeTest, AddProcessMovesItIn) {
  cocoon::CgroupScope cgroup(cocoon::ContainerConfig{});
  pid_t pid = fork();
  ASSERT_GE(pid, 0);
  if (pid == 0) {
    pause();  // wait to be killed
    _exit(0);
  }
  cgroup.add_process(pid);
  std::string procs = ReadFile(cgroup.path() / "cgroup.procs");

  kill(pid, SIGKILL);
  waitpid(pid, nullptr, 0);  // reap it, so the cgroup is empty and can be removed
  EXPECT_EQ(procs, std::to_string(pid) + "\n");
}

// Needs no root: the check runs before anything is created. /proc is never cgroup v2.
TEST(CgroupScope, RefusesParentThatIsNotCgroup2) {
  try {
    cocoon::CgroupScope cgroup(cocoon::ContainerConfig{}, "/proc");
    FAIL() << "expected std::system_error";
  } catch (const std::system_error& e) {
    EXPECT_EQ(e.code().value(), ENOTSUP);
  }
}
