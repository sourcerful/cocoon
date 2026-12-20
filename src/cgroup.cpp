/// @file
/// Parent side: a cgroup v2 that limits the container.

#include "cocoon/cgroup.hpp"

#include <fcntl.h>
#include <linux/magic.h>  // CGROUP2_SUPER_MAGIC
#include <sys/stat.h>
#include <sys/statfs.h>
#include <unistd.h>

#include <cerrno>
#include <string>
#include <system_error>

#include "cocoon/error.hpp"
#include "cocoon/utils/scope_guard.hpp"

namespace cocoon {

namespace {

/// Writes @p value to a cgroup control file. The kernel takes the whole value in one write().
void WriteFile(const std::filesystem::path& file, const std::string& value) {
  UniqueFd fd(open(file.c_str(), O_WRONLY | O_CLOEXEC));
  if (fd.get() < 0) {
    cocoon::throw_system_error("open " + file.string());
  }
  if (write(fd.get(), value.data(), value.size()) != static_cast<ssize_t>(value.size())) {
    cocoon::throw_system_error("write " + value + " to " + file.string());
  }
}

/// Throws unless @p dir is on a cgroup v2 filesystem. Limits only work there: on cgroup v1 the
/// files cocoon writes don't exist.
void RequireCgroup2(const std::filesystem::path& dir) {
  struct statfs fs{};
  if (statfs(dir.c_str(), &fs) < 0) {
    cocoon::throw_system_error("statfs " + dir.string());
  }
  if (fs.f_type != CGROUP2_SUPER_MAGIC) {
    throw std::system_error(ENOTSUP, std::system_category(),
                            dir.string() + " is not cgroup v2, which cocoon requires");
  }
}

}  // namespace

CgroupScope::CgroupScope(const ContainerConfig& cfg, const std::filesystem::path& parent)
    : m_path(parent / ("cocoon_" + std::to_string(getpid()))) {
  RequireCgroup2(parent);

  // a child's memory.max etc. only exist if the parent hands that controller down
  const std::filesystem::path subtree_control = parent / "cgroup.subtree_control";
  if (cfg.memory_max_bytes) {
    WriteFile(subtree_control, "+memory");
  }
  if (cfg.pids_max) {
    WriteFile(subtree_control, "+pids");
  }
  if (cfg.cpu_max) {
    WriteFile(subtree_control, "+cpu");
  }

  if (mkdir(m_path.c_str(), 0755) < 0) {
    cocoon::throw_system_error("mkdir " + m_path.string());
  }
  // a throwing constructor never runs the destructor, so undo the mkdir here
  ScopeGuard remove([&] { rmdir(m_path.c_str()); });

  if (cfg.memory_max_bytes) {
    WriteFile(m_path / "memory.max", std::to_string(*cfg.memory_max_bytes));
  }
  if (cfg.pids_max) {
    WriteFile(m_path / "pids.max", std::to_string(*cfg.pids_max));
  }
  if (cfg.cpu_max) {
    WriteFile(m_path / "cpu.max",
              std::to_string(cfg.cpu_max->quota_us) + " " + std::to_string(cfg.cpu_max->period_us));
  }

  m_fd = UniqueFd(open(m_path.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC));
  if (m_fd.get() < 0) {
    cocoon::throw_system_error("open " + m_path.string());
  }
  remove.disarm();
}

CgroupScope::~CgroupScope() {
  m_fd.reset();
  rmdir(m_path.c_str());
}

void CgroupScope::add_process(pid_t pid) const {
  WriteFile(m_path / "cgroup.procs", std::to_string(pid));
}

}  // namespace cocoon
