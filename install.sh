#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Builds Bismuth and installs it next to Plasma. Your Plasma session stays as it is.
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"
[[ $EUID -ne 0 ]] || { echo "Run this as yourself; it asks for your password when it needs it."; exit 1; }
if command -v pacman >/dev/null; then
    cd packaging/arch
    exec makepkg -si
fi
echo "Not Arch: you need KDE Plasma 6.4 or newer and its development packages (docs/BUILDING.md)."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX=/usr
cmake --build build -j"$(nproc)"
ctest --test-dir build --output-on-failure
sudo cmake --install build
sudo install -m 644 build/install_manifest.txt /usr/share/bismuth/installed-files
echo "Done. Log out and choose Bismuth on the login screen."
