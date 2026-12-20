<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-26; change history: git. -->

# DIL-16 Fault-Interposer

Fault-injection interposer between an IC and a DIL socket: each IC pin can
be switched individually. It can also be used independently of the
FlipChipTester as a general breakout box for ICs in DIL packages.

![Application: fault interposer with an SN7453N plugged into the DIL socket of a FlipChip module. Pin 8 is isolated from the PCB.](20261126_203326.jpg)

*Application: the interposer is plugged into the retrofit DIL socket of a
FlipChip module. The device under test (SN7453N) is on top, with the two
switch banks in the middle. Only pin 8 is isolated from the PCB (switch
down).*

## 1. Function

The interposer plugs between a 14-/16-pin IC and its socket on the module
board. Two 8-position switch banks are in series with the IC pins, so that
**each pin can be disconnected from the board individually**.

The 16-pin unit also fits a **14-pin socket** (very common on FlipChip
modules): align it by the notch; the two pins at the end farthest from the
notch remain unused.

**Orientation:** there are no pin numbers (1…16), only the notch on the
upper GS 16P DIL socket. Each switch is directly below "its" IC pin; the
positions show the mapping.

Purpose: **inject targeted faults** for the FlipChipTester:

| Switch position | Effect |
|---|---|
| Switch **open** | IC pin disconnected from the net → simulates a failed input/output gate (pin with no connection) |
| Switch **closed**, pin header connected to GND/VCC | forces a permanent L/H on this pin's net (stuck-at). Output pins are shorted in this configuration; damage under continuous load is possible. |

## 2. Bill of materials

![Interposer components, left = top of the stack (§ 3)](20261126_201854.jpg)

*Parts photo, left = top of the stack (§ 3).*

| Pos. | Component | Type / order no. (Reichelt) | Qty. |
|---|---|---|---|
| 1 | DIL-16 IC socket, turned contacts | GS 16P | 1 (+1 as an alignment aid, see § 3.4) |
| 2 | 1×8 pin header, 2.54 mm pitch | Standard, bronze-plated | 2 (left in the photo) |
| 3 | upper carrier board (**UCB**) | Stripboard, 8 × 6-hole area, single- or double-sided | 1 |
| 4 | 8-position DIP switch, SMD, vertical | NT 08-SMD | 2 |
| 5 | lower carrier board (**LCB**) | Must have plated-through holes on both sides. RE 200LFDS double-sided lab board, 2.54 mm pitch, 8 × 4-hole area | 1 |
| 6 | 2×8 DIL-format socket strips (turned) — plug into the socket on the module | **Preferred:** ready-made 2×8 DIL block, type/source TBD (see § 4 and [dip-dil-16-header.md](dip-dil-16-header.md)); **temporary solution:** 2 × 1×8 precision pin headers, cut from an AW 122/20 or BKL 10120540 (1×40) strip | 1 or 2 |

Tool: sturdy helping-hand tool or small vise — **essential**, as assembly is
fiddly.

## 3. Assembly

Stack from top to bottom (left in the photo = top):

```text
  GS 16P  (IC socket, holds the device under test)
  1×8 pin headers  ─┐
  UCB 8×6           ─┘ Tracks connect each pin-header pin to one socket position
  2 × NT 08-SMD  (vertical, one switch in series with each pin)
  LCB 8×4
  2×8 DIL pin header (16-pin block, or 2 × 1×8 precision pin headers)  →  plugs into the DIL socket on the FlipChip module
```

Preparation of the FlipChip module: desolder the IC to be tested and replace
it with a 14-/16-pin DIL socket.

### 3.1 Upper carrier board (UCB)

1. Apply flux to the UCB if needed.
2. Insert the two 1×8 pin headers and the GS 16P socket into the 8×6 stripboard area; each pin-header pin must share a track with exactly one
   socket position.
3. **Solder only the pin headers; leave the socket solder pads free.** The socket is soldered together with the switches (§ 3.2).

### 3.2 Switches
Tricky — follow the procedure exactly!

1. Insert *both* NT 08-SMD switches **from below** into the unsoldered holes where the socket pins are already inserted from above.
2. Orientation: **"ON" should face the DIL socket.** On one switch, numbers 1..8 correspond to the DIL socket pin numbers; it is best to black out the numbers on the other switch with a marker.
3. From below, solder one switch at two outer **pins, together with the socket pins and the UCB copper tracks**.
   This secures the socket, which tilts if only one switch is inserted.
4. Pull the other switch back out. Solder the remaining pins of the fixed switch.
5. Reinsert the second switch from below.
   First solder the outer pins again, then align the switches so their free ends fit into the LCB
   (§ 3.3).
6. Solder the remaining pins. The soldering iron should fit between the vertically mounted switch banks.
7. Remove the switch film, set all switches to ON, and check continuity and shorts with a continuity tester.

### 3.3 Lower carrier board (LCB)

1. Cut an area of **8 × 4 elements** from FR4 perfboard (2.54 mm pitch).
2. **Trim the outer row of holes** so the pins of the pin headers inserted later are visible (and solderable) from the side.

### 3.4 Pin headers

Preferably use a ready-made 2×8 DIL block (step 3 is then unnecessary);
the following instructions apply to the temporary solution using two
individual strips.

1. Insert the two 1×8 precision pin headers (BKL 10120540) into the LCB from below.
2. Slide the lower switch pins over them — they should engage in the partially
   cut-away holes in the LCB.
3. To align the pin headers (7.62 mm spacing), fit **another
   GS 16P** socket as a jig.
4. Solder.

