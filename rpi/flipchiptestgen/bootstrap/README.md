<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-06; change history: git. -->

# bootstrap/ — per-OS toolchain setup (PC + `flipchiptestgen`)

Moved 2026-11-13 from the repo root `bootstrap/` to the machine it serves.

One-time setup per machine; the retrocmp tree itself carries no binaries
(decided 2026-11-04, [decision 003](../../../../organization/decisions/003-os-agnostic-toolchain.md)).
Covers the PC and the **development** RPi 4 `flipchiptestgen` only; the
production Zero-W unit `flipchiptester` needs none of this — machine-level
docs (BOM, case, roles) in [../doc.md](../doc.md) and [tester-hw/rpi/](../../README.md).

| File | OS | What |
|---|---|---|
| `bootstrap-win.ps1` | Windows 11 | python.org Python 3.13 via winget (MS Store build is unusable — see [cocotb-install-notes.md](../../../../module_tests/research/tools/cocotb-install-notes.md)), pip packages, Icarus via winget to `C:\iverilog` ([install notes](../../../../module_tests/research/tools/icarus-verilog.md)) |
| `bootstrap-debian.sh` | Debian / RPi 3/4 | `apt install iverilog python3-venv`, venv at `$HOME/venv-fct` (outside the synced tree; override: `FCT_VENV`), pip packages; since 2026-11-10 also a **sudo NOPASSWD** drop-in `/etc/sudoers.d/020_<user>-nopasswd` for the invoking user (validated with `visudo -c`; opt out: `FCT_NO_NOPASSWD=1`), so remote `sudo` never blocks afterwards. First run 2026-11-09 on the RPi 3B `flipchiptester2`, 2026-11-10 on the RPi 4 `flipchiptestgen` (tester controller since then) — [protocol](../../../../module_tests/research/tools/cocotb-install-notes.md); run the **first** time in an interactive `ssh -t` session (sudo asks for the password once); note: cocotb has no aarch64 wheel, pip builds it from source (≈ 10 min on a Pi 3, ≈ 3 min on a Pi 4) |
| `fct_sync.py` | run on Windows (or any PC host) | **the one PC ↔ tester-RPi sync** (decision [006](../../../../organization/decisions/006-pc-pi-sync-fct-sync.md)): pulls Pi results, pushes the managed source/DB subsets as a tar-over-ssh mirror to `~/retrocmp`, deletes managed-but-vanished remote files; `--build [target]` then makes firmware-jh on the Pi, `--build fctrun[:target]` the end-user runner as the DEV build (`make DEV=1 check`; also what `fctcmd sync` calls). `--install-key` (first contact with a fresh Pi: appends `~/.ssh/id_*.pub` to the Pi's `authorized_keys`, the one password prompt — all other runs use `BatchMode=yes` and never ask). `--dry-run`, `--host`, env `FCT_PI_HOST` (default `tester@flipchiptestgen` = the RPi 4 since 2026-11-10; before: `tester@flipchiptester2`, the RPi 3B). Since 2026-11-18 (decision 017 § 4, I17) the DB subset also carries `kicad/*.kicad_sch` and `*.coverage.txt` |
| `_pi.py` | Windows PC | `python _pi.py SCRIPT.sh` (or `-` for stdin): runs a bash script on the Pi inside the venv (`cd ~/retrocmp/dec && source ~/venv-fct/bin/activate`), CRLF stripped and sent as bytes — the reliable way to drive remote runs from PowerShell, whose quoting (and Python's universal newlines) mangles ssh one-liners. Added 2026-11-18 with the I17 session |
| `requirements.txt` | both | pinned Python packages (cocotb, PyYAML, pytest, yowasp-yosys + python-sat — Yosys and the SAT solver for the I6 tools `netlist.py`/`stuckat.py` since 2026-11-16, decision [015](../../../../organization/decisions/015-i6-architecture-role-split.md); a native `yosys` on PATH wins, `fct_paths.yosys_cmd`; jsonschema since 2026-11-18 for the format-3 schema check in `test_fctest_replay.py`) |

Tools discover roots and executables OS-agnostically via
[organization/tools/fct_paths.py](../../../../organization/tools/fct_paths.py)
(moved from `module_models/tools/` 2026-12-01, organization.md Q11).
