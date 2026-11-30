#include "cocoon/error.hpp"

#include <fcntl.h>
#include <gtest/gtest.h>

#include <cerrno>
#include <string>
#include <system_error>

TEST(ThrowSystemError, UsesCurrentErrno) {
  errno = EACCES;
  try {
    cocoon::throw_system_error("open /secret");
    FAIL() << "expected an exception";
  } catch (const std::system_error& e) {
    EXPECT_EQ(e.code().value(), EACCES);
    EXPECT_NE(std::string(e.what()).find("open /secret"), std::string::npos);
  }
}

TEST(ThrowSystemError, ReportsFailedSyscall) {
  try {
    if (open("/does/not/exist", O_RDONLY) < 0) {
      cocoon::throw_system_error("open /does/not/exist");
    }
    FAIL() << "open should have failed";
  } catch (const std::system_error& e) {
    EXPECT_EQ(e.code().value(), ENOENT);
  }
}
