/// @file
/// Stack memory for a child started with clone().

#ifndef COCOON_CHILD_STACK_HPP
#define COCOON_CHILD_STACK_HPP

#include <cstddef>

namespace cocoon {

/// Stack for a clone()d child, mmap'd with a guard page below it, so an overflow segfaults
/// instead of silently writing over other memory. Unmapped on destruction.
class ChildStack {
 public:
  ChildStack(const ChildStack& other) = delete;
  ChildStack(ChildStack&& other) = delete;
  ChildStack& operator=(const ChildStack& other) = delete;
  ChildStack& operator=(ChildStack&& other) = delete;

  /// Maps at least @p size usable bytes, rounded up to whole pages, plus the guard page.
  /// @throws std::invalid_argument if size is 0 or too close to SIZE_MAX to round up
  /// @throws std::system_error if mmap() or mprotect() fails
  explicit ChildStack(std::size_t size);

  /// Highest address of the stack, which is what clone() wants since stacks grow down.
  [[nodiscard]] void* top() const;

  [[nodiscard]] std::size_t size() const;

  ~ChildStack();

 private:
  void* m_base = nullptr;        ///< start of the mapping, i.e. the guard page
  std::size_t m_mapped_len = 0;  ///< total mapped bytes, guard page included
  std::size_t m_page_size = 0;   ///< page size of the OS
};

}  // namespace cocoon

#endif  // COCOON_CHILD_STACK_HPP
