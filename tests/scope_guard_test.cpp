#include "cocoon/utils/scope_guard.hpp"

#include <gtest/gtest.h>

#include <stdexcept>

TEST(ScopeGuard, RunsAtScopeEnd) {
  int calls = 0;
  {
    cocoon::ScopeGuard guard([&] { ++calls; });
    EXPECT_EQ(calls, 0);
  }
  EXPECT_EQ(calls, 1);
}

TEST(ScopeGuard, DisarmSkipsCleanup) {
  int calls = 0;
  {
    cocoon::ScopeGuard guard([&] { ++calls; });
    guard.disarm();
  }
  EXPECT_EQ(calls, 0);
}

TEST(ScopeGuard, RunsWhenExceptionLeavesScope) {
  int calls = 0;
  try {
    cocoon::ScopeGuard guard([&] { ++calls; });
    throw std::runtime_error("setup failed");
  } catch (const std::runtime_error&) {
    EXPECT_EQ(calls, 1);  // cleanup already ran before the catch
  }
  EXPECT_EQ(calls, 1);
}
