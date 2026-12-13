%{!?minder_version:%global minder_version %(TZ=UTC git show -s --format=%%cd.%%H --date=format-local:%%y%%m%%d HEAD 2>/dev/null | cut -c1-13 | grep -E '^[0-9][0-9][0-9][0-9][0-9][0-9]\.[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$' || ([ -r VERSION ] && tr -d '[:space:]' < VERSION | tr '-' '.' || echo 0))}
%define dkms_name minder
%define _dkms_src %{_usrsrc}/%{dkms_name}-%{version}

Name:           dkms-minder
Version:        %{minder_version}
Release:        1pclos2026
Summary:        Portable Android Binder IPC kernel module for PCLinuxOS (DKMS)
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
PCLinuxOS SysVinit-compatible DKMS source package for Minder, a portable
out-of-tree Android Binder IPC kernel driver with a freestanding C++17 core and
a C11 Linux Kernel PAL (builds minder.ko with alias binder_linux). Uses
/etc/modprobe.preload.d/minder and udev permissions for SysVinit boots.

%prep
%setup -q -n minder-%{version}

%build
# Module compilation is handled by DKMS against installed kernel-devel trees.

%install
install -d -m 0755 "%{buildroot}%{_dkms_src}/pal"
cp -a VERSION Kbuild Makefile dkms.conf LICENSE README.md include core config "%{buildroot}%{_dkms_src}/"
cp -a pal/linux "%{buildroot}%{_dkms_src}/pal/"

install -D -m 0644 config/minder.conf "%{buildroot}/etc/modprobe.preload.d/minder"
install -D -m 0644 config/99-minder.rules "%{buildroot}/etc/udev/rules.d/99-minder.rules"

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
if [ -x /sbin/modprobe ]; then
    /sbin/modprobe minder >/dev/null 2>&1 || :
fi

%preun
if [ "$1" -eq 0 ]; then
    if [ -x /sbin/rmmod ] && /sbin/lsmod 2>/dev/null | grep -q '^minder\b'; then
        /sbin/rmmod minder >/dev/null 2>&1 || :
    fi
    if command -v dkms >/dev/null 2>&1; then
        dkms remove -m %{dkms_name} -v %{version} --all --rpm_safe_upgrade >/dev/null 2>&1 || :
    fi
fi

%files
%license LICENSE
%doc README.md
%{_dkms_src}
%config(noreplace) /etc/modprobe.preload.d/minder
%config(noreplace) /etc/udev/rules.d/99-minder.rules

%changelog
* Sat Dec 05 2026 James Ed Randson <jimedrand@disroot.org> 2.0.0-1pclos2026
- Initial PCLinuxOS SysVinit DKMS package for Minder
