#
# spec file for package minder-kmp
#
# Copyright (c) 2026 James "Jim" Ed Randson <jimedrand@disroot.org>
#
# This file is licensed under GPL-2.0-only.
#

%if 0%{?suse_version} >= 1699
%ifarch x86_64 aarch64
%define kmp_longterm 1
%endif
%endif

Name:           minder-kmp
Version:        0
Release:        0
Summary:        Minder portable C++17 IPC kernel module (openSUSE KMP)
License:        GPL-2.0-only
Group:          System/Kernel
URL:            https://github.com/jimedranddotorg/minder
Source0:        minder-%{version}.tar.gz
Source1:        minder-kmp-preamble
Source2:        minder-kmp.rpmlintrc
ExclusiveArch:  x86_64 aarch64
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
Minder is an independent C++17 IPC kernel driver for Linux. It provides native
/dev/minder* devices and the minder filesystem alongside /dev/binder* symlinks,
a binder filesystem alias, and MODULE_ALIAS("binder_linux") for seamless
compatibility with Waydroid and Android tools.

This package builds openSUSE Kernel Module Packages (KMP) for installed kernel
flavours (such as kernel-default and kernel-longterm) with boot autoload and
udev symlink rules.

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
%doc source/README.md source/docs/AIDL.md
%dir %{_modulesloaddir}
%{_modulesloaddir}/minder.conf
%{_udevrulesdir}/99-minder.rules

%changelog
