/// @file
/// Command line parsing.

#ifndef COCOON_CLI_HPP
#define COCOON_CLI_HPP

#include <optional>

#include "cocoon/config.hpp"

namespace cocoon {

/// Parses `cocoon run [OPTIONS] <rootfs> <command> [args...]`.
/// @return the config, or nullopt if --help was printed
/// @throws UsageError on bad input
[[nodiscard]] std::optional<ContainerConfig> parse_args(int argc, const char* const* argv);

}  // namespace cocoon

#endif  // COCOON_CLI_HPP
