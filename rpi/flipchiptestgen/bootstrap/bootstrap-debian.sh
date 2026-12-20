#!/usr/bin/env bash
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-04; change history: git.
# Bootstrap the flipchiptester toolchain on Debian (RPi 4 and other hosts).
# Decided 2026-11-04: venv lives OUTSIDE the synced retrocmp tree so it never
# syncs back to other machines; override location with FCT_VENV.
# 2026-11-10: also grants the invoking user passwordless sudo (drop-in in
# /etc/sudoers.d) so fct_sync.py and remote apt/test_bcm2835 runs never block
# on a prompt; the first run still asks for the password once.  Opt out with
# FCT_NO_NOPASSWD=1.
set -euo pipefail

VENV="${FCT_VENV:-$HOME/venv-fct}"
HERE="$(cd "$(dirname "$0")" && pwd)"

if [ -z "${FCT_NO_NOPASSWD:-}" ]; then
    ME="$(id -un)"
    SUDOERS="/etc/sudoers.d/020_${ME}-nopasswd"
    if ! sudo -n true 2>/dev/null; then
        echo "granting $ME passwordless sudo ($SUDOERS) ..."
        # visudo -c validates the fragment before it can lock sudo up
        printf '%s ALL=(ALL) NOPASSWD: ALL\n' "$ME" | sudo tee "$SUDOERS" >/dev/null
        sudo chmod 440 "$SUDOERS"
        sudo visudo -cf "$SUDOERS" || { sudo rm -f "$SUDOERS"; exit 1; }
    fi
fi

sudo apt-get update
sudo apt-get install -y iverilog python3-venv

if [ ! -x "$VENV/bin/python" ]; then
    python3 -m venv "$VENV"
fi
"$VENV/bin/pip" install --upgrade pip
"$VENV/bin/pip" install -r "$HERE/requirements.txt"

echo "Done. Run tools with: $VENV/bin/python  (e.g. cd module_tests/generated/M113/cocotb_tst && $VENV/bin/python run.py)"
