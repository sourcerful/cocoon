/// @file
/// Entry point.

#include <cstdlib>
#include <iostream>
#include <system_error>

#include "cocoon/cli.hpp"
#include "cocoon/config.hpp"
#include "cocoon/error.hpp"

namespace {

constexpr int kUsageExitCode = 2;

// TODO: remove once the runtime exists
void PrintConfig(const cocoon::ContainerConfig& cfg) {
  std::cout << "rootfs: " << cfg.rootfs.string() << "\ncommand:";
  for (const auto& arg : cfg.command) {
    std::cout << ' ' << arg;
  }
  std::cout << '\n';
}

}  // namespace

/// Exits with 0 on success, 1 if a syscall failed, 2 on bad usage.
int main(int argc, char* argv[]) {
  try {
    auto cfg = cocoon::parse_args(argc, argv);
    if (!cfg) {
      return EXIT_SUCCESS;  // --help
    }
    PrintConfig(*cfg);
    return EXIT_SUCCESS;
  } catch (const cocoon::UsageError& e) {
    std::cerr << "cocoon: " << e.what() << '\n';
    return kUsageExitCode;
  } catch (const std::system_error& e) {
    std::cerr << "cocoon: " << e.what() << '\n';
    return EXIT_FAILURE;
  }
}
