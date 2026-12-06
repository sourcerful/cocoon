#include "cocoon/cli.hpp"

#include <gtest/gtest.h>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

#include "cocoon/error.hpp"

using cocoon::UsageError;
using Strings = std::vector<std::string>;

namespace {

std::optional<cocoon::ContainerConfig> Parse(std::vector<const char*> args) {
  return cocoon::parse_args(static_cast<int>(args.size()), args.data());
}

constexpr std::uint64_t kKiB = 1024;
constexpr std::uint64_t kMiB = 1024 * kKiB;
constexpr std::uint64_t kGiB = 1024 * kMiB;

}  // namespace

TEST(ParseArgs, RootfsAndCommand) {
  auto cfg = Parse({"cocoon", "run", "./alpine", "/bin/sh"}).value();
  EXPECT_EQ(cfg.rootfs.string(), "./alpine");
  EXPECT_EQ(cfg.command, Strings{"/bin/sh"});
}

TEST(ParseArgs, NoOptionsMeansNoLimits) {
  auto cfg = Parse({"cocoon", "run", "./alpine", "/bin/sh"}).value();
  EXPECT_FALSE(cfg.memory_max_bytes.has_value());
  EXPECT_FALSE(cfg.cpu_max.has_value());
  EXPECT_FALSE(cfg.pids_max.has_value());
  EXPECT_EQ(cfg.hostname, "cocoon");
}

TEST(ParseArgs, KeepsCommandArguments) {
  auto cfg = Parse({"cocoon", "run", "./alpine", "/bin/ls", "-la", "--color", "/"}).value();
  EXPECT_EQ(cfg.command, (Strings{"/bin/ls", "-la", "--color", "/"}));
}

TEST(ParseArgs, OptionsAfterRootfsBelongToCommand) {
  auto cfg = Parse({"cocoon", "run", "./alpine", "sh", "--verbose"}).value();
  EXPECT_FALSE(cfg.verbose);
  EXPECT_EQ(cfg.command, (Strings{"sh", "--verbose"}));
}

TEST(ParseArgs, HelpReturnsNullopt) {
  EXPECT_FALSE(Parse({"cocoon", "--help"}).has_value());
  EXPECT_FALSE(Parse({"cocoon", "run", "--help"}).has_value());
}

TEST(ParseArgs, RequiresRunSubcommand) {
  EXPECT_THROW(Parse({"cocoon"}), UsageError);
  EXPECT_THROW(Parse({"cocoon", "./alpine", "/bin/sh"}), UsageError);
}

TEST(ParseArgs, RequiresRootfsAndCommand) {
  EXPECT_THROW(Parse({"cocoon", "run"}), UsageError);
  EXPECT_THROW(Parse({"cocoon", "run", "./alpine"}), UsageError);
}

TEST(ParseArgs, UnknownOptionIsUsageError) {
  EXPECT_THROW(Parse({"cocoon", "run", "--bogus", "./alpine", "/bin/sh"}), UsageError);
}

TEST(ParseArgs, MemoryMaxUnits) {
  auto mem = [](const char* value) {
    return Parse({"cocoon", "run", "--memory-max", value, "./alpine", "/bin/sh"})
        .value()
        .memory_max_bytes;
  };
  EXPECT_EQ(mem("4096"), 4096U);
  EXPECT_EQ(mem("64K"), 64 * kKiB);
  EXPECT_EQ(mem("100M"), 100 * kMiB);
  EXPECT_EQ(mem("2G"), 2 * kGiB);
  EXPECT_EQ(mem("10MB"), 10 * kMiB);
  EXPECT_EQ(mem("10m"), 10 * kMiB);
}

TEST(ParseArgs, MemoryMaxRejectsBadValues) {
  for (const char* bad :
       {"--memory-max=abc", "--memory-max=10X", "--memory-max=-5", "--memory-max="}) {
    EXPECT_THROW(Parse({"cocoon", "run", bad, "./alpine", "/bin/sh"}), UsageError) << bad;
  }
}

TEST(ParseArgs, MemoryMaxRejectsOverflow) {
  EXPECT_THROW(Parse({"cocoon", "run", "--memory-max=99999999999999999999", "./alpine", "/bin/sh"}),
               UsageError);
  // fits in uint64_t, overflows after * 1024^3
  EXPECT_THROW(Parse({"cocoon", "run", "--memory-max=17179869184G", "./alpine", "/bin/sh"}),
               UsageError);
}

TEST(ParseArgs, CpuMax) {
  auto cfg = Parse({"cocoon", "run", "--cpu-max", "50000,100000", "./alpine", "/bin/sh"}).value();
  ASSERT_TRUE(cfg.cpu_max.has_value());
  EXPECT_EQ(cfg.cpu_max->quota_us, 50000U);
  EXPECT_EQ(cfg.cpu_max->period_us, 100000U);
}

TEST(ParseArgs, CpuMaxRejectsBadValues) {
  for (const char* bad : {"--cpu-max=50000", "--cpu-max=a,b", "--cpu-max=50000,0",
                          "--cpu-max=0,100000", "--cpu-max=1,2,3"}) {
    EXPECT_THROW(Parse({"cocoon", "run", bad, "./alpine", "/bin/sh"}), UsageError) << bad;
  }
}

TEST(ParseArgs, PidsMax) {
  auto cfg = Parse({"cocoon", "run", "--pids-max", "20", "./alpine", "/bin/sh"}).value();
  EXPECT_EQ(cfg.pids_max, 20U);
}

TEST(ParseArgs, PidsMaxRejectsBadValues) {
  for (const char* bad : {"--pids-max=0", "--pids-max=abc", "--pids-max=-1", "--pids-max=5x"}) {
    EXPECT_THROW(Parse({"cocoon", "run", bad, "./alpine", "/bin/sh"}), UsageError) << bad;
  }
}

TEST(ParseArgs, Hostname) {
  auto cfg = Parse({"cocoon", "run", "--hostname", "box", "./alpine", "/bin/sh"}).value();
  EXPECT_EQ(cfg.hostname, "box");
}

// sethostname() takes at most 64 bytes, so a longer name fails here, not inside the child
TEST(ParseArgs, HostnameAtMost64Characters) {
  std::string longest(64, 'a');
  auto cfg = Parse({"cocoon", "run", "--hostname", longest.c_str(), "./alpine", "/bin/sh"});
  EXPECT_EQ(cfg.value().hostname, longest);

  std::string too_long(65, 'a');
  EXPECT_THROW(Parse({"cocoon", "run", "--hostname", too_long.c_str(), "./alpine", "/bin/sh"}),
               UsageError);
}

TEST(ParseArgs, EnvIsRepeatable) {
  auto cfg =
      Parse({"cocoon", "run", "--env", "A=1", "--env", "B=2", "./alpine", "/bin/sh"}).value();
  EXPECT_EQ(cfg.env, (Strings{"A=1", "B=2"}));
}

TEST(ParseArgs, EnvLastValueWins) {
  auto cfg =
      Parse({"cocoon", "run", "--env", "A=1", "--env", "A=2", "./alpine", "/bin/sh"}).value();
  EXPECT_EQ(cfg.env, Strings{"A=2"});
}

TEST(ParseArgs, EnvValueMayContainEquals) {
  auto cfg = Parse({"cocoon", "run", "--env", "OPTS=a=b", "./alpine", "/bin/sh"}).value();
  EXPECT_EQ(cfg.env, Strings{"OPTS=a=b"});
}

TEST(ParseArgs, EnvValueMayContainCommas) {
  auto cfg = Parse({"cocoon", "run", "--env", "A=1,2", "./alpine", "/bin/sh"}).value();
  EXPECT_EQ(cfg.env, Strings{"A=1,2"});
}

TEST(ParseArgs, EnvRejectsBadValues) {
  for (const char* bad : {"--env=NOEQUALS", "--env==value"}) {
    EXPECT_THROW(Parse({"cocoon", "run", bad, "./alpine", "/bin/sh"}), UsageError) << bad;
  }
}

TEST(ParseArgs, Flags) {
  auto cfg = Parse({"cocoon", "run", "--verbose", "--dry-run", "./alpine", "/bin/sh"}).value();
  EXPECT_TRUE(cfg.verbose);
  EXPECT_TRUE(cfg.dry_run);
}
