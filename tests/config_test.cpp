#include "cocoon/config.hpp"

#include <gtest/gtest.h>

TEST(ContainerConfig, Defaults) {
  cocoon::ContainerConfig cfg;

  EXPECT_TRUE(cfg.rootfs.empty());
  EXPECT_TRUE(cfg.command.empty());
  EXPECT_FALSE(cfg.memory_max_bytes.has_value());
  EXPECT_FALSE(cfg.cpu_max.has_value());
  EXPECT_FALSE(cfg.pids_max.has_value());
  EXPECT_EQ(cfg.hostname, "cocoon");
  EXPECT_TRUE(cfg.env.empty());
  EXPECT_FALSE(cfg.verbose);
  EXPECT_FALSE(cfg.dry_run);
}
