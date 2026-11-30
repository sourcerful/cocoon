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
  explicit UniqueFd(int fd_num) noexcept : m_fd(fd_num) {}
  /// Takes the fd from @p other and leaves it empty (-1).
  UniqueFd(UniqueFd&& other) noexcept : m_fd(std::exchange(other.m_fd, kInvalidFd)) {}

  UniqueFd& operator=(UniqueFd&& other) noexcept {
    if (this != &other) {
      reset();
      m_fd = std::exchange(other.m_fd, kInvalidFd);
    }
    return *this;
  }

  UniqueFd(const UniqueFd&) = delete;
  UniqueFd& operator=(const UniqueFd&) = delete;

  ~UniqueFd() { reset(); }

  [[nodiscard]]
  int get() const {
    return m_fd;
  }

  void reset() noexcept {
    if (m_fd >= 0) {
      // close() errors are ignored: a destructor can't report them, and on Linux the fd is
      // released even on EINTR, so retrying could close someone else's fd.
      close(m_fd);
      m_fd = kInvalidFd;
    }
  }

 private:
  static constexpr int kInvalidFd = -1;
  int m_fd = kInvalidFd;
};

}  // namespace cocoon

#endif  // COCOON_UTILS_FD_HPP
