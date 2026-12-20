@echo off
rem (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
rem License: see LICENSE in the flipchiptester repo root. Created 2026-11-07; change history: git.
rem ---------------------------------------------------------------------------
rem sync-and-build.cmd - thin wrapper kept for muscle memory.
rem Since 2026-11-09 (decision 006) the one PC<->Pi sync mechanism is
rem rpi/flipchiptestgen/bootstrap/fct_sync.py (moved 2026-11-13 from
rem bootstrap/): full-tree sync (toolchain + DB subsets + this
rem firmware), then "make" in firmware-jh on the Pi.
rem
rem Usage:
rem   sync-and-build.cmd [make-target]     (host: set FCT_PI_HOST, default
rem                                         tester@flipchiptestgen)
rem ---------------------------------------------------------------------------
python "%~dp0..\..\rpi\flipchiptestgen\bootstrap\fct_sync.py" --build %*
