/// @file
/// Entry point.

#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <system_error>

#include "cocoon/cli.hpp"
#include "cocoon/container.hpp"
#include "cocoon/error.hpp"

namespace {

/// cocoon itself failed, so the command never ran. Docker uses the same code.
constexpr int kRuntimeFailed = 125;

}  // namespace

/// Exits with the command's exit code (128 + N if signal N killed it), or 125 if cocoon itself
/// failed: bad usage, a failed syscall, or setup in the child.
int main(int argc, char* argv[]) {
  try {
    auto cfg = cocoon::parse_args(argc, argv);
    if (!cfg) {
      return EXIT_SUCCESS;  // --help
    }
    return cocoon::run_container(cfg.value());
  } catch (const cocoon::UsageError& e) {
    std::cerr << "cocoon: " << e.what() << '\n';
  } catch (const std::system_error& e) {
    std::cerr << "cocoon: " << e.what() << '\n';
  } catch (const std::logic_error& e) {
    std::cerr << "cocoon: bug: " << e.what() << '\n';
  } catch (const std::exception& e) {  // last: anything else, e.g. bad_alloc
    std::cerr << "cocoon: " << e.what() << '\n';
  }
  return kRuntimeFailed;
}
