/// @file
/// Error types.

#ifndef COCOON_ERROR_HPP
#define COCOON_ERROR_HPP

#include <cerrno>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>

/// Lightweight Linux container runtime.
namespace cocoon {

/// Throws std::system_error with the current errno.
/// Call it right after the failing syscall, before anything else can overwrite errno.
/// @param what  what failed, e.g. "open /etc/hosts"
[[noreturn]] inline void throw_system_error(const std::string_view what) {
  int err_code = errno;
  throw std::system_error(err_code, std::system_category(), std::string(what));
}

/// Bad command line input. main() exits with code 125 on it.
class UsageError : public std::runtime_error {
 public:
  using std::runtime_error::runtime_error;  ///< same constructors as std::runtime_error
};

}  // namespace cocoon

#endif  // COCOON_ERROR_HPP
