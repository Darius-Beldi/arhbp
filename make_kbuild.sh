#!/bin/bash

set -Eeuxo pipefail
IFS=$'\n'

# Configure and fully build the kernel tree in kbuild/, with any extra make
# arguments given. A full build (not just modules_prepare) also writes
# Module.symvers, the list of symbols the kernel exports, so modpost can check
# the symbols a module uses, as with a distribution's headers package.
function build_kernel() {
	pushd kbuild

	make "$@" olddefconfig
	make "$@" -j"$(nproc)"

	popd
}

function make_orb() {
	kernel_version="$(uname --kernel-release | cut --delimiter - --fields 1)"
	git clone --depth 1 --branch "v${kernel_version}" https://git.kernel.org/pub/scm/linux/kernel/git/stable/linux.git kbuild

	zcat /proc/config.gz > kbuild/.config
	# OrbStack's /proc/config.gz is only part of the kernel's configuration.
	# olddefconfig gives every option it leaves out its default, which is off
	# for CONFIG_USB, although the running kernel has the USB core built in.
	# Without it, Module.symvers has no USB symbols, and USB drivers (lab 9)
	# fail in modpost.
	kbuild/scripts/config --file kbuild/.config --enable USB
	build_kernel LLVM=1

	# Apply the custom header patches
	tar xf /sys/kernel/kheaders.tar.xz -C kbuild .
}

function make_wsl() {
	kernel_version="$(uname --kernel-release | cut --delimiter - --fields 1)"
	git clone --depth 1 --branch "linux-msft-wsl-${kernel_version}" https://github.com/microsoft/WSL2-Linux-Kernel.git kbuild

	build_kernel LOCALVERSION=
}

function make_linux() {
	if [[ ! -d "/lib/modules/$(uname -r)/build" ]]; then
		os_family="$(. /etc/os-release 2>/dev/null && echo "${ID_LIKE:-$ID}")"

		if [[ "${os_family}" == *"debian"* ]]; then
			sudo apt-get update
			sudo apt-get install --yes "linux-headers-$(uname -r)"
		elif [[ "${os_family}" == *"rhel"* || "${os_family}" == *"fedora"* ]]; then
			sudo dnf install --yes "kernel-devel-$(uname -r)"
		elif [[ "${os_family}" == *"suse"* ]]; then
			kernel_release="$(uname -r)"
			flavor="${kernel_release##*-}"
			sudo zypper --non-interactive install "kernel-${flavor}-devel"
		else
			echo "Please provide /lib/modules/$(uname -r)/build" >&2
			exit 1
		fi
	fi

	ln -s "/lib/modules/$(uname -r)/build" kbuild
}

if [[ "$(uname -r)" == *"orbstack"* ]]; then
	make_orb
elif [[ "$(uname -r)" == *"microsoft"* || "$(uname -r)" == *"WSL"* ]]; then
	make_wsl
else
	make_linux
fi
