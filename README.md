# Minder

**Minder** is a portable, out-of-tree Android Binder IPC kernel driver for Linux and BSD systems. It enables Android environments and Binder-based software to run on systems whose kernels do not include or enable Binder out of the box.

Under the hood, Minder separates a self-contained C++17 Binder engine from thin, OS-specific platform adapters, making it straightforward to maintain, port, and test across operating systems.

## Features

- **Drop-in Linux compatibility:** Registers as `minder` with a `binder_linux` alias so existing tools work without changes, and includes `binderfs` support.
- **Cross-platform architecture:** Shares a single OS-independent core across Linux, FreeBSD, DragonFly BSD, NetBSD, and OpenBSD.
- **Compiler-agnostic:** Builds cleanly with both GCC and Clang.
- **Flexible installation:** Supports building from source, DKMS, Debian/Ubuntu packages, RPM packages, prebuilt tarballs, and native BSD packages.
- **Userspace testing:** Includes a standalone host test suite that verifies the core engine without requiring kernel headers.

## How It Works

Minder is organized into three clean layers:

```text
+-----------------------------------------------------------------------+
|  Public Interface (include/)                                          |
|  UAPI definitions, core entry points, and platform adapter contract   |
+-----------------------------------------------------------------------+
                                   |
                                   v
+-----------------------------------------------------------------------+
|  Portable Core Engine (core/)                                         |
|  Self-contained C++17 Binder IPC implementation                       |
+-----------------------------------------------------------------------+
                                   |
        +-------------+------------+------------+--------------+
        v             v            v            v              v
   pal/linux/   pal/freebsd/  pal/netbsd/  pal/openbsd/  pal/dragonfly/
                                                        (+ pal/userspace/)
```

All Binder logic lives in `core/` without direct operating-system dependencies. Each OS only implements a small platform abstraction layer under `pal/`, and `pal/userspace/` lets the entire core run and be tested as a normal program on your host machine.

## Getting Started (Linux)

### Prerequisites

Install your system's kernel headers, `make`, and a C++ compiler matching the compiler used to build your kernel (`g++` or `clang++`).

### Build and Install from Source

```sh
# Build the kernel module against the running kernel
make modules

# Install the module, boot-time load config, and udev rules
sudo make install

# Load the module
sudo modprobe minder   # or: sudo modprobe binder_linux
```

To target a different kernel tree or force Clang/LLVM, pass `KDIR=/path/to/kernel/build` or `LLVM=1` to `make`. To uninstall later, run `sudo make uninstall`.

### Install with DKMS

To rebuild the module automatically whenever your kernel is updated:

```sh
sudo ./INSTALL.sh
```

To remove the DKMS installation:

```sh
sudo ./UNINSTALL.sh
```

### Mounting `binderfs`

If your system or container manager does not mount `binderfs` automatically, you can mount it manually:

```sh
sudo mkdir -p /dev/binderfs
sudo mount -t binder binder /dev/binderfs
```

### Other Installation Options

- **Prebuilt tarballs:** Extract a release archive and run `sudo ./install.sh` (or `sudo ./uninstall.sh` to remove). If the prebuilt module does not match your running kernel, the installer automatically falls back to building from the included source.
- **Debian / Ubuntu:** Build a DKMS `.deb` package using the packaging metadata in [debian/](debian/).
- **RPM distributions:** See [src-rpm/README.md](src-rpm/README.md) for RPM and DKMS packaging instructions.

## BSD Support

Minder provides native platform layers and packages for BSD kernels:

| Operating System | Build from Source | Prebuilt Package |
| --- | --- | --- |
| **FreeBSD** | `cd pal/freebsd && make && sudo kldload ./minder.ko` | Install the `.pkg` archive with `pkg add` |
| **DragonFly BSD** | `cd pal/dragonfly && make && kldload ./minder.ko` | Install the `.pkg` archive with `pkg add` |
| **NetBSD** | `cd pal/netbsd && make && modload ./minder.kmod` | Install the `.tgz` archive with `pkg_add` |
| **OpenBSD** | Static kernel integration — see [pal/openbsd/README.md](pal/openbsd/README.md) | Package includes integration helper; see [pal/openbsd/README.md](pal/openbsd/README.md) |

## Running Tests

You can verify the core Binder implementation directly in userspace without kernel headers installed:

```sh
make test        # Run with GCC
make test-asan   # Run with GCC, AddressSanitizer, and UndefinedBehaviorSanitizer
make test-clang  # Run with Clang
```

## Project Layout

| Path | Description |
| --- | --- |
| [include/](include/) | Public UAPI headers, core C API, and platform abstraction contract |
| [core/](core/) | OS-independent C++17 Binder IPC engine |
| [pal/](pal/) | Platform abstraction layers for Linux, BSD systems, and userspace |
| [tests/](tests/) | Standalone host test suite |
| [config/](config/) | Boot-time module loading config and udev permission rules |
| [packaging/](packaging/) | Tarball installer and BSD packaging assets |
| [debian/](debian/) | Debian and Ubuntu DKMS packaging |
| [src-rpm/](src-rpm/) | RPM packaging definitions and guides |
| [scripts/](scripts/) | Build and packaging helper scripts |

## License

- **Core engine, headers, and userspace tests** ([include/](include/), [core/](core/), [pal/userspace/](pal/userspace/), [tests/](tests/)): Dual-licensed under `GPL-2.0-only OR BSD-3-Clause`.
- **BSD platform layers** ([pal/freebsd/](pal/freebsd/), [pal/dragonfly/](pal/dragonfly/), [pal/netbsd/](pal/netbsd/), [pal/openbsd/](pal/openbsd/)): Licensed under `BSD-3-Clause`.
- **Linux platform layer** ([pal/linux/](pal/linux/)): Licensed under `GPL-2.0-only`.

See [LICENSE](LICENSE) for full license text.
