# (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5).
# License: see LICENSE in the flipchiptester repo root. Created 2026-10-24; change history: git.
"""Dump, for every pad of PC1, the net and all other pads on that net (from Stearns.kicad_pcb)."""
import re
import sys
from collections import defaultdict
from pathlib import Path

pcb = Path(__file__).with_name("Stearns.kicad_pcb").read_text(encoding="utf-8")

# Tokenize into an s-expression tree (minimal parser).
tok = re.compile(r'"(?:[^"\\]|\\.)*"|\(|\)|[^\s()"]+')


def parse(text: str):
    stack = [[]]
    for m in tok.finditer(text):
        t = m.group(0)
        if t == "(":
            stack.append([])
        elif t == ")":
            node = stack.pop()
            stack[-1].append(node)
        else:
            stack[-1].append(t.strip('"') if t.startswith('"') else t)
    return stack[0]


tree = parse(pcb)
root = tree[0]

nets: dict[str, list[tuple[str, str, str]]] = defaultdict(list)  # net -> [(ref, pad, value)]

for node in root:
    if not (isinstance(node, list) and node and node[0] == "footprint"):
        continue
    ref = value = "?"
    for sub in node:
        if isinstance(sub, list) and sub and sub[0] == "property" and len(sub) > 2:
            if sub[1] == "Reference":
                ref = sub[2]
            elif sub[1] == "Value":
                value = sub[2]
    for sub in node:
        if isinstance(sub, list) and sub and sub[0] == "pad":
            padname = sub[1]
            net = None
            for s in sub:
                if isinstance(s, list) and s and s[0] == "net":
                    net = s[2] if len(s) > 2 else s[1]
            if net:
                nets[net].append((ref, padname, value))

target = sys.argv[1] if len(sys.argv) > 1 else "PC1"
pc1 = {pad: net for net, pads in nets.items() for r, pad, _ in pads if r == target}

for pad in sorted(pc1, key=int):
    net = pc1[pad]
    others = [(r, p, v) for r, p, v in nets[net] if r != target]
    others.sort()
    print(f"{target} pin {pad:>2}  net {net:<10} -> " + ", ".join(f"{r}.{p}({v})" for r, p, v in others))
