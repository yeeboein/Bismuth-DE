#!/bin/bash
# SPDX-License-Identifier: GPL-3.0-or-later
# Removes what install.sh put in place. Your settings in ~/.config/bismuth stay.
set -euo pipefail
command -v bismuth-ctl >/dev/null && bismuth-ctl restore-kde || true
if command -v pacman >/dev/null && pacman -Q bismuth-de-git &>/dev/null; then
    exec sudo pacman -R bismuth-de-git
fi
list=/usr/share/bismuth/installed-files
[[ -f $list ]] || { echo "Bismuth wasn't installed by install.sh."; exit 1; }
while IFS= read -r f || [[ -n $f ]]; do
    [[ $f == /usr/* && $f != *..* ]] && sudo rm -f -- "$f"
done < <(cat "$list")
sudo rm -f -- "$list"
echo "Removed. If you had chosen Bismuth's login or boot theme, choose another one before restarting."
