#ifndef COCOON_CLI_HPP
#define COCOON_CLI_HPP

#include <optional>

#include "cocoon/config.hpp"

namespace cocoon {

[[nodiscard]] std::optional<ContainerConfig> parse_args(int argc, const char* const* argv);

}  // namespace cocoon

#endif  // COCOON_CLI_HPP
