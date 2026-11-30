/// @file
/// Error types shared by the whole runtime.

#ifndef COCOON_ERROR_HPP
#define COCOON_ERROR_HPP

#include <cerrno>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

/// A lightweight Linux container runtime.
namespace cocoon {

/// Throws a std::system_error built from the current errno.
///
/// Call it right after the syscall that failed. Any call in between, even a print, may
/// overwrite errno.
///
/// @param what  What failed, e.g. "open /etc/hosts". Shows up at the start of what().
/// @throws std::system_error  Always.
[[noreturn]] inline void throw_system_error(const std::string_view what) {
  int err_code = errno;
  throw std::system_error(err_code, std::system_category(), std::string(what));
}

/// Bad command line input. main() prints the message and exits with code 2.
class UsageError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;
};

}  // namespace cocoon

#endif  // COCOON_ERROR_HPP
