/// @file
/// Child side: move the container into its own root filesystem.

#include "cocoon/rootfs.hpp"

#include <sys/mount.h>
#include <sys/stat.h>
#include <sys/syscall.h>
#include <sys/sysmacros.h>  // makedev
#include <unistd.h>

#include <array>
#include <cerrno>
#include <string>

#include "cocoon/error.hpp"

namespace cocoon {

namespace {

/// Where the host's root sits between pivot_root and the final unmount.
constexpr const char* kOldRoot = "/.old_root";

/// mount(), throwing with the target in the message.
void Mount(const char* source, const std::string& target, const char* type, unsigned long flags,
           const char* data = nullptr) {
  if (mount(source, target.c_str(), type, flags, data) < 0) {
    cocoon::throw_system_error("mount " + target);
  }
}

/// mkdir() that's fine if the directory is already there (e.g. left over from an earlier run).
void MakeDir(const std::string& path, mode_t mode) {
  if (mkdir(path.c_str(), mode) < 0 && errno != EEXIST) {
    cocoon::throw_system_error("mkdir " + path);
  }
}

/// Swaps the namespace's root mount for @p root and moves into it. The host's root ends up at
/// kOldRoot, still mounted.
void PivotInto(const std::string& root) {
  std::string old_root = root + kOldRoot;

  // put_old has to be a directory inside the new root
  MakeDir(old_root, 0700);
  if (syscall(SYS_pivot_root, root.c_str(), old_root.c_str()) < 0) {
    cocoon::throw_system_error("pivot_root " + root);
  }
  if (chdir("/") < 0) {
    cocoon::throw_system_error("chdir /");
  }
}

/// A tmpfs /dev with only the harmless devices, instead of the host's real disks.
void MakeDev() {
  MakeDir("/dev", 0755);
  Mount("tmpfs", "/dev", "tmpfs", MS_NOSUID | MS_NOEXEC, "mode=755");

  struct Device {
    const char* path;
    unsigned int major;
    unsigned int minor;
  };
  constexpr std::array<Device, 6> kDevices{{
      {"/dev/null", 1, 3},
      {"/dev/zero", 1, 5},
      {"/dev/full", 1, 7},
      {"/dev/random", 1, 8},
      {"/dev/urandom", 1, 9},
      {"/dev/tty", 5, 0},
  }};
  for (const auto& dev : kDevices) {
    if (mknod(dev.path, S_IFCHR | 0666, makedev(dev.major, dev.minor)) < 0) {
      cocoon::throw_system_error(std::string("mknod ") + dev.path);
    }
    // mknod applies our umask (usually 022), so set the mode again
    if (chmod(dev.path, 0666) < 0) {
      cocoon::throw_system_error(std::string("chmod ") + dev.path);
    }
  }

  struct Link {
    const char* target;
    const char* path;
  };
  constexpr std::array<Link, 4> kLinks{{
      {"/proc/self/fd", "/dev/fd"},
      {"/proc/self/fd/0", "/dev/stdin"},
      {"/proc/self/fd/1", "/dev/stdout"},
      {"/proc/self/fd/2", "/dev/stderr"},
  }};
  for (const auto& link : kLinks) {
    if (symlink(link.target, link.path) < 0) {
      cocoon::throw_system_error(std::string("symlink ") + link.path);
    }
  }
}

/// Unhooks the host's root from this namespace, so no path leads back to it.
void DetachOldRoot() {
  // MNT_DETACH: unhook it now, even though the host is still using those mounts
  if (umount2(kOldRoot, MNT_DETACH) < 0) {
    cocoon::throw_system_error(std::string("umount ") + kOldRoot);
  }
  if (rmdir(kOldRoot) < 0) {
    cocoon::throw_system_error(std::string("rmdir ") + kOldRoot);
  }
}

}  // namespace

void enter_rootfs(const std::filesystem::path& rootfs) {
  // absolute, with symlinks resolved; throws filesystem_error (also system_error)
  // if the directory doesn't exist.
  const std::string root = std::filesystem::canonical(rootfs).string();

  // stop mount events flowing between us and the host, in both directions
  Mount(nullptr, "/", nullptr, MS_REC | MS_PRIVATE);
  // pivot_root needs the new root to be a mount point, not just a directory
  Mount(root.c_str(), root, nullptr, MS_BIND | MS_REC);

  PivotInto(root);

  // a fresh procfs for our PID namespace: /proc/1 is the container's command
  MakeDir("/proc", 0555);
  Mount("proc", "/proc", "proc", MS_NOSUID | MS_NODEV | MS_NOEXEC);

  MakeDev();

  // a private, in-memory /tmp that disappears with the container
  MakeDir("/tmp", 01777);
  Mount("tmpfs", "/tmp", "tmpfs", MS_NOSUID | MS_NODEV, "mode=1777");

  DetachOldRoot();
}

}  // namespace cocoon
