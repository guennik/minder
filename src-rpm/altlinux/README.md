# Minder on ALT Linux (p10 / p11 / Sisyphus)

ALT Linux separates kernel module packaging into an architecture-independent `kernel-source-*` package (installed under `/usr/src/kernel/sources/`) and per-flavour `kernel-modules-*-<flavour>` packages (`un-def`, `std-def`, etc.), with DKMS also supported via `minder-dkms`.

> Note: ALT Linux's `rpmbuild` policy disallows building packages as `root`. Run all `rpmbuild` commands as a regular unprivileged user.

## Option A: Native `rpm-build-kernel` Build (Hasher / Gear / rpmbuild)

1. Sync rolling version metadata and generate the RPM source tarball:

   ```sh
   VER="$(./scripts/release-helper.sh rolling-version)"
   PKG_VER="${VER//-/.}"
   ./scripts/set-version.sh "${VER}"
   ./scripts/make-source-tarball.sh "${PKG_VER}"
   mkdir -p ~/RPM/SOURCES
   cp "dist/minder-${PKG_VER}.tar.gz" ~/RPM/SOURCES/
   ```

2. Build and install `kernel-source-minder`:

   ```sh
   rpmbuild -ba src-rpm/altlinux/kernel-source-minder.spec
   sudo apt-get install ~/RPM/RPMS/noarch/kernel-source-minder-*.noarch.rpm
   ```

3. Build `kernel-modules-minder-<flavour>` inside Hasher (`hsh`) or with `rpmbuild` for your target kernel flavour:

   ```sh
   rpmbuild -ba \
     --define "flavour un-def" \
     --define "kversion <kversion>" \
     --define "krelease <krelease>" \
     --define "kcode <kcode>" \
     src-rpm/altlinux/kernel-modules-minder.spec
   ```

## Option B: ALT Linux DKMS (`minder-dkms`)

```sh
sudo apt-get install dkms gcc-c++ kernel-headers-modules-un-def
./scripts/release-helper.sh rpm altlinux dist
sudo apt-get install dist/minder-dkms-*.noarch.rpm
```
