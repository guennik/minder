# Minder

**Minder** is an independent, portable C++17 IPC kernel driver for Linux and BSD systems.

When Linux 7.4 retired the classic `binder.c` driver in favor of a Rust-only replacement, systems without a kernel Rust toolchain—and non-Linux kernels like the BSDs—were left behind. Minder carries that C/C++ lineage forward on its own terms: a clean, self-contained C++17 IPC engine paired with small C11 platform adapters for each OS.

At the same time, Minder does not break your existing setup. It uses its own primary device nodes (`/dev/minder`, `/dev/hwminder`, `/dev/vndminder`) and filesystem (`minder`), while automatically creating `/dev/binder*` symlinks and a `binder` filesystem alias so Waydroid, LXC, `libbinder`, and Android 10–17 apps work out of the box.

## Highlights

- **Minder-first naming, zero broken tools:** Creates `/dev/minder*` and mounts as `minder`, with automatic `/dev/binder*` symlinks, a `binder` filesystem alias, and `MODULE_ALIAS("binder_linux")` for drop-in compatibility.
- **Android 10–17 AIDL support:** Works with modern AIDL parcels, scatter-gather buffers, file-descriptor passing, SELinux/LSM security contexts, `TF_CLEAR_BUF`, process freeze notifications, and `TF_UPDATE_TXN` coalescing. See [docs/AIDL.md](docs/AIDL.md) for examples.
- **Runs across OSes and architectures:** Shares one portable core across Linux (`x86_64` and `aarch64`, including 4K/16K/64K pages, Intel CET/IBT, ARM64 BTI, and Clang KCFI), FreeBSD, DragonFly BSD, NetBSD, and OpenBSD.
- **GCC and Clang friendly:** Builds with whichever compiler your kernel uses.
- **Built-in verbose test suite:** Ships a userspace test runner that prints step-by-step progress and catches hangs early with a 15-second watchdog, no root or kernel headers required.

## Architecture at a Glance

Minder splits into three layers so the core IPC logic never depends on OS headers:

```text
+-----------------------------------------------------------------------+
|  Public Interface (include/)                                          |
|  UAPI structs, core C entry points, and platform adapter contract     |
+-----------------------------------------------------------------------+
                                   |
                                   v
+-----------------------------------------------------------------------+
|  Portable Core Engine (core/)                                         |
|  Self-contained C++17 Minder IPC implementation                       |
+-----------------------------------------------------------------------+
                                   |
        +-------------+------------+------------+--------------+
        v             v            v            v              v
   pal/linux/   pal/freebsd/  pal/netbsd/  pal/openbsd/  pal/dragonfly/
                                                        (+ pal/userspace/)
```

Everything complicated—transactions, reference counting, scatter-gather buffers, process freezing, and range allocation—lives once in `core/`. Each operating system only provides basic primitives (locks, memory mappings, file descriptors, and device registration) in `pal/`.

## Getting Started on Linux

### What You Need

Install `make`, your running kernel's build headers, and a C++ compiler matching the one used to build your kernel (`g++` or `clang++`).

### Build and Install from Source

```sh
# Compile minder.ko against your running kernel
make modules

# Install the module, boot autoload config, and udev symlink rules
sudo make install

# Load it now (/dev/minder* appears, with /dev/binder* symlinks)
sudo modprobe minder
```

Building against another kernel tree or a Clang-built kernel? Pass `KDIR=/path/to/kernel/build` or `LLVM=1` to `make`. To remove everything later, run `sudo make uninstall`.

### Automatic Rebuilds with DKMS

If you want `minder.ko` rebuilt automatically whenever your distro updates the kernel:

```sh
sudo ./INSTALL.sh
```

The DKMS config detects Clang-built kernels automatically. To uninstall:

```sh
sudo ./UNINSTALL.sh
```

### Mounting `minderfs` (and `/dev/binderfs` Compatibility)

If you need dynamic device allocation or container isolation, mount Minder's filesystem and point `/dev/binderfs` at it:

```sh
sudo mkdir -p /dev/minderfs
sudo mount -t minder minder /dev/minderfs
sudo ln -sfn /dev/minderfs /dev/binderfs
```

Inside the mount, Minder creates `minder-control` and `minder*` nodes alongside VFS symlinks (`binder-control -> minder-control`, `binder -> minder`, and so on). Tools like Waydroid and LXC that run `mount -t binder binder /dev/binderfs` directly also continue to work without any tweaks.

### Packages and Prebuilt Releases

- **Release tarballs:** Unpack a release archive and run `sudo ./install.sh` (`sudo ./uninstall.sh` to remove). If the prebuilt module doesn't match your kernel, the installer compiles from the bundled source automatically.
- **RPM distributions:** Check [src-rpm/README.md](src-rpm/README.md) for openSUSE (KMP & DKMS), Mageia/OpenMandriva/ROSA, PCLinuxOS, and generic RPM specs.

## BSD Support

Minder runs natively on BSD kernels, creating `/dev/minder*` devices and `/dev/binder*` aliases or symlinks:

| Operating System | Build from Source | Prebuilt Package |
| --- | --- | --- |
| **FreeBSD** | `cd pal/freebsd && make && sudo kldload ./minder.ko` | Install the `.pkg` archive with `pkg add` |
| **DragonFly BSD** | `cd pal/dragonfly && make && kldload ./minder.ko` | Install the `.pkg` archive with `pkg add` |
| **NetBSD** | `cd pal/netbsd && make && modload ./minder.kmod` | Install the `.tgz` archive with `pkg_add` |
| **OpenBSD** | Static kernel integration — see [pal/openbsd/README.md](pal/openbsd/README.md) | Package includes an integration helper; see [pal/openbsd/README.md](pal/openbsd/README.md) |

## AIDL Guide, Wiki, and Running Tests

- **[Minder Wiki](wiki/Home.md)** (and the [GitHub Wiki tab](https://github.com/jimedranddotorg/minder/wiki)) — Beginner-friendly explanations, Linux & BSD setup, Waydroid/container guides, architecture internals, and porting docs.
- **[docs/AIDL.md](docs/AIDL.md)** — Quick guide to writing C++17 AIDL services with `AidlParcel` or running Android 10–17 AIDL binaries on Minder.

You can test the entire core engine and AIDL protocol in userspace without loading a kernel module:

```sh
make test        # Verbose C++17 & AIDL test suite with GCC
make test-asan   # Verbose suite with AddressSanitizer, LeakSanitizer, and UBSan
make test-clang  # Verbose suite compiled with Clang++
```

## Repository Layout

| Path | What's Inside |
| --- | --- |
| [include/](include/) | Public UAPI definitions, core C entry points, and the PAL interface |
| [core/](core/) | OS-independent C++17 Minder IPC engine |
| [pal/](pal/) | Platform adapters for Linux, FreeBSD, DragonFly, NetBSD, OpenBSD, and userspace |
| [tests/](tests/) | Verbose userspace test suite and the `AidlParcel` C++17 helper |
| [docs/](docs/) | Developer guides, starting with [docs/AIDL.md](docs/AIDL.md) |
| [wiki/](wiki/) | Source pages for the Minder GitHub Wiki (auto-synced via GitHub Actions) |
| [config/](config/) | Boot-time module autoload config and udev symlink rules |
| [packaging/](packaging/) | Hybrid tarball installer and BSD package builders |
| [src-rpm/](src-rpm/) | RPM `.spec` files for openSUSE, Mandriva-family, PCLinuxOS, and generic distros |
| [scripts/](scripts/) | Build, release, and tarball helper scripts |

## License

- **Core engine, headers, docs, and userspace tests** ([include/](include/), [core/](core/), [pal/userspace/](pal/userspace/), [tests/](tests/), [docs/](docs/)): Dual-licensed under `GPL-2.0-only OR BSD-3-Clause`.
- **BSD platform layers** ([pal/freebsd/](pal/freebsd/), [pal/dragonfly/](pal/dragonfly/), [pal/netbsd/](pal/netbsd/), [pal/openbsd/](pal/openbsd/)): Licensed under `BSD-3-Clause`.
- **Linux platform layer** ([pal/linux/](pal/linux/)): Licensed under `GPL-2.0-only`.

See [LICENSE](LICENSE) for the full license text.
