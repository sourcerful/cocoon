/// @file
/// Child side: move the container into its own root filesystem.

#ifndef COCOON_ROOTFS_HPP
#define COCOON_ROOTFS_HPP

#include <filesystem>

namespace cocoon {

/// Makes @p rootfs the root of the calling process's mount namespace, with fresh /proc, /dev
/// and /tmp, and detaches the host's filesystem so no path leads back to it.
///
/// Only call it in the container's child: it needs its own mount namespace (or it would change
/// the host's mounts) and must run after the PID namespace exists, so /proc shows the
/// container's processes. Needs root.
///
/// @param rootfs  directory holding the container's files, e.g. an extracted Alpine minirootfs
/// @throws std::system_error if a mount or pivot_root step fails
void enter_rootfs(const std::filesystem::path& rootfs);

}  // namespace cocoon

#endif  // COCOON_ROOTFS_HPP
