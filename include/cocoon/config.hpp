/// @file
/// Everything needed to start a container, as parsed from the command line.

#ifndef COCOON_CONFIG_HPP
#define COCOON_CONFIG_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace cocoon {

/// CPU limit, written to cgroup's cpu.max as "<quota> <period>".
///
/// The container may run for quota_us out of every period_us, so 50000 / 100000 is half a
/// core and 200000 / 100000 is two cores.
struct CpuLimit {
  std::uint64_t quota_us = 0;   ///< CPU time allowed per period, in microseconds.
  std::uint64_t period_us = 0;  ///< Length of a period, in microseconds.
};

/// Settings for one container run. Optional limits left as nullopt are not applied.
struct ContainerConfig {
  std::filesystem::path rootfs;      ///< Directory that becomes the container's /.
  std::vector<std::string> command;  ///< Program and its arguments, passed to execve as argv.

  std::optional<std::uint64_t> memory_max_bytes;  ///< cgroup memory.max, in bytes.
  std::optional<CpuLimit> cpu_max;                ///< cgroup cpu.max.
  std::optional<std::uint64_t> pids_max;          ///< cgroup pids.max.

  std::string hostname = "cocoon";  ///< Hostname inside the UTS namespace.

  /// KEY=VALUE strings, kept in execve's envp format so they can be passed as-is.
  /// Keys are unique, the CLI keeps the last value given.
  std::vector<std::string> env;

  bool verbose = false;  ///< Print each setup step as it runs.
  bool dry_run = false;  ///< Print the setup steps without running them.
};

}  // namespace cocoon

#endif  // COCOON_CONFIG_HPP
