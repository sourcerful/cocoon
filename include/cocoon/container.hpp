/// @file
/// Parent side: start the container and wait for it.

#ifndef COCOON_CONTAINER_HPP
#define COCOON_CONTAINER_HPP

#include "cocoon/config.hpp"

namespace cocoon {

/// How the child process is created.
enum class ChildCreationMethod {
  kAuto,    ///< clone3(), falling back to clone() if it fails with ENOSYS or EPERM
  kClone3,  ///< clone3() only
  kClone,   ///< clone() on a ChildStack only
};

/// Runs cfg.command in new PID, mount, UTS, IPC and network namespaces with cfg.hostname set,
/// and waits for it to exit. Needs root.
///
/// The command runs jailed in cfg.rootfs (via pivot_root) with fresh /proc, /dev and /tmp. Its
/// environment is PATH, HOME=/root and HOSTNAME, then cfg.env on top; nothing comes from the
/// host. The command is looked up in that PATH.
///
/// @return
///   - the command's exit code
///   - 125 if setup failed before the command started
///   - 127 if it couldn't be started
///   - 128 + N if it was killed by signal N (the same convention as a shell)
/// @throws std::system_error if creating, syncing with or waiting for the child fails
int run_container(const ContainerConfig& cfg,
                  ChildCreationMethod method = ChildCreationMethod::kAuto);

}  // namespace cocoon

#endif  // COCOON_CONTAINER_HPP
