/// @file
/// Container settings, filled in by the CLI.

#ifndef COCOON_CONFIG_HPP
#define COCOON_CONFIG_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace cocoon {

/// Limit for cgroup cpu.max: run for quota_us out of every period_us.
/// 50000 / 100000 is half a core.
struct CpuLimit {
  std::uint64_t quota_us = 0;
  std::uint64_t period_us = 0;
};

/// What to run and how to limit it. Limits left as nullopt are not applied.
struct ContainerConfig {
  std::filesystem::path rootfs;      ///< becomes / inside the container
  std::vector<std::string> command;  ///< argv for execve

  std::optional<std::uint64_t> memory_max_bytes;
  std::optional<CpuLimit> cpu_max;
  std::optional<std::uint64_t> pids_max;

  std::string hostname = "cocoon";
  std::vector<std::string> env;  ///< KEY=VALUE, the format execve expects

  bool verbose = false;
  bool dry_run = false;
};

}  // namespace cocoon

#endif  // COCOON_CONFIG_HPP
