#!/usr/bin/env bash
# Nelva - portable installer
# Copyright (c) 2026 Ntando Khanyile <cynthefer@gmail.com>
# SPDX-License-Identifier: MIT
#
# Usage:  ./install.sh [--prefix DIR] [--no-deps] [--uninstall]
#
set -euo pipefail

PREFIX="/usr"
NO_DEPS=0
UNINSTALL=0
VERSION="0.0.1"

for arg in "$@"; do
    case "$arg" in
        --prefix=*)  PREFIX="${arg#*=}" ;;
        --prefix)    shift; PREFIX="$1" ;;
        --no-deps)   NO_DEPS=1 ;;
        --uninstall) UNINSTALL=1 ;;
        -h|--help)
            sed -n '2,10p' "$0" | sed 's/^# \{0,1\}//'
            exit 0 ;;
        *) echo "Unknown option: $arg"; exit 1 ;;
    esac
done

c_red()   { printf '\033[31m%s\033[0m\n' "$*"; }
c_green() { printf '\033[32m%s\033[0m\n' "$*"; }
c_blue()  { printf '\033[34m%s\033[0m\n' "$*"; }
die()     { c_red "ERROR: $*" >&2; exit 1; }

detect_distro() {
    if   [ -f /etc/os-release ]; then . /etc/os-release; echo "${ID:-unknown}"
    elif [ -f /etc/arch-release ]; then echo "arch"
    else echo "unknown"
    fi
}

detect_pkgmgr() {
    for m in apt-get dnf pacman zypper apk; do
        command -v "$m" >/dev/null 2>&1 && { echo "$m"; return; }
    done
    echo "unknown"
}

install_deps() {
    local mgr="$1"
    c_blue "Installing build dependencies via $mgr..."
    case "$mgr" in
        apt-get) sudo apt-get update && sudo apt-get install -y \
                     build-essential libasound2-dev libx11-dev libxext-dev ;;
        dnf)     sudo dnf install -y gcc make alsa-lib-devel libX11-devel libXext-devel ;;
        pacman)  sudo pacman -S --needed --noconfirm base-devel alsa-lib libx11 libxext ;;
        zypper)  sudo zypper install -y gcc make alsa-devel libX11-devel libXext-devel ;;
        apk)     sudo apk add build-base alsa-lib-dev libx11-dev libxext-dev ;;
        *)       c_red "Unknown package manager; install deps manually."; return 1 ;;
    esac
}

main() {
    local script_dir
    script_dir="$(cd "$(dirname "$0")" && pwd)"
    cd "$script_dir"

    if [ "$UNINSTALL" = "1" ]; then
        c_blue "Uninstalling Nelva from $PREFIX..."
        sudo make uninstall PREFIX="$PREFIX"
        c_green "Nelva uninstalled."
        exit 0
    fi

    c_blue "Nelva $VERSION installer"
    c_blue "Distro: $(detect_distro), package manager: $(detect_pkgmgr)"

    if [ "$NO_DEPS" = "0" ]; then
        install_deps "$(detect_pkgmgr)" || true
    fi

    command -v cc   >/dev/null || die "C compiler (cc) not found."
    command -v make >/dev/null || die "make not found."

    c_blue "Building Nelva (release)..."
    make clean >/dev/null 2>&1 || true
    make release

    c_blue "Installing to $PREFIX..."
    sudo make install PREFIX="$PREFIX"

    c_green "Done. Run 'nelva' or 'nelva --version'."
}

main "$@"