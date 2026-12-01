/// @file
/// Stack memory for a child started with clone().

#include "cocoon/child_stack.hpp"

#include <sys/mman.h>
#include <unistd.h>

#include <cerrno>
#include <limits>
#include <stdexcept>

#include "cocoon/error.hpp"
#include "cocoon/utils/scope_guard.hpp"

namespace cocoon {

namespace {
/// Rounds n up to a multiple of page (a power of two).
/// @warning wraps to 0 if n is within one page of SIZE_MAX
std::size_t round_up(std::size_t n, std::size_t page) noexcept {
  return (n + page - 1) & ~(page - 1);
}
}  // namespace

ChildStack::ChildStack(std::size_t size) {
  // sysconf() may return -1 without setting errno, so clear it first to tell the cases apart
  errno = 0;
  long page = sysconf(_SC_PAGESIZE);
  if (page <= 0) {
    if (errno != 0) {
      cocoon::throw_system_error("sysconf(_SC_PAGESIZE)");
    }
    throw std::runtime_error("sysconf(_SC_PAGESIZE): page size unknown");
  }
  m_page_size = static_cast<std::size_t>(page);

  // checked before rounding: rounding adds up to one page and the guard adds another, and
  // either could wrap a huge size around to 0
  if (size == 0 || size > std::numeric_limits<std::size_t>::max() - (2 * m_page_size)) {
    throw std::invalid_argument("ChildStack: size must be > 0 and not near SIZE_MAX");
  }
  std::size_t size_page_rounded = round_up(size, m_page_size);

  m_mapped_len = size_page_rounded + m_page_size;  // Adding another page for stack protection

  void* p = mmap(nullptr, m_mapped_len, PROT_READ | PROT_WRITE,
                 MAP_PRIVATE | MAP_ANONYMOUS | MAP_STACK, -1, 0);
  if (p == MAP_FAILED) {
    cocoon::throw_system_error("mmap");
  }
  m_base = p;

  // scope guard to release the mapped memory in case of there's an error.
  ScopeGuard sg{[&] { munmap(m_base, m_mapped_len); }};

  if (mprotect(m_base, m_page_size, PROT_NONE) < 0) {
    cocoon::throw_system_error("mprotect");
  }

  sg.disarm();  // everything worked, disarm cleanup.
}

void* ChildStack::top() const {
  /// must cast to char* since can't do arithmetic operations on void*
  return static_cast<char*>(m_base) + m_mapped_len;
}

std::size_t ChildStack::size() const { return m_mapped_len - m_page_size; }

ChildStack::~ChildStack() { munmap(m_base, m_mapped_len); }

}  // namespace cocoon
