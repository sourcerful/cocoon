#include "cocoon/child_stack.hpp"

#include <gtest/gtest.h>
#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <csignal>
#include <cstdint>
#include <cstring>
#include <limits>
#include <optional>
#include <stdexcept>
#include <system_error>

namespace {

constexpr std::size_t kStackSize = std::size_t{64} * 1024;
constexpr std::size_t kMaxSize = std::numeric_limits<std::size_t>::max();

std::size_t PageSize() { return static_cast<std::size_t>(sysconf(_SC_PAGESIZE)); }

char* Bottom(const cocoon::ChildStack& stack) {
  return static_cast<char*>(stack.top()) - stack.size();
}

}  // namespace

TEST(ChildStack, SizeIsRoundedUpToWholePages) {
  cocoon::ChildStack stack(1000);
  EXPECT_EQ(stack.size(), PageSize());
}

TEST(ChildStack, ExactPageMultipleIsNotRoundedFurther) {
  cocoon::ChildStack stack(2 * PageSize());
  EXPECT_EQ(stack.size(), 2 * PageSize());
}

TEST(ChildStack, TopIs16ByteAligned) {
  cocoon::ChildStack stack(kStackSize);
  EXPECT_EQ(reinterpret_cast<std::uintptr_t>(stack.top()) % 16, 0U);
}

TEST(ChildStack, WholeStackIsWritable) {
  cocoon::ChildStack stack(kStackSize);
  std::memset(Bottom(stack), 0xAB, stack.size());
  EXPECT_EQ(static_cast<unsigned char>(Bottom(stack)[0]), 0xAB);
  EXPECT_EQ(static_cast<unsigned char>(static_cast<char*>(stack.top())[-1]), 0xAB);
}

TEST(ChildStackDeathTest, WritingBelowTheStackHitsTheGuardPage) {
  cocoon::ChildStack stack(kStackSize);
  volatile char* below = Bottom(stack) - 1;  // volatile, so the write isn't optimized away
  EXPECT_EXIT(*below = 1, testing::KilledBySignal(SIGSEGV), "");
}

TEST(ChildStack, UnmapsOnDestruction) {
  std::optional<cocoon::ChildStack> stack(std::in_place, kStackSize);
  char* bottom = Bottom(*stack);
  stack.reset();

  // msync() fails with ENOMEM on an address that isn't mapped
  errno = 0;
  EXPECT_EQ(msync(bottom, PageSize(), MS_ASYNC), -1);
  EXPECT_EQ(errno, ENOMEM);
}

TEST(ChildStack, RejectsZeroSize) {
  EXPECT_THROW(cocoon::ChildStack stack(0), std::invalid_argument);
}

TEST(ChildStack, RejectsSizesThatWouldWrapAround) {
  EXPECT_THROW(cocoon::ChildStack stack(kMaxSize), std::invalid_argument);
  EXPECT_THROW(cocoon::ChildStack stack(kMaxSize - (2 * PageSize()) + 1), std::invalid_argument);
}

// The largest accepted size passes the check, so mmap() gets the real (huge) length and
// refuses it. If the size had wrapped around, mmap() would have succeeded with a tiny one.
TEST(ChildStack, LargestAcceptedSizeReachesMmap) {
  EXPECT_THROW(cocoon::ChildStack stack(kMaxSize - (2 * PageSize())), std::system_error);
}
