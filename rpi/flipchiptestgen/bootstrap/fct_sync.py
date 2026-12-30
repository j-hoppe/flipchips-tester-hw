#!/usr/bin/env python3
# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-09; change history: git.
"""fct_sync — deterministic PC -> RPi sync for the flipchiptester toolchain.

The ONE sync mechanism between the PC working copy and the tester RPi
(decision 006).  Replaces both the NAS hop (Synology Drive stays PC<->NAS
only, for backup) and the old firmware-only sync-and-build.cmd (now a thin
wrapper around this script).

Design (deliberately *not* intelligent — see decision 006):
  1. PULL results Pi -> PC first (DB-leaf ``*.fctest``, ``generated/*/results/``,
     ``fielduse/fctrun/**/results/``, ``fielduse/sigrok/results/``)
     so nothing Pi-generated can be lost by the mirror step — only files the
     Pi has newer than the PC (since 2026-12-15; PC-newer files are listed
     and kept, see ``pull()``);
  2. PUSH the managed subsets PC -> Pi as a tar-over-ssh stream (full copy
     every run: ~8 MB of text, seconds on the LAN; tar preserves mtimes so
     ``make`` rebuilds only what really changed);
  3. DELETE remote files that the push *would have* managed but that no
     longer exist on the PC (build products, logs, results are preserved) —
     executed by a helper shipped inside the tar itself;
  4. optional ``--build [target]``: run ``make`` in firmware-jh on the Pi
     (creates the TESTS symlink first) — the sync-and-build absorption.

First contact with a fresh Pi: ``--install-key`` appends the PC's ssh public
key to the Pi's ``~/.ssh/authorized_keys`` (the one password prompt; after
that every ssh here runs with ``BatchMode=yes`` and never asks).  Then
sync and run ``tester-hw/rpi/flipchiptestgen/bootstrap/bootstrap-debian.sh`` on the Pi (it also drops a
sudoers NOPASSWD rule, so later remote ``sudo`` is non-interactive).

Remote layout: ``~/retrocmp/dec/{flipchips,flipchiptester}`` + ``~/retrocmp/componentlib``
(text parts only, since decision 026 2026-12-12) — the decision
003 mirror layout, so ``fct_paths.py`` discovery works unchanged on the Pi.

Usage:
  python fct_sync.py --install-key    once per PC/Pi pair: key login setup
  python fct_sync.py                  sync (pull + push + delete)
  python fct_sync.py --build [tgt]    sync, then make firmware on the Pi
  python fct_sync.py --dry-run        show what would be pushed/deleted
  python fct_sync.py --host user@h    override tester@flipchiptestgen
                                      (or set env FCT_PI_HOST)
"""
from __future__ import annotations

import argparse
import fnmatch
import io
import json
import os
import subprocess
import sys
import tarfile
import time
from dataclasses import dataclass, field
from pathlib import Path, PurePosixPath

# --- what is synced -----------------------------------------------------

# <root> = the retrocmp root (parent of dec/), discovered from this file.
# bootstrap -> flipchiptestgen -> rpi -> tester -> flipchiptester -> dec -> retrocmp
# (moved 2026-11-13 from flipchiptester/bootstrap/; rpi/ under tester-hw/ since
# the WBS layout 2026-11-26, organization.md § 8.1)
ROOT = Path(__file__).resolve().parents[6]
assert (ROOT / "dec" / "flipchips" / "database").is_dir(), \
    f"retrocmp layout not found above {__file__}"

REMOTE_ROOT = "retrocmp"                    # relative to the Pi user's $HOME
# RPi 4 `flipchiptestgen` since 2026-11-10 (the RPi 3B `flipchiptester2` is retired as controller)
DEFAULT_HOST = os.environ.get("FCT_PI_HOST", "tester@flipchiptestgen")

# Directory names pruned everywhere, on push and on remote delete
# (generated / local-only material that must never travel or be deleted).
PRUNE_DIRS = {"__pycache__", "sim_build", ".pytest_cache", "results",
              "flipchiptester-firmware.si4project", ".git"}

# Remote files never deleted by the mirror step even when unmanaged
# (Pi-side build products, evidence, results not yet pulled).  "fctrun" is
# the Pi-built runner binary (fielduse/fctrun/fctrun; added 2026-12-01 after a
# sync deleted it - every sync forced ``--build fctrun`` before).
PRESERVE_PATTERNS = ["*.o", "*.d", "*.so", "*.log", "*.fctest", "*.xml",
                     "tester", "test_bcm2835", "fctpin_test_*", "TESTS", "fctrun"]


@dataclass
class Subset:
    """One managed path below <root>; include=None means 'every file'."""
    rel: str                                   # posix path below <root>
    include: tuple[str, ...] | None = None     # fnmatch globs on file names
    prune: set[str] = field(default_factory=set)  # extra pruned dir names


SUBSETS = [
    Subset("dec/flipchiptester/LICENSE"),
    Subset("dec/flipchiptester/tester-hw/rpi/flipchiptestgen/bootstrap"),
    # fct_paths.py lives in organization/tools since 2026-12-01 (Q11, decision 024)
    Subset("dec/flipchiptester/organization/tools"),
    Subset("dec/flipchiptester/module_models"),
    # KiCad -> Verilog operator (decision 024): tools only, never its data/ workdirs
    Subset("dec/flipchiptester/kicad2verilog", prune={"data"}),
    Subset("dec/flipchiptester/module_tests"),
    Subset("dec/flipchiptester/tester-hw/stearns/firmware-jh"),
    # the end-user runner (fielduse/fctrun/doc.md): sources, selftest corpus, packer
    # build/ = the Pi-side make products (objects, variant stamp) - never
    # on the PC, so the mirror step must not delete them (2026-12-12)
    Subset("dec/flipchiptester/fielduse/fctrun", prune={"results", "build"}),
    # sigrok / Intronix LA1034 trial (fielduse/sigrok/doc.md, decision 030):
    # sources, tools and the pinned mirror tarballs travel (the Pi builds
    # libsigrok from them, no GitHub needed); the proprietary vendor files
    # (intronix/) never travel, build/ is the Pi-side libsigrok build +
    # private install prefix + sigroktest binary (2026-12-25)
    Subset("dec/flipchiptester/fielduse/sigrok", prune={"build", "intronix"}),
    # Vince's test set: target of the firmware TESTS symlink
    Subset("dec/flipchiptester/data/mirrors/so-much-stuff-tester/RasPi/TESTS"),
    Subset("dec/flipchips/tools"),
    # componentlib (decision 024): the filed models carry their component
    # models baked in and the provers run on the PC - but since decision
    # 026 (2026-12-12) the ATE-discipline gate runs on the Pi too
    # (trace2fctest withholds `validated`, through ate_discipline ->
    # stuckat -> ttl_models -> libtools.models()), and it needs the
    # per-device metadata (`trigger`): the text parts of the library
    # travel, never the PDFs/books/mirrors
    Subset("componentlib/LICENSE"),
    Subset("componentlib/parts.csv"),
    Subset("componentlib/tools", include=("*.py",)),
    Subset("componentlib/parts", include=("*.pins.yaml", "*.v", "*.yaml", "*.md")),
    # DB: text artifacts only — no eagle/ CAD, photos, prints; of kicad/
    # only the schematic itself (decision 017 § 4: the Pi checks a
    # .fctest's schematic hash against the filed .kicad_sch directly),
    # not the project/pcb/symbol-library files beside it
    Subset("dec/flipchips/database",
           include=("*.v", "*.yaml", "*.tst", "*.fctest", "*.md", "*.csv",
                    "*.kicad_sch", "*.coverage.txt"),
           prune={"eagle", "_eaglefix_backup", "docs", "eagle_source"}),
]

# Pi -> PC backflow: Pi-generated results, mirrored onto the PC tree.
PULL_FIND = (
    "find dec/flipchips/database -name '*.fctest' -type f ; "
    "find dec/flipchiptester/module_tests -type d -name results "
    "-exec find {} -type f \\; ; "
    "find dec/flipchiptester/fielduse/fctrun -type d -name results "
    "-exec find {} -type f \\; 2>/dev/null ; "
    # sigroktest captures (VCDs, CSVs, tester log): one fixed folder, so the
    # libsigrok build tree under sigrok/build is never searched
    "find dec/flipchiptester/fielduse/sigrok/results -type f 2>/dev/null"
)

FIRMWARE_REL = "dec/flipchiptester/tester-hw/stearns/firmware-jh"
FCTRUN_REL = "dec/flipchiptester/fielduse/fctrun"
TESTS_LINK_TARGET = "../../../data/mirrors/so-much-stuff-tester/RasPi/TESTS"

# Remote helper, shipped inside the tar as .fct-sync/clean.py and executed
# after extraction.  Deletes managed-but-vanished files (step 3 above).
CLEAN_PY = r'''
import fnmatch, json, os, sys
from pathlib import Path, PurePosixPath
base = Path.home() / "retrocmp"
cfg = json.loads((base / ".fct-sync" / "config.json").read_text())
manifest = set((base / ".fct-sync" / "manifest.txt").read_text().splitlines())
deleted = 0
for sub in cfg["subsets"]:
    root = base / sub["rel"]
    if not root.is_dir():
        continue
    prune = set(cfg["prune_dirs"]) | set(sub.get("prune", []))
    for dirpath, dirnames, filenames in os.walk(root):
        dirnames[:] = [d for d in dirnames if d not in prune]
        for name in filenames:
            p = Path(dirpath) / name
            if p.is_symlink():
                continue
            rel = p.relative_to(base).as_posix()
            if rel in manifest:
                continue
            inc = sub.get("include")
            if inc and not any(fnmatch.fnmatch(name, g) for g in inc):
                continue            # unmanaged file type: leave alone
            if any(fnmatch.fnmatch(name, g) for g in cfg["preserve"]):
                continue            # build product / result: leave alone
            p.unlink()
            deleted += 1
            print("deleted:", rel)
    # drop now-empty directories (bottom-up)
    for dirpath, dirnames, filenames in os.walk(root, topdown=False):
        if not os.listdir(dirpath) and Path(dirpath) != root:
            os.rmdir(dirpath)
print(f"clean: {deleted} file(s) deleted")
'''


# --- helpers ------------------------------------------------------------

def collect_files() -> list[Path]:
    """All files the push manages, honoring per-subset include/prune."""
    out: list[Path] = []
    for sub in SUBSETS:
        top = ROOT / sub.rel
        if top.is_file():
            out.append(top)
            continue
        prune = PRUNE_DIRS | sub.prune
        for dirpath, dirnames, filenames in os.walk(top):
            dirnames[:] = [d for d in dirnames if d not in prune]
            for name in filenames:
                if sub.include and not any(
                        fnmatch.fnmatch(name, g) for g in sub.include):
                    continue
                out.append(Path(dirpath) / name)
    return out


def ssh(host: str, command: str, **kw) -> subprocess.Popen:
    return subprocess.Popen(
        ["ssh", "-o", "BatchMode=yes", host, command], **kw)


def run_ssh(host: str, command: str) -> int:
    """ssh with live output, return exit code."""
    return subprocess.call(["ssh", "-o", "BatchMode=yes", host, command])


def pull(host: str) -> None:
    """Mirror Pi-generated results onto the PC tree (never deletes on PC).

    A file is pulled only when the PC has no copy or the Pi's copy is
    newer (tar carries the Pi mtimes, second resolution).  Until
    2026-12-15 the pull was unconditional, and a `.fctest` filed on the
    PC side or a model run made on the PC was silently replaced by the
    Pi's older copy on the next sync — then pushed back, so the work
    vanished on both sides.  PC files that are newer are listed, so the
    operator knows what has to be produced or placed on the Pi first
    (decision 006: Pi-born artifacts have their source on the Pi)."""
    cmd = (f"cd {REMOTE_ROOT} 2>/dev/null || exit 0; "
           f"F=$({PULL_FIND} 2>/dev/null); "
           f"[ -n \"$F\" ] && echo \"$F\" | tar -cf - -T - || true")
    proc = ssh(host, cmd, stdout=subprocess.PIPE)
    data = proc.stdout.read()
    proc.wait()
    if not data:
        print("pull: no results on the Pi")
        return
    take, newer_on_pc, same = [], [], 0
    with tarfile.open(fileobj=io.BytesIO(data)) as tf:
        for m in tf.getmembers():
            if not m.isfile():
                continue
            local = ROOT / m.name
            if not local.is_file():
                take.append(m)
                continue
            pc_mtime = int(local.stat().st_mtime)
            if m.mtime > pc_mtime:
                take.append(m)
            elif m.mtime < pc_mtime:
                newer_on_pc.append(m.name)
            else:
                same += 1
        if take:
            tf.extractall(ROOT, members=take, filter="data")
    print(f"pull: {len(take)} result file(s) <- Pi, {same} unchanged, "
          f"{len(newer_on_pc)} newer on the PC (kept)")
    if newer_on_pc:
        print("pull: NOT pulled - the PC copy is newer than the Pi's; a Pi-born "
              "artifact (filed .fctest, run results) belongs on the Pi first, "
              "otherwise this is a PC-side change the push will carry over:")
        for name in sorted(newer_on_pc):
            print(f"  {name}")


def push(host: str, files: list[Path], dry: bool) -> None:
    rels = [p.relative_to(ROOT).as_posix() for p in files]
    total = sum(p.stat().st_size for p in files)
    if dry:
        for r in rels:
            print("would push:", r)
        print(f"dry-run: {len(files)} file(s), {total / 1024:.0f} KB")
        return
    config = {
        "prune_dirs": sorted(PRUNE_DIRS),
        "preserve": PRESERVE_PATTERNS,
        "subsets": [{"rel": s.rel, "include": s.include,
                     "prune": sorted(s.prune)} for s in SUBSETS],
    }
    proc = ssh(host,
               f"mkdir -p {REMOTE_ROOT} && "
               f"tar -xf - --warning=no-timestamp -C {REMOTE_ROOT} "
               f"&& python3 {REMOTE_ROOT}/.fct-sync/clean.py",
               stdin=subprocess.PIPE)
    with tarfile.open(fileobj=proc.stdin, mode="w|") as tf:
        for p, rel in zip(files, rels):
            tf.add(p, arcname=rel, recursive=False)
        for name, text in (("manifest.txt", "\n".join(rels) + "\n"),
                           ("config.json", json.dumps(config)),
                           ("clean.py", CLEAN_PY)):
            data = text.encode()
            info = tarfile.TarInfo(f".fct-sync/{name}")
            info.size = len(data)
            info.mtime = int(time.time())
            tf.addfile(info, io.BytesIO(data))
    proc.stdin.close()
    if proc.wait() != 0:
        sys.exit("push FAILED (ssh/tar/clean) — see messages above")
    print(f"push: {len(files)} file(s), {total / 1024:.0f} KB -> "
          f"{host}:{REMOTE_ROOT}")


def build(host: str, target: str) -> int:
    """``--build [TARGET]``: make in firmware-jh; ``--build fctrun[:TARGET]``
    makes in fielduse/fctrun/ instead (default target ``check`` = build + selftest),
    always as the **DEV build** (``DEV=1``: provenance checks + ``--dev``,
    fielduse/fctrun/doc.md § 9) — the developer tree never wants the consumer
    binary; that one comes out of ``fctpack``."""
    if target == "fctrun" or target.startswith("fctrun:"):
        tgt = target.partition(":")[2] or "check"
        return run_ssh(host, f"make -C {REMOTE_ROOT}/{FCTRUN_REL} DEV=1 {tgt}")
    fw = f"{REMOTE_ROOT}/{FIRMWARE_REL}"
    return run_ssh(host,
                   f"ln -sfn {TESTS_LINK_TARGET} {fw}/TESTS && "
                   f"make -C {fw} {target}")


def install_key(host: str) -> int:
    """Append the PC's public key to the Pi's authorized_keys (interactive
    ssh: the Pi asks for the password once).  Idempotent."""
    pubs = sorted((Path.home() / ".ssh").glob("id_*.pub"))
    if not pubs:
        sys.exit("no ~/.ssh/id_*.pub found — run ssh-keygen -t ed25519 first")
    pub = pubs[0].read_text().strip()
    print(f"installing {pubs[0].name} on {host} (password prompt follows)")
    # accept-new: a fresh Pi has an unknown host key, which would otherwise
    # abort before the password prompt
    cmd = ("mkdir -p ~/.ssh && chmod 700 ~/.ssh && touch ~/.ssh/authorized_keys "
           "&& chmod 600 ~/.ssh/authorized_keys && read K "
           "&& (grep -qxF \"$K\" ~/.ssh/authorized_keys "
           "&& echo 'key already installed' "
           "|| { echo \"$K\" >> ~/.ssh/authorized_keys; echo 'key installed'; })")
    rc = subprocess.run(["ssh", "-o", "StrictHostKeyChecking=accept-new",
                         host, cmd], input=pub + "\n", text=True).returncode
    if rc == 0:
        rc = run_ssh(host, "echo key login OK on $(hostname)")
    return rc


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    ap.add_argument("--host", default=DEFAULT_HOST)
    ap.add_argument("--build", nargs="?", const="", default=None,
                    metavar="TARGET", help="after sync: make firmware-jh; "
                    "'fctrun' or 'fctrun:TARGET' makes the end-user runner")
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--no-pull", action="store_true")
    ap.add_argument("--install-key", action="store_true",
                    help="first contact: install the PC's ssh key on the Pi, "
                         "then exit")
    args = ap.parse_args()

    if args.install_key:
        return install_key(args.host)

    t0 = time.monotonic()
    if not args.no_pull and not args.dry_run:
        pull(args.host)
    files = collect_files()
    push(args.host, files, args.dry_run)
    rc = 0
    if args.build is not None and not args.dry_run:
        rc = build(args.host, args.build)
    print(f"fct_sync: done in {time.monotonic() - t0:.1f} s")
    return rc


if __name__ == "__main__":
    sys.exit(main())
