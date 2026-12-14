#!/usr/bin/env bash
set -euo pipefail

VERSION="2.0.0"
PKG_NAME="minder"
DKMS_SRC="/usr/src/${PKG_NAME}-${VERSION}"

run_root() {
	if [ "${EUID}" -ne 0 ]; then
		sudo "$@"
	else
		"$@"
	fi
}

if grep -qE '^minder\b' < <(lsmod 2>/dev/null || true); then
	run_root modprobe -r minder || true
fi

for compat_link in /dev/binder /dev/hwbinder /dev/vndbinder; do
	if [ -L "${compat_link}" ] && [ ! -e "${compat_link}" ]; then
		run_root rm -f "${compat_link}" || true
	fi
done

if command -v dkms >/dev/null 2>&1; then
	if grep -q "${PKG_NAME}" < <(dkms status -m "${PKG_NAME}" -v "${VERSION}" 2>/dev/null || true); then
		run_root dkms remove "${PKG_NAME}/${VERSION}" --all || true
	fi
fi

run_root rm -rf "${DKMS_SRC}"
run_root rm -f /etc/modules-load.d/minder.conf
run_root rm -f /etc/modprobe.preload.d/minder
run_root rm -f /etc/udev/rules.d/99-minder.rules
run_root udevadm control --reload-rules >/dev/null 2>&1 || true

echo "Minder ${VERSION} uninstalled."
