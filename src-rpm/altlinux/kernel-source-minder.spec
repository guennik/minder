%{!?minder_version:%global minder_version %(TZ=UTC git show -s --format=%%cd.%%H --date=format-local:%%y%%m%%d HEAD 2>/dev/null | cut -c1-13 | grep -E '^[0-9][0-9][0-9][0-9][0-9][0-9]\.[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$' || ([ -r VERSION ] && tr -d '[:space:]' < VERSION | tr '-' '.' || echo 0))}
%define module_name minder
%define kernel_srcdir %{?kernel_src:%kernel_src}%{!?kernel_src:%_usrsrc/kernel/sources}

Name:           kernel-source-%module_name
Version:        %{minder_version}
Release:        alt1
Summary:        Portable Android Binder IPC kernel module sources
License:        GPL-2.0-only
Group:          Development/Kernel
URL:            https://github.com/jimedranddotorg/minder
BuildArch:      noarch
Source0:        minder-%{version}.tar.gz

BuildRequires:  tar
BuildRequires:  bzip2
Provides:       kernel-source-binder = %version-%release

%description
Minder is a portable, out-of-tree Android Binder IPC kernel driver built around
a freestanding C++17 core and a C11 Linux Kernel Platform Abstraction Layer.
This package provides the raw source tarball formatted for ALT Linux
rpm-build-kernel module builds.

%prep
%setup -n minder-%{version}

%install
stage="kernel-source-%module_name-%version"
rm -rf "$stage"
mkdir -p "$stage/pal"
cp -a VERSION Kbuild Makefile dkms.conf LICENSE README.md include core config "$stage/"
cp -a pal/linux "$stage/pal/"

mkdir -p "%{buildroot}%kernel_srcdir"
tar -cjf "%{buildroot}%kernel_srcdir/kernel-source-%module_name-%version.tar.bz2" "$stage"

%files
%doc README.md
%license LICENSE
%kernel_srcdir/kernel-source-%module_name-%version.tar.bz2

%changelog
* Sat Dec 05 2026 James Ed Randson <jimedrand@disroot.org> 2.0.0-alt1
- Initial ALT Linux kernel-source-minder package
