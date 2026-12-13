# Minder RPM Source & Packaging Matrix

This directory provides distribution-tailored RPM `.spec` files and source packaging metadata across multiple RPM families:

| Directory | Target Distributions | Packages | Init / Udev | Notes |
| --- | --- | --- | --- | --- |
| [opensuse/](opensuse/) | openSUSE Tumbleweed / Leap / MicroOS / SLES | `minder-kmp`, `minder-dkms` | `modules-load.d` + `udev` | OBS `%kernel_module_package` multi-flavour KMP + DKMS |
| [altlinux/](altlinux/) | ALT Linux (`p10`, `p11`, `Sisyphus`) | `kernel-source-minder`, `kernel-modules-minder`, `minder-dkms` | `modules-load.d` + `udev` | Follows `rpm-build-kernel` source + `%flavour` split |
| [pclinuxos/](pclinuxos/) | PCLinuxOS | `dkms-minder` | `/etc/modprobe.preload.d/minder` + `udev` | SysVinit-only; zero systemd deps, macros, or unit paths |
| [mandriva-family/](mandriva-family/) | Mageia, OpenMandriva Lx, ROSA Linux | `dkms-minder` | `modules-load.d` + `udev` | Safe `%mkrel` fallback; supports GCC and Clang kernels |
| [generic/](generic/) | Standard RPM Linux distributions | `minder-dkms`, `minder-source` | `modules-load.d` + `udev` | Zero vendor-specific macros; includes raw source RPM |

## Rolling Versioning & Creating the Source Tarball

Minder uses rolling release versions (`yymmdd-<6commit>`). Because RPM `Version:` fields cannot contain hyphens, all `.spec` files resolve `Version:` dynamically from Git as `yymmdd.<6commit>` (or accept `--define "minder_version <pkg_ver>"` when building outside a Git checkout).

From the repository root:

```sh
VER="$(./scripts/release-helper.sh rolling-version)"
PKG_VER="${VER//-/.}"
./scripts/set-version.sh "${VER}"
./scripts/make-source-tarball.sh "${PKG_VER}"
```

This creates `dist/minder-${PKG_VER}.tar.gz` ready to copy into `~/rpmbuild/SOURCES/` without hard-coding versions into any `.spec` file.

## Building Quick Reference

- **Automated CLI helper (recommended):**
  `./scripts/release-helper.sh rpm <flavor> dist`
  Supported flavors: `generic`, `opensuse-dkms`, `opensuse-kmp`, `altlinux`, `pclinuxos`, `mandriva-family`.
- **Generic RPM / DKMS:**
  `cp "dist/minder-${PKG_VER}.tar.gz" ~/rpmbuild/SOURCES/ && rpmbuild -ba src-rpm/generic/minder-dkms.spec`
- **PCLinuxOS:**
  `cp "dist/minder-${PKG_VER}.tar.gz" ~/rpmbuild/SOURCES/ && rpmbuild -ba src-rpm/pclinuxos/dkms-minder.spec`
- **Mageia / OpenMandriva / ROSA:**
  `cp "dist/minder-${PKG_VER}.tar.gz" ~/rpmbuild/SOURCES/ && rpmbuild -ba src-rpm/mandriva-family/dkms-minder.spec`
- **openSUSE OBS / osc:**
  Use files inside [opensuse/](opensuse/) with `osc build` (`_service` uses `%y%m%d.%h` rolling version formatting).
- **ALT Linux (Hasher / Gear):**
  Build as a non-root user: build `kernel-source-minder.spec` first, then `kernel-modules-minder.spec` per kernel flavour (or use `minder-dkms.spec`).
