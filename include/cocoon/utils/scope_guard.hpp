/// @file
/// Run cleanup code when a scope exits.

#ifndef COCOON_UTILS_SCOPE_GUARD_HPP
#define COCOON_UTILS_SCOPE_GUARD_HPP

#include <utility>

namespace cocoon {

/// Runs a cleanup callback when the guard goes out of scope, unless disarm() was called.
///
/// Typical use is undoing a half-finished setup if anything after it throws:
/// @code
/// ScopeGuard guard([&] { kill(child, SIGKILL); });
/// setup_cgroup(child);  // throws -> guard runs the cleanup
/// guard.disarm();       // success -> cleanup is skipped
/// @endcode
///
/// The callback must not throw, since it runs from a destructor.
///
/// @tparam F  Any callable with no arguments, usually a lambda.
template <typename F>
class ScopeGuard {
 public:
  /// Stores @p cleanup to run later.
  explicit ScopeGuard(F cleanup) : cleanup_(std::move(cleanup)) {}

  // Tied to the scope it was created in: no copies, no moves.
  ScopeGuard(const ScopeGuard&) = delete;             ///< Not copyable.
  ScopeGuard& operator=(const ScopeGuard&) = delete;  ///< Not copyable.
  ScopeGuard(ScopeGuard&&) = delete;                  ///< Not movable.
  ScopeGuard& operator=(ScopeGuard&&) = delete;       ///< Not movable.

  /// Runs the cleanup, unless disarmed.
  ~ScopeGuard() {
    if (active_) {
      cleanup_();
    }
  }

  /// Cancels the cleanup. Call it once the work it protects has succeeded.
  void disarm() noexcept { active_ = false; }

 private:
  F cleanup_;
  bool active_ = true;
};

}  // namespace cocoon

#endif  // COCOON_UTILS_SCOPE_GUARD_HPP
