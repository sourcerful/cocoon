/// @file
/// Cleanup that runs when a scope exits.

#ifndef COCOON_UTILS_SCOPE_GUARD_HPP
#define COCOON_UTILS_SCOPE_GUARD_HPP

#include <utility>

namespace cocoon {

/// Runs a callback when it goes out of scope, unless disarm() was called first.
/// Handy for undoing half-finished setup when something throws:
/// @code
/// ScopeGuard guard([&] { kill(child, SIGKILL); });
/// setup_cgroup(child);  // throws -> the child is killed
/// guard.disarm();       // all good, keep the child
/// @endcode
/// The callback runs from a destructor, so it must not throw.
template <typename F>
class ScopeGuard {
 public:
  explicit ScopeGuard(F cleanup) : m_cleanup(std::move(cleanup)) {}

  ScopeGuard(const ScopeGuard&) = delete;
  ScopeGuard& operator=(const ScopeGuard&) = delete;
  ScopeGuard(ScopeGuard&&) = delete;
  ScopeGuard& operator=(ScopeGuard&&) = delete;

  ~ScopeGuard() {
    if (m_active) {
      m_cleanup();
    }
  }

  /// Skips the cleanup. Call it once the work it protects has succeeded.
  void disarm() noexcept { m_active = false; }

 private:
  F m_cleanup;
  bool m_active = true;
};

}  // namespace cocoon

#endif  // COCOON_UTILS_SCOPE_GUARD_HPP
