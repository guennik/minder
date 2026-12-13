%{!?minder_version:%global minder_version %(TZ=UTC git show -s --format=%%cd.%%H --date=format-local:%%y%%m%%d HEAD 2>/dev/null | cut -c1-13 | grep -E '^[0-9][0-9][0-9][0-9][0-9][0-9]\.[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$' || ([ -r VERSION ] && tr -d '[:space:]' < VERSION | tr '-' '.' || echo 0))}
%define dkms_name minder
%define _dkms_src %{_usrsrc}/%{dkms_name}-%{version}
%define _minder_modloaddir %{?_modulesloaddir:%_modulesloaddir}%{!?_modulesloaddir:/etc/modules-load.d}
%define _minder_udevdir    %{?_udevrulesdir:%_udevrulesdir}%{!?_udevrulesdir:/lib/udev/rules.d}

Name:           dkms-minder
Version:        %{minder_version}
Release:        %{?mkrel:%mkrel 1}%{!?mkrel:1}
Summary:        Portable Android Binder IPC kernel module for Mageia / OpenMandriva / ROSA (DKMS)
License:        GPL-2.0-only
Group:          System/Kernel and hardware
URL:            https://github.com/jimedranddotorg/minder
Source0:        minder-%{version}.tar.gz
BuildArch:      noarch

Requires:       dkms
Requires:       gcc-c++
Requires:       make
Provides:       anbox-modules-dkms = %{version}-%{release}
Provides:       binder-dkms = %{version}-%{release}
Provides:       minder-dkms = %{version}-%{release}
Conflicts:      anbox-modules-dkms
Conflicts:      binder-dkms

%description
Mandriva-family (Mageia, OpenMandriva Lx, ROSA Linux) DKMS source package for
Minder, a portable out-of-tree Android Binder IPC kernel driver with a
freestanding C++17 core and a C11 Linux Kernel PAL (builds minder.ko with alias
binder_linux). Kbuild automatically selects clang++ when targeting Clang-built
kernels or g++ for GCC-built kernels.

%prep
%setup -q -n minder-%{version}

%build
# Module compilation is handled by DKMS against installed kernel-devel headers.

%install
install -d -m 0755 "%{buildroot}%{_dkms_src}/pal"
cp -a VERSION Kbuild Makefile dkms.conf LICENSE README.md include core config "%{buildroot}%{_dkms_src}/"
cp -a pal/linux "%{buildroot}%{_dkms_src}/pal/"

install -D -m 0644 config/minder.conf "%{buildroot}%{_minder_modloaddir}/minder.conf"
install -D -m 0644 config/99-minder.rules "%{buildroot}%{_minder_udevdir}/99-minder.rules"

%post
if [ -x /usr/sbin/dkms ] || command -v dkms >/dev/null 2>&1; then
    dkms add -m %{dkms_name} -v %{version} --rpm_safe_upgrade >/dev/null 2>&1 || :
    for kdir in /lib/modules/*/build; do
        [ -d "$kdir" ] || continue
        kver="${kdir#/lib/modules/}"
        kver="${kver%/build}"
        dkms build -m %{dkms_name} -v %{version} -k "$kver" >/dev/null 2>&1 || :
        dkms install -m %{dkms_name} -v %{version} -k "$kver" >/dev/null 2>&1 || :
    done
fi

%preun
if [ "$1" -eq 0 ] && command -v dkms >/dev/null 2>&1; then
    dkms remove -m %{dkms_name} -v %{version} --all --rpm_safe_upgrade >/dev/null 2>&1 || :
fi

%files
%license LICENSE
%doc README.md
%{_dkms_src}
%{_minder_modloaddir}/minder.conf
%{_minder_udevdir}/99-minder.rules

%changelog
* Sat Dec 05 2026 James Ed Randson <jimedrand@disroot.org> 2.0.0-1
- Initial Mandriva-family (Mageia, OpenMandriva Lx, ROSA) DKMS package for Minder
