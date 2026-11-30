/// @file
/// Command line parsing, built on CLI11.

#include "cocoon/cli.hpp"

#include <CLI/CLI.hpp>
#include <algorithm>
#include <cstdint>
#include <iostream>
#include <string>
#include <vector>

#include "cocoon/error.hpp"

namespace cocoon {
namespace {

/// CLI11 validator: rejects "0", "00" and so on. Runs on the raw text, before conversion.
/// @return An error message, or "" if the value is fine.
std::string CheckNonZero(const std::string& value) {
  if (value.find_first_not_of('0') == std::string::npos) {
    return "must be > 0";
  }
  return "";
}

/// CLI11 validator: requires KEY=VALUE with a non-empty key.
/// @return An error message, or "" if the value is fine.
std::string CheckEnv(const std::string& entry) {
  auto eq = entry.find('=');
  if (eq == std::string::npos || eq == 0) {
    return "expected KEY=VALUE, got '" + entry + "'";
  }
  return "";
}

/// Removes duplicate keys from KEY=VALUE entries. The last value wins.
std::vector<std::string> DedupeEnv(const std::vector<std::string>& entries) {
  std::vector<std::string> env;
  for (const auto& entry : entries) {
    // keep the '=', otherwise A matches AB
    std::string prefix = entry.substr(0, entry.find('=') + 1);
    auto same_key = [&](const std::string& e) { return e.rfind(prefix, 0) == 0; };
    env.erase(std::remove_if(env.begin(), env.end(), same_key), env.end());
    env.push_back(entry);
  }
  return env;
}

}  // namespace

std::optional<ContainerConfig> parse_args(int argc, const char* const* argv) {
  ContainerConfig cfg;
  std::vector<std::uint64_t> cpu;
  std::vector<std::string> env;

  CLI::App app{"Lightweight Linux container runtime", "cocoon"};
  app.require_subcommand(1);

  auto* run = app.add_subcommand("run", "Run a command in an isolated container");
  run->add_option("--memory-max", cfg.memory_max_bytes, "Memory limit, e.g. 100M, 512M, 1G")
      ->transform(CLI::AsSizeValue(false));  // false: K = 1024, not 1000
  run->add_option("--cpu-max", cpu, "CPU limit as quota,period in us, e.g. 50000,100000")
      ->delimiter(',')
      ->expected(2)
      ->allow_extra_args(false)
      ->check(CLI::Validator(CheckNonZero, ""));
  run->add_option("--pids-max", cfg.pids_max, "Max number of processes")
      ->check(CLI::Validator(CheckNonZero, ""));
  run->add_option("--hostname", cfg.hostname, "Container hostname")->capture_default_str();
  run->add_option("--env", env, "KEY=VALUE, repeatable")
      ->allow_extra_args(false)  // one value per --env
      ->check(CLI::Validator(CheckEnv, "KEY=VALUE"));
  run->add_flag("--verbose", cfg.verbose, "Print each step as it runs");
  run->add_flag("--dry-run", cfg.dry_run, "Print the setup steps without running them");
  run->add_option("rootfs", cfg.rootfs, "Root filesystem directory")->required();
  run->add_option("command", cfg.command, "Command and its arguments")->required();
  // once the rootfs is seen, everything after it is positional, so ls -la stays with the command
  run->positionals_at_end();

  try {
    app.parse(argc, argv);
  } catch (const CLI::Success&) {
    std::cout << app.help();
    return std::nullopt;
  } catch (const CLI::ParseError& e) {
    throw UsageError(e.what());
  }

  if (!cpu.empty()) {
    cfg.cpu_max = CpuLimit{cpu[0], cpu[1]};
  }
  cfg.env = DedupeEnv(env);
  return cfg;
}

}  // namespace cocoon
