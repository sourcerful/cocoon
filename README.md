cocoon

A lightweight Linux container runtime built from scratch in C++17.

Isolates processes using Linux kernel primitives — namespaces, cgroups v2, pivot_root, capabilities, and seccomp-BPF.

## Build

```sh
cmake -B build
cmake --build build -j
./scripts/setup_rootfs.sh   # downloads an Alpine mini rootfs into ./rootfs
```

## Usage

cocoon needs root to create namespaces.

```
sudo ./build/cocoon run [OPTIONS] <rootfs> <command> [args...]
```

| Option | Meaning |
| :--- | :--- |
| `--memory-max <size>` | Memory limit, e.g. `100M`, `512M`, `1G` |
| `--cpu-max <quota,period>` | CPU limit in µs, e.g. `50000,100000` for 50% of one CPU |
| `--pids-max <n>` | Max number of processes |
| `--hostname <name>` | Container hostname (default: `cocoon`) |
| `--env KEY=VALUE` | Set an environment variable (repeatable) |
| `--verbose` | Print each step as it runs |
| `--dry-run` | Print the setup steps without running them |
| `-h`, `--help` | Show help |

Options go before `<rootfs>`; everything after it is the command.

> The resource limits (`--memory-max`, `--cpu-max`, `--pids-max`) are a work in progress.

### Examples

```sh
# interactive shell
sudo ./build/cocoon run ./rootfs /bin/sh

# custom hostname and environment
sudo ./build/cocoon run --hostname box --env HOME=/root --env FOO=bar ./rootfs /bin/sh

# run one command; arguments after the rootfs belong to it
sudo ./build/cocoon run ./rootfs ls -la /

# limit memory and processes
sudo ./build/cocoon run --memory-max 50M --pids-max 20 ./rootfs /bin/sh
```

### Exit codes

| Code | Meaning |
| :--- | :--- |
| command's own code | The command ran and exited |
| `127` | The command could not be executed (e.g. not found) |
| `128 + N` | The command was killed by signal `N` |
| `125` | cocoon itself failed (bad usage, failed syscall, setup error) |
