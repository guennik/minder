#
# spec file for package minder-kmp (openSUSE / SUSE KMP)
#
# Copyright (c) 2026 Minder contributors
#
# This file is licensed under GPL-2.0-only.
#

%if 0%{?suse_version} >= 1699
%ifarch x86_64 aarch64
%define kmp_longterm 1
%endif
%endif

%{!?minder_version:%global minder_version %(TZ=UTC git show -s --format=%%cd.%%H --date=format-local:%%y%%m%%d HEAD 2>/dev/null | cut -c1-13 | grep -E '^[0-9][0-9][0-9][0-9][0-9][0-9]\.[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$' || ([ -r VERSION ] && tr -d '[:space:]' < VERSION | tr '-' '.' || echo 0))}

Name:           minder-kmp
Version:        %{minder_version}
Release:        0
Summary:        Portable Android Binder IPC kernel module (openSUSE KMP)
License:        GPL-2.0-only
Group:          System/Kernel
URL:            https://github.com/jimedranddotorg/minder
Source0:        minder-%{version}.tar.gz
Source1:        minder-kmp-preamble
Source2:        minder-kmp.rpmlintrc

BuildRequires:  %{kernel_module_package_buildreqs}
BuildRequires:  gcc-c++
BuildRequires:  kmod
BuildRequires:  pesign-obs-integration
%if 0%{?kmp_longterm}
BuildRequires:  kernel-syms-longterm
%endif

%define _kmp_cert %(test -f %{_sourcedir}/_projectcert.crt && echo "-c %{_sourcedir}/_projectcert.crt" || echo "")
%kernel_module_package -n minder -p %{SOURCE1} -x debug -x trace %{_kmp_cert}

%description
Minder is a portable, out-of-tree Android Binder IPC kernel driver built around
a self-contained C++17 core and a thin C11 Linux Kernel Platform Abstraction
Layer (builds minder.ko with MODULE_ALIAS("binder_linux")).

This package provides the openSUSE Kernel Module Package (KMP) variants built
against installed kernel flavours (including kernel-default and kernel-longterm
on Tumbleweed) along with boot-time autoload and udev rules.

%prep
%autosetup -n minder-%{version}
set -- *
mkdir -p source
mv "$@" source/ || true
mkdir -p obj

%build
for flavor in %{flavors_to_build}; do
    rm -rf "obj/$flavor"
    mkdir -p "obj/$flavor"
    cp -a source/VERSION source/Kbuild source/Makefile source/include source/core source/config "obj/$flavor/"
    mkdir -p "obj/$flavor/pal"
    cp -a source/pal/linux "obj/$flavor/pal/"
    %make_build V=1 -C %{kernel_source $flavor} %{?linux_make_arch} modules M="$PWD/obj/$flavor"
done

%install
export INSTALL_MOD_PATH=%{buildroot}
export INSTALL_MOD_DIR='%{?kernel_module_package_moddir}%{!?kernel_module_package_moddir:updates}'

for flavor in %{flavors_to_build}; do
    make V=1 -C %{kernel_source $flavor} modules_install M="$PWD/obj/$flavor"
done

export BRP_PESIGN_FILES='*.ko'

install -D -m 0644 source/config/minder.conf "%{buildroot}%{_modulesloaddir}/minder.conf"
install -D -m 0644 source/config/99-minder.rules "%{buildroot}%{_udevrulesdir}/99-minder.rules"

%files
%license source/LICENSE
%doc source/README.md
%dir %{_modulesloaddir}
%{_modulesloaddir}/minder.conf
%{_udevrulesdir}/99-minder.rules

%changelog
* Sat Dec 05 2026 James Ed Randson <jimedrand@disroot.org> - 2.0.0-0
- Initial Minder KMP release replacing legacy anbox-kmp with C++17 Binder IPC
