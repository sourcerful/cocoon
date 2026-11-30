/// @file
/// RAII wrapper for file descriptors.

#ifndef COCOON_UTILS_FD_HPP
#define COCOON_UTILS_FD_HPP

#include <unistd.h>

#include <utility>

namespace cocoon {

/// Owns one fd and closes it on destruction. Move only, so every fd has a single owner.
class UniqueFd {
 public:
  UniqueFd() noexcept = default;

  /// Takes ownership of @p fd_num and closes it later.
  explicit UniqueFd(int fd_num) noexcept : fd_(fd_num) {}

  /// Takes the fd from @p other and leaves it empty (-1).
  UniqueFd(UniqueFd&& other) noexcept : fd_(std::exchange(other.fd_, kInvalidFd)) {}

  UniqueFd& operator=(UniqueFd&& other) noexcept {
    if (this != &other) {
      reset();
      fd_ = std::exchange(other.fd_, kInvalidFd);
    }
    return *this;
  }

  UniqueFd(const UniqueFd&) = delete;
  UniqueFd& operator=(const UniqueFd&) = delete;

  ~UniqueFd() { reset(); }

  /// The raw fd, or -1 if empty. Still owned by this object.
  [[nodiscard]]
  int get() const {
    return fd_;
  }

  /// Closes the fd now. Does nothing if already empty.
  void reset() noexcept {
    if (fd_ >= 0) {
      // close() errors are ignored: a destructor can't report them, and on Linux the fd is
      // released even on EINTR, so retrying could close someone else's fd.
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
