# AI-generated helper (GitHub Copilot, Claude Fable 5.1); no personal authorship claimed.
# License: see LICENSE in the flipchiptester repo root. Created 2026-11-18
"""Run a bash script on the tester Pi (stdin-fed, avoids PowerShell quoting).
Usage: python _pi.py SCRIPT.sh   or   python _pi.py - < script
The script runs inside the venv at ~/retrocmp/dec; CRLF is stripped (the
repo is autocrlf) and the text is piped as bytes — Python's text pipe on
Windows would re-insert \\r and bash would choke on it."""
import subprocess
import sys
from pathlib import Path

HOST = "tester@flipchiptestgen"
src = sys.stdin.read() if sys.argv[1] == "-" else Path(sys.argv[1]).read_bytes().decode()
src = src.replace("\r\n", "\n").replace("\r", "\n")   # repo is autocrlf: bash hates \r
pre = "cd ~/retrocmp/dec && source ~/venv-fct/bin/activate && "
r = subprocess.run(["ssh", "-o", "BatchMode=yes", HOST, "bash", "-s"],
                   input=(pre + src).encode(), capture_output=True)
sys.stdout.write(r.stdout.decode(errors="replace"))
sys.stderr.write(r.stderr.decode(errors="replace"))
sys.exit(r.returncode)
