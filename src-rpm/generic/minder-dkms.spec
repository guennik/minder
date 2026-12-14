%{!?minder_version:%global minder_version %(TZ=UTC git show -s --format=%%cd.%%H --date=format-local:%%y%%m%%d HEAD 2>/dev/null | cut -c1-13 | grep -E '^[0-9][0-9][0-9][0-9][0-9][0-9]\.[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]$' || ([ -r VERSION ] && tr -d '[:space:]' < VERSION | tr '-' '.' || echo 0))}
%define dkms_name minder
%define _dkms_src %{_usrsrc}/%{dkms_name}-%{version}

Name:           minder-dkms
Version:        %{minder_version}
Release:        1
Summary:        Minder portable C++17 IPC kernel module (Generic DKMS)
License:        GPL-2.0-only
Group:          System Environment/Kernel
URL:            https://github.com/jimedranddotorg/minder
Source0:        minder-%{version}.tar.gz
BuildArch:      noarch

Requires:       dkms
Requires:       gcc-c++
Requires:       make
Provides:       anbox-modules-dkms = %{version}-%{release}
Provides:       binder-dkms = %{version}-%{release}
Conflicts:      anbox-modules-dkms
Conflicts:      binder-dkms

%description
DKMS source package for Minder, an independent C++17 IPC kernel driver for
Linux. Minder exposes native /dev/minder* nodes and the minder filesystem while
providing /dev/binder* symlinks, a binder filesystem alias, and the
binder_linux module alias so Android and container tools work out of the box.

%prep
%setup -q -n minder-%{version}

%build
# Built via DKMS against installed kernel headers.

%install
install -d -m 0755 "%{buildroot}%{_dkms_src}/pal"
cp -a VERSION Kbuild Makefile dkms.conf LICENSE README.md include core config "%{buildroot}%{_dkms_src}/"
cp -a pal/linux "%{buildroot}%{_dkms_src}/pal/"

install -D -m 0644 config/minder.conf "%{buildroot}/etc/modules-load.d/minder.conf"
install -D -m 0644 config/99-minder.rules "%{buildroot}/lib/udev/rules.d/99-minder.rules"

%post
if command -v dkms >/dev/null 2>&1; then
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
%config(noreplace) /etc/modules-load.d/minder.conf
%config(noreplace) /lib/udev/rules.d/99-minder.rules

%changelog
* Sat Dec 05 2026 James Ed Randson <jimedrand@disroot.org> - 2.0.0-1
- Initial generic vendor-macro-free DKMS RPM package
