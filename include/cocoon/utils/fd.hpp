/// @file
/// RAII owner for file descriptors.

#ifndef COCOON_UTILS_FD_HPP
#define COCOON_UTILS_FD_HPP

#include <unistd.h>

#include <utility>

namespace cocoon {

/// Owns a file descriptor and closes it when destroyed.
///
/// Move only: there should be exactly one owner per fd, so copying is disabled and moving
/// hands the fd over, leaving the source empty (-1).
class UniqueFd {
 public:
  /// Creates an empty UniqueFd that owns nothing.
  UniqueFd() noexcept = default;

  /// Takes ownership of @p fd_num. A negative value means empty.
  explicit UniqueFd(int fd_num) noexcept : fd_(fd_num) {}

  /// Takes the fd from @p other, leaving it empty.
  UniqueFd(UniqueFd&& other) noexcept : fd_(std::exchange(other.fd_, kInvalidFd)) {}

  /// Closes the current fd, then takes the one from @p other.
  UniqueFd& operator=(UniqueFd&& other) noexcept {
    if (this != &other) {
      reset();
      fd_ = std::exchange(other.fd_, kInvalidFd);
    }
    return *this;
  }

  UniqueFd(const UniqueFd&) = delete;             ///< Not copyable: one fd, one owner.
  UniqueFd& operator=(const UniqueFd&) = delete;  ///< Not copyable: one fd, one owner.

  /// Closes the fd, if any.
  ~UniqueFd() { reset(); }

  /// Returns the raw fd, or -1 if empty. Ownership stays here.
  [[nodiscard]]
  int get() const {
    return fd_;
  }

  /// Closes the fd now and leaves this object empty. Safe to call when already empty.
  void reset() noexcept {
    if (fd_ >= 0) {
      // close() result is ignored on purpose: this runs from the destructor, which can't report
      // errors, and on Linux the fd is released even on EINTR, so a retry could close a reused fd.
      close(fd_);
      fd_ = kInvalidFd;
    }
  }

 private:
  static constexpr int kInvalidFd = -1;
  int fd_ = kInvalidFd;
};

}  // namespace cocoon

#endif  // COCOON_UTILS_FD_HPP
