# Generic Vendor-Macro-Free RPM Packaging

These specs work on standard RPM distributions without vendor-specific macros such as openSUSE `%kernel_module_package`, ALT `rpm-build-kernel`, or Mandriva `%mkrel`.

## Prepare Rolling Version & Source Tarball

From the repository root:

```sh
VER="$(./scripts/release-helper.sh rolling-version)"
PKG_VER="${VER//-/.}"
./scripts/set-version.sh "${VER}"
./scripts/make-source-tarball.sh "${PKG_VER}"
mkdir -p ~/rpmbuild/SOURCES
cp "dist/minder-${PKG_VER}.tar.gz" ~/rpmbuild/SOURCES/
```

## `minder-dkms.spec` (DKMS Auto-Build Package)

```sh
rpmbuild -ba src-rpm/generic/minder-dkms.spec
```

## `minder-source.spec` (Raw Source Tree in `/usr/src/minder-<version>`)

Installs the complete source tree (Linux + BSD PALs, freestanding core, tests, scripts) into `/usr/src/minder-${PKG_VER}` with no DKMS dependency:

```sh
rpmbuild -ba src-rpm/generic/minder-source.spec
```

Build manually from `/usr/src/minder-${PKG_VER}`:

```sh
make -C "/usr/src/minder-${PKG_VER}" modules
sudo make -C "/usr/src/minder-${PKG_VER}" install
```

Or build both RPM and SRPM packages in one step with:

```sh
./scripts/release-helper.sh rpm generic dist
```
