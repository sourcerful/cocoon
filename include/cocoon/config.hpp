#ifndef COCOON_CONFIG_HPP
#define COCOON_CONFIG_HPP

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <vector>

namespace cocoon {

// cpu.max is "<quota> <period>", e.g. 50000 100000 = half a core
struct CpuLimit {
  std::uint64_t quota_us = 0;
  std::uint64_t period_us = 0;
};

struct ContainerConfig {
  std::filesystem::path rootfs;
  std::vector<std::string> command;  // argv for execve

  // nullopt = no limit
  std::optional<std::uint64_t> memory_max_bytes;
  std::optional<CpuLimit> cpu_max;
  std::optional<std::uint64_t> pids_max;

  std::string hostname = "cocoon";
  // KEY=VALUE strings, kept in execve's envp format so they can be passed as-is.
  // Duplicate keys are resolved in cli.cpp (last one wins).
  std::vector<std::string> env;

  bool verbose = false;
  bool dry_run = false;
};

}  // namespace cocoon

#endif  // COCOON_CONFIG_HPP
