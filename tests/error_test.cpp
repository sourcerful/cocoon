#include "cocoon/error.hpp"

#include <fcntl.h>
#include <gtest/gtest.h>

#include <cerrno>
#include <stdexcept>
#include <string>
#include <system_error>
#include <type_traits>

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

TEST(UsageError, IsRuntimeErrorWithMessage) {
  static_assert(std::is_base_of_v<std::runtime_error, cocoon::UsageError>);
  cocoon::UsageError err("bad --pids-max");
  EXPECT_STREQ(err.what(), "bad --pids-max");
}
