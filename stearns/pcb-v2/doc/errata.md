<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-12-19 (from errata.txt of 2026-12-12); change history: git. -->

# Stearns PCB v2 — errata and to-dos for the next revision

Findings on the fabricated `Stearns-v2` board (rev `v2.0-draft`) that are
**not** fixed on the current layout and are to be worked into the next
board revision. One row per item: who found it and when, when it was
completed (= implemented in the KiCad project, with the revision), empty
while open. The affected features are described in [circuits.md](circuits.md);
revision tracking: [doc.md](doc.md) § 3.

| # | Item | Author, date | Completed |
|---|---|---|---|
| 1 | **Probe pin headers** (E11, `AP1`/`AP2`/`BP1`/`BP2`): move them closer to the flip-chip socket, lamps toward user side, and place them on the 100 mil grid together with the lamp-row headers (E12, `AL1`/`AL2`/`BL1`/`BL2`) | JH, 2026-12-12 | — |
