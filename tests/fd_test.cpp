#include "cocoon/utils/fd.hpp"

#include <fcntl.h>
#include <gtest/gtest.h>

#include <cerrno>
#include <utility>

namespace {

bool IsOpen(int fd) { return fcntl(fd, F_GETFD) != -1 || errno != EBADF; }

int OpenDevNull() { return open("/dev/null", O_RDONLY); }

}  // namespace

TEST(UniqueFd, DefaultIsEmpty) {
  cocoon::UniqueFd fd;
  EXPECT_EQ(fd.get(), -1);
}

TEST(UniqueFd, ClosesOnDestruction) {
  int raw = -1;
  {
    cocoon::UniqueFd fd(OpenDevNull());
    raw = fd.get();
    ASSERT_TRUE(IsOpen(raw));
  }
  EXPECT_FALSE(IsOpen(raw));
}

TEST(UniqueFd, MoveConstructorTransfersOwnership) {
  cocoon::UniqueFd a(OpenDevNull());
  int raw = a.get();

  cocoon::UniqueFd b(std::move(a));

  EXPECT_EQ(a.get(), -1);  // NOLINT(bugprone-use-after-move): checking moved-from state
  EXPECT_EQ(b.get(), raw);
  EXPECT_TRUE(IsOpen(raw));
}

TEST(UniqueFd, MoveAssignClosesPreviousFd) {
  cocoon::UniqueFd a(OpenDevNull());
  cocoon::UniqueFd b(OpenDevNull());
  int old_a = a.get();
  int old_b = b.get();

  a = std::move(b);

  EXPECT_FALSE(IsOpen(old_a));
  EXPECT_EQ(a.get(), old_b);
  EXPECT_EQ(b.get(), -1);  // NOLINT(bugprone-use-after-move)
}

TEST(UniqueFd, SelfMoveKeepsFd) {
  cocoon::UniqueFd a(OpenDevNull());
  int raw = a.get();
  cocoon::UniqueFd& alias = a;  // avoids the compiler's self-move warning

  a = std::move(alias);

  EXPECT_EQ(a.get(), raw);
  EXPECT_TRUE(IsOpen(raw));
}

TEST(UniqueFd, ResetDoesNotCloseReusedFd) {
  cocoon::UniqueFd a(OpenDevNull());
  a.reset();
  EXPECT_EQ(a.get(), -1);

  // The kernel hands out the lowest free number, likely the one a just released.
  cocoon::UniqueFd other(OpenDevNull());
  int other_raw = other.get();

  a.reset();  // a must not close other's fd
  EXPECT_TRUE(IsOpen(other_raw));
}
