/// @file
/// Parent side: a cgroup v2 that limits the container.

#ifndef COCOON_CGROUP_HPP
#define COCOON_CGROUP_HPP

#include <sys/types.h>

#include <filesystem>

#include "cocoon/config.hpp"
#include "cocoon/utils/fd.hpp"

namespace cocoon {

/// Owns one cgroup directory, `<parent>/cocoon_<our pid>`, with the container's limits written
/// into it, and removes it on destruction. Not copyable or movable: one owner per directory.
class CgroupScope {
 public:
  /// Creates the cgroup and applies the limits set in @p cfg (memory.max, pids.max, cpu.max).
  /// Controllers the limits need are enabled in the parent's cgroup.subtree_control first.
  /// Needs root.
  /// @param parent  the cgroup to create it under; the default is the root of cgroup v2
  /// @throws std::system_error ENOTSUP if @p parent is not on cgroup v2 (cocoon needs it, even
  ///   with no limits set), or another error if a step fails; nothing is left behind then
  explicit CgroupScope(const ContainerConfig& cfg,
                       const std::filesystem::path& parent = "/sys/fs/cgroup");

  /// Removes the directory. The kernel refuses (EBUSY) while a process is still inside, so
  /// destroy it only after the container has been reaped. Errors are ignored.
  ~CgroupScope();

  CgroupScope(const CgroupScope&) = delete;
  CgroupScope& operator=(const CgroupScope&) = delete;
  CgroupScope(CgroupScope&&) = delete;
  CgroupScope& operator=(CgroupScope&&) = delete;

  [[nodiscard]] const std::filesystem::path& path() const { return m_path; }

  /// The open cgroup directory, for clone3's CLONE_INTO_CGROUP. Owned by this object.
  [[nodiscard]] int fd() const { return m_fd.get(); }

  /// Moves process @p pid into the cgroup (writes it to cgroup.procs).
  /// @throws std::system_error if the write fails
  void add_process(pid_t pid) const;

 private:
  std::filesystem::path m_path;
  UniqueFd m_fd;
};

}  // namespace cocoon

#endif  // COCOON_CGROUP_HPP
