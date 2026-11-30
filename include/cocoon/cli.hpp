/// @file
/// Command line parsing.

#ifndef COCOON_CLI_HPP
#define COCOON_CLI_HPP

#include <optional>

#include "cocoon/config.hpp"

namespace cocoon {

/// Parses `cocoon run [OPTIONS] <rootfs> <command> [args...]`.
///
/// Everything after the rootfs belongs to the command, so `ls -la` keeps its own flags.
///
/// @param argc  Argument count, as given to main().
/// @param argv  Arguments, as given to main().
/// @return The config, or nullopt if --help was asked for (the help is already printed).
/// @throws UsageError  On unknown options, bad values or missing arguments.
[[nodiscard]] std::optional<ContainerConfig> parse_args(int argc, const char* const* argv);

}  // namespace cocoon

#endif  // COCOON_CLI_HPP
