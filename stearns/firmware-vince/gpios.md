?<!-- (C) 2026 Joerg Hoppe, written with AI assistance (GitHub Copilot, Claude Fable 5.1).
     License: see LICENSE in the flipchiptester repo root. Created 2026-11-25; change history: git. -->

# MCP23S17 pin usage as seen by Vince's firmware

What each pin of the five MCP23S17 port expanders does, extracted from the
original sources in this directory: [tester.c](tester.c)
(`$Id: tester.c 5169 2021-12-17`), [dos.c](dos.c) and Vince's [README](README).
No other project document was used as input. Line numbers refer to the files
as of this writing.

Two kinds of external input are used and marked as such:

- the MCP23S17 datasheet ([../datasheets/MCP23S17.pdf](../datasheets/MCP23S17.pdf))
  for the package pin numbers and names — the chips are in the **28-pin DIL
  (PDIP) case** (JH, 2026-11-25): `GPB0…GPB7` = pins 1–8, `GPA0…GPA7` = pins
  21–28;
- a handful of **PCB facts supplied by JH on 2026-11-25** (board inventory,
  `IC1…IC5` anchor nets, probe pull-ups, VPP fingers), used only in § 1a,
  § 4 (F1, F8) and § 5. Everything else is firmware-derived.

## 1. How the firmware addresses the chips (derivation rules)

| fact | code | comment | source |
|---|---|---|---|
| 5 chips, **one SPI bus with 5 parallel data lines** — the chips share CS, SCK and RESET; each chip has its own MOSI (`SO_x`) and MISO (`SI_x`) line to the host | `spi_txrx()` shifts `out_ptr[0..4]` onto `SO_A…SO_E` and samples `SI_A…SI_E` into `in_ptr[0..4]` in the same clock | — | tester.c:257–284 |
| array index 0…4 = chip **A…E** | `out_ptr[0]`→`SO_A` … `out_ptr[4]`→`SO_E`; diag "print chip A…E" indexes `reg_in[key - 'A']` | menu text `A print chip A in binary` … `E print chip E in binary` | tester.c:266–270, 278–282, 1138–1142, 1167 |
| `mapping[].offset` = chip index | `data_out[mapping[pin].offset]` is the word sent on `SO_<offset>` | `/* 80 pin drivers */` | tester.c:429–432, 707–717 |
| 16-bit word: **bits 0–7 = port A, bits 8–15 = port B** | `reg_write()` sends opcode, register, `value` low byte, `value` high byte; with the chip's reset defaults (IOCON never written → BANK=0, SEQOP=0) the low byte lands at `reg` (xxxA) and the high byte at `reg+1` (xxxB). Diag 3 prints `reg+1/reg` followed by `byte1 byte0` — i.e. the author reads the high byte as the odd (B) register | `/* I/O direction (1=in) */` etc.; `print_reg_name()` masks with `0xFE`, treating odd addresses as the B half | tester.c:290–300, 303–319, 366–384, 1158–1176 |
| SPI opcode `0x4E` write / `0x4F` read → device address bits `A2A1A0 = 111`; HAEN is never enabled, so the chips ignore their `A0…A2` pins and all five answer the same opcode | `tx_array[i] = 0x4E` / `0x4F`; `REG_IOCON` only appears in `print_reg_name()` and the read-all diag | `/* b0 = 0 write */`, `/* b0 = 1 read */` | tester.c:353, 374, 295, 311, 2750–2760 |
| finger name of `mapping[]` index *i*: `slot = i/36` (A,B), `side = (i/18)%2` (1,2), `letter = edge_pins[i%18]` | test-file parser computes `uTemp = pin_edge + pin_side*18 + pin_slot*36`; the stats printer prints the three rows from the same formula | `const char edge_pins[19] = "ABCDEFHJKLMNPRSTUV"` | tester.c:425, 1731–1747, 2080–2098 |
| indices 72–79 are not fingers: 4 probes, 4 LEDs | `PIN_PROBE_1…4 = 72…75`, `PIN_LED_GREEN/RED/YELLOW/RED2 = 76…79` | `/* PROBE_1 */` … `/* RED2 LED */` | tester.c:510–517, 544–547, 561–564 |

Result of the row-by-row comparison (§ 3): the `/* XYn */` comment on every
one of the 72 finger rows agrees with the name the code computes for that
index. Discrepancies found elsewhere are listed in § 4.

### 1a. Firmware chip A…E ↔ PCB designator IC1…IC5

The firmware never names a PCB designator; the link is made through one
anchor net per chip, supplied by JH from the PCB (2026-11-25; the trailing
`J` in the net names is taken to be the schematic's net-name suffix). Each
anchor matches exactly one chip in § 3, so the assignment is unambiguous:

| PCB anchor (JH) | firmware row that has this finger on this pin | ⇒ chip |
|---|---|---|
| `IC1` GPB0 = `AJ1J` | chip A, GPB0 (pin 1) = `AJ1` — tester.c:441, index 7 | **IC1 = chip A** (`offset 0`, `SO_A`/`SI_A`) |
| `IC2` GPA0 = `AK2J` | chip B, GPA0 (pin 21) = `AK2` — tester.c:461, index 26 | **IC2 = chip B** (`offset 1`, `SO_B`/`SI_B`) |
| `IC3` GPA0 = `AU2J` | chip C, GPA0 (pin 21) = `AU2` — tester.c:469, index 34 | **IC3 = chip C** (`offset 2`, `SO_C`/`SI_C`) |
| `IC4` GPA0 = `BH2J` | chip D, GPA0 (pin 21) = `BH2` — tester.c:497, index 60 | **IC4 = chip D** (`offset 3`, `SO_D`/`SI_D`) |
| `IC5` GPA0 = `BS2J` | chip E, GPA0 (pin 21) = `BS2` — tester.c:505, index 68 | **IC5 = chip E** (`offset 4`, `SO_E`/`SI_E`) |

So the PCB numbering follows the SPI data-line order: `IC`*n* ↔ `SO_`/`SI_`
letter *n* ↔ LPT data bit D(*n*+2) ↔ BCM GPIO 10+*n* (§ 2).

## 2. Pins common to all five chips (non-GPIO)

| MCP pin | MCP name | usage in firmware | host side: LPT name (tester.c) → RPi BCM GPIO (dos.c) | source |
|---|---|---|---|---|
| 9 | VDD | not visible to firmware | — | — |
| 10 | VSS | not visible to firmware | — | — |
| 11 | CS | **shared** chip select, active low; asserted by `spi_open()`, released by `spi_close()` around every 4-byte transaction | `SPI_CS_N_PIN_3` = LPT pin 3, data bit D1 → BCM 9 | tester.c:181–182, 245–255; dos.c:30–33, 62–74 |
| 12 | SCK | **shared** clock; idle high, data set up while low, chip samples on rising edge | `SPI_CLK_PIN_4` = LPT pin 4, D2 → BCM 10 | tester.c:183–184, 228, 271–275 |
| 13 | SI (MOSI) | **one line per chip**: chip A ← `SO_A`, B ← `SO_B`, C ← `SO_C`, D ← `SO_D`, E ← `SO_E`; MSB first | `SO_A…SO_E` = LPT pins 5–9, D3–D7 → BCM 11–15 | tester.c:185–194, 262–270 |
| 14 | SO (MISO) | **one line per chip**: A → `SI_A`, B → `SI_B`, C → `SI_C`, D → `SI_D`, E → `SI_E`; read inverted (`== 0` sets the bit) because the original tester had an inverter (LS06, `IC6`) in these lines — on the Pi the LS06 is replaced by a jumper block and `dos.c` re-inverts status bits 0–6 in software | `SI_A` = LPT 15 (S3) → BCM 19; `SI_B` = LPT 13 (S4) → BCM 20; `SI_C` = LPT 12 (S5) → BCM 21; `SI_D` = LPT 10 (S6) → BCM 22; `SI_E` = LPT 11 (S7, Busy, hardware-inverted) → BCM 23 | tester.c:195–201, 278–282; dos.c:34–37, 42–56; README lines 16–19 |
| 15–17 | A0, A1, A2 | ignored by the chips: HAEN never set (see § 1) | — | tester.c:295, 353, 374 |
| 18 | RESET | **shared**, active low; `reg_init()` holds it low for `RESET_LOOPS` iterations, then high; `reg_init_and_verify()` then expects IODIR = `0xFFFF`, OLAT = `0x0000` on all chips | `SPI_RESET_N_PIN_2` = LPT pin 2, D0 → BCM 8 | tester.c:179–180, 323–341, 389–404 |
| 19, 20 | INTB, INTA | unused: `REG_GPINTEN`/`DEFVAL`/`INTCON`/`INTF`/`INTCAP` are only defined for the register-dump diag, never written | — | tester.c:292–298, 2750–2760 |

LPT pins 1, 14, 16, 17 (`SPI_SPARE_*`) are driven low and otherwise unused
(tester.c:177–178, 199–205, 225–241); on the Pi the control port is ignored
entirely (dos.c:62–65).

## 3. GPIO pins per chip

Column legend:

- **word bit** — bit of the 16-bit register image `data[offset]`.
- **comment in `mapping[]`** — the `/* … */` text Vince wrote on that row.
- **code-derived name** — finger name computed from the array index by the
  formula at tester.c:1747 (§ 1); `index` = position in `mapping[]`.
- **usage** — finger role. "test pin, direction per test file" means: the
  `PINS` section of a `.tst` file sets `I` (UUT input → tester output),
  `O` (UUT output → tester input) or `P` (UUT open-collector output → tester
  input with pull-up) for that finger (tester.c:1754–1765). All other roles
  are fixed in code; their defaults are applied by `set_default_directions()`
  (tester.c:606–618), `set_default_pullups()` (634–647) and
  `set_default_outputs()` (622–631), and the ground/power rows are checked by
  `verify_power()` (652–672).

Default state after `tester_init_and_uut_power_verify()` (tester.c:786–831):
everything is an input without pull-up except the five `tester_output_lo[]`
pins (BA2 + 4 LEDs), which are outputs driven low; the RED LED is then
switched on if the power/ground check passed.

### Chip A = IC1 (`offset 0`, SPI data via `SO_A` / `SI_A`)

| MCP pin | MCP name | word bit | comment in `mapping[]` (source) | code-derived name (index) | usage | usage source |
|---|---|---|---|---|---|---|
| 1 | GPB0 | bit 8 | `/* AJ1 */` tester.c:441 | `AJ1` (index 7) | card-edge finger AJ1: test pin, direction per test file | tester.c:1710–1765 |
| 2 | GPB1 | bit 9 | `/* AH1 */` tester.c:440 | `AH1` (index 6) | card-edge finger AH1: test pin, direction per test file | tester.c:1710–1765 |
| 3 | GPB2 | bit 10 | `/* AF1 */` tester.c:439 | `AF1` (index 5) | card-edge finger AF1: test pin, direction per test file | tester.c:1710–1765 |
| 4 | GPB3 | bit 11 | `/* AE1 */` tester.c:438 | `AE1` (index 4) | card-edge finger AE1: test pin, direction per test file | tester.c:1710–1765 |
| 5 | GPB4 | bit 12 | `/* AD1 */` tester.c:437 | `AD1` (index 3) | card-edge finger AD1: test pin, direction per test file | tester.c:1710–1765 |
| 6 | GPB5 | bit 13 | `/* AC1 */` tester.c:436 | `AC1` (index 2) | card-edge finger AC1: test pin, direction per test file | tester.c:1710–1765 |
| 7 | GPB6 | bit 14 | `/* AB1 */` tester.c:435 | `AB1` (index 1) | card-edge finger AB1: test pin, direction per test file | tester.c:1710–1765 |
| 8 | GPB7 | bit 15 | `/* AA1 */` tester.c:434 | `AA1` (index 0) | card-edge finger AA1: test pin, direction per test file | tester.c:1710–1765 |
| 21 | GPA0 | bit 0 | `/* AJ2 */` tester.c:460 | `AJ2` (index 25) | card-edge finger AJ2: test pin, direction per test file | tester.c:1710–1765 |
| 22 | GPA1 | bit 1 | `/* AH2 */` tester.c:459 | `AH2` (index 24) | card-edge finger AH2: test pin, direction per test file | tester.c:1710–1765 |
| 23 | GPA2 | bit 2 | `/* AF2 */` tester.c:458 | `AF2` (index 23) | card-edge finger AF2: test pin, direction per test file | tester.c:1710–1765 |
| 24 | GPA3 | bit 3 | `/* AE2 */` tester.c:457 | `AE2` (index 22) | card-edge finger AE2: test pin, direction per test file | tester.c:1710–1765 |
| 25 | GPA4 | bit 4 | `/* AD2 */` tester.c:456 | `AD2` (index 21) | card-edge finger AD2: test pin, direction per test file | tester.c:1710–1765 |
| 26 | GPA5 | bit 5 | `/* AC2 */` `/* PIN 20 is PIN_GROUND_AC2 */` tester.c:455 | `AC2` (index 20) | **ground sense** AC2: input, must read low | tester.c:521, 528, 655–664 |
| 27 | GPA6 | bit 6 | `/* AB2 */` tester.c:454 | `AB2` (index 19) | card-edge finger AB2: test pin, direction per test file | tester.c:1710–1765 |
| 28 | GPA7 | bit 7 | `/* AA2 */` `/* PIN 18 is PIN_POWER_AA2 */` tester.c:453 | `AA2` (index 18) | **UUT +5 V sense** AA2: input, must read high | tester.c:535, 539, 666–670 |

### Chip B = IC2 (`offset 1`, SPI data via `SO_B` / `SI_B`)

| MCP pin | MCP name | word bit | comment in `mapping[]` (source) | code-derived name (index) | usage | usage source |
|---|---|---|---|---|---|---|
| 1 | GPB0 | bit 8 | `/* AT1 */` `/* PIN 15 is PIN_GROUND_AT1 */` tester.c:449 | `AT1` (index 15) | **ground sense** AT1: input, must read low | tester.c:520, 527, 655–664 |
| 2 | GPB1 | bit 9 | `/* AS1 */` tester.c:448 | `AS1` (index 14) | card-edge finger AS1: test pin, direction per test file | tester.c:1710–1765 |
| 3 | GPB2 | bit 10 | `/* AR1 */` tester.c:447 | `AR1` (index 13) | card-edge finger AR1: test pin, direction per test file | tester.c:1710–1765 |
| 4 | GPB3 | bit 11 | `/* AP1 */` tester.c:446 | `AP1` (index 12) | card-edge finger AP1: test pin, direction per test file | tester.c:1710–1765 |
| 5 | GPB4 | bit 12 | `/* AN1 */` tester.c:445 | `AN1` (index 11) | card-edge finger AN1: test pin, direction per test file | tester.c:1710–1765 |
| 6 | GPB5 | bit 13 | `/* AM1 */` tester.c:444 | `AM1` (index 10) | card-edge finger AM1: test pin, direction per test file | tester.c:1710–1765 |
| 7 | GPB6 | bit 14 | `/* AL1 */` tester.c:443 | `AL1` (index 9) | card-edge finger AL1: test pin, direction per test file | tester.c:1710–1765 |
| 8 | GPB7 | bit 15 | `/* AK1 */` tester.c:442 | `AK1` (index 8) | card-edge finger AK1: test pin, direction per test file | tester.c:1710–1765 |
| 21 | GPA0 | bit 0 | `/* AK2 */` tester.c:461 | `AK2` (index 26) | card-edge finger AK2: test pin, direction per test file | tester.c:1710–1765 |
| 22 | GPA1 | bit 1 | `/* AL2 */` tester.c:462 | `AL2` (index 27) | card-edge finger AL2: test pin, direction per test file | tester.c:1710–1765 |
| 23 | GPA2 | bit 2 | `/* AM2 */` tester.c:463 | `AM2` (index 28) | card-edge finger AM2: test pin, direction per test file | tester.c:1710–1765 |
| 24 | GPA3 | bit 3 | `/* AN2 */` tester.c:464 | `AN2` (index 29) | card-edge finger AN2: test pin, direction per test file | tester.c:1710–1765 |
| 25 | GPA4 | bit 4 | `/* AP2 */` tester.c:465 | `AP2` (index 30) | card-edge finger AP2: test pin, direction per test file | tester.c:1710–1765 |
| 26 | GPA5 | bit 5 | `/* AR2 */` tester.c:466 | `AR2` (index 31) | card-edge finger AR2: test pin, direction per test file | tester.c:1710–1765 |
| 27 | GPA6 | bit 6 | `/* AS2 */` tester.c:467 | `AS2` (index 32) | card-edge finger AS2: test pin, direction per test file | tester.c:1710–1765 |
| 28 | GPA7 | bit 7 | `/* AT2 */` tester.c:468 | `AT2` (index 33) | card-edge finger AT2: test pin, direction per test file | tester.c:1710–1765 |

### Chip C = IC3 (`offset 2`, SPI data via `SO_C` / `SI_C`)

| MCP pin | MCP name | word bit | comment in `mapping[]` (source) | code-derived name (index) | usage | usage source |
|---|---|---|---|---|---|---|
| 1 | GPB0 | bit 8 | `/* BF1 */` tester.c:477 | `BF1` (index 41) | card-edge finger BF1: test pin, direction per test file | tester.c:1710–1765 |
| 2 | GPB1 | bit 9 | `/* BE1 */` tester.c:476 | `BE1` (index 40) | card-edge finger BE1: test pin, direction per test file | tester.c:1710–1765 |
| 3 | GPB2 | bit 10 | `/* BD1 */` tester.c:475 | `BD1` (index 39) | card-edge finger BD1: test pin, direction per test file | tester.c:1710–1765 |
| 4 | GPB3 | bit 11 | `/* BC1 */` tester.c:474 | `BC1` (index 38) | card-edge finger BC1: test pin, direction per test file | tester.c:1710–1765 |
| 5 | GPB4 | bit 12 | `/* BB1 */` tester.c:473 | `BB1` (index 37) | card-edge finger BB1: test pin, direction per test file | tester.c:1710–1765 |
| 6 | GPB5 | bit 13 | `/* BA1 */` tester.c:472 | `BA1` (index 36) | card-edge finger BA1: test pin, direction per test file | tester.c:1710–1765 |
| 7 | GPB6 | bit 14 | `/* AV1 */` tester.c:451 | `AV1` (index 17) | card-edge finger AV1: test pin, direction per test file | tester.c:1710–1765 |
| 8 | GPB7 | bit 15 | `/* AU1 */` tester.c:450 | `AU1` (index 16) | card-edge finger AU1: test pin, direction per test file | tester.c:1710–1765 |
| 21 | GPA0 | bit 0 | `/* AU2 */` tester.c:469 | `AU2` (index 34) | card-edge finger AU2: test pin, direction per test file | tester.c:1710–1765 |
| 22 | GPA1 | bit 1 | `/* AV2 */` tester.c:470 | `AV2` (index 35) | card-edge finger AV2: test pin, direction per test file | tester.c:1710–1765 |
| 23 | GPA2 | bit 2 | `/* BA2 */` `/* PIN 54 is PIN_POWER_BA2_NC (no connection) */` tester.c:491 | `BA2` (index 54) | **BA2 "no connect"**: fixed output, latch 0 (`/* no connect, so just make it an output lo */`); counted as power pin `P` only in the stats printout, not in `power_pin[]` (§ 4 F4). **PCB: this finger is VPP** — the firmware drives an output low into the supply (§ 4 F8) | tester.c:543, 552, 606–618, 2112–2113 |
| 24 | GPA3 | bit 3 | `/* BB2 */` tester.c:492 | `BB2` (index 55) | card-edge finger BB2: test pin, direction per test file | tester.c:1710–1765 |
| 25 | GPA4 | bit 4 | `/* BC2 */` `/* PIN 56 is PIN_GROUND_BC2 */` tester.c:493 | `BC2` (index 56) | **ground sense** BC2: input, must read low | tester.c:523, 530, 655–664 |
| 26 | GPA5 | bit 5 | `/* BD2 */` tester.c:494 | `BD2` (index 57) | card-edge finger BD2: test pin, direction per test file | tester.c:1710–1765 |
| 27 | GPA6 | bit 6 | `/* BE2 */` tester.c:495 | `BE2` (index 58) | card-edge finger BE2: test pin, direction per test file | tester.c:1710–1765 |
| 28 | GPA7 | bit 7 | `/* BF2 */` tester.c:496 | `BF2` (index 59) | card-edge finger BF2: test pin, direction per test file | tester.c:1710–1765 |

### Chip D = IC4 (`offset 3`, SPI data via `SO_D` / `SI_D`)

| MCP pin | MCP name | word bit | comment in `mapping[]` (source) | code-derived name (index) | usage | usage source |
|---|---|---|---|---|---|---|
| 1 | GPB0 | bit 8 | `/* BR1 */` tester.c:485 | `BR1` (index 49) | card-edge finger BR1: test pin, direction per test file | tester.c:1710–1765 |
| 2 | GPB1 | bit 9 | `/* BP1 */` tester.c:484 | `BP1` (index 48) | card-edge finger BP1: test pin, direction per test file | tester.c:1710–1765 |
| 3 | GPB2 | bit 10 | `/* BN1 */` tester.c:483 | `BN1` (index 47) | card-edge finger BN1: test pin, direction per test file | tester.c:1710–1765 |
| 4 | GPB3 | bit 11 | `/* BM1 */` tester.c:482 | `BM1` (index 46) | card-edge finger BM1: test pin, direction per test file | tester.c:1710–1765 |
| 5 | GPB4 | bit 12 | `/* BL1 */` tester.c:481 | `BL1` (index 45) | card-edge finger BL1: test pin, direction per test file | tester.c:1710–1765 |
| 6 | GPB5 | bit 13 | `/* BK1 */` tester.c:480 | `BK1` (index 44) | card-edge finger BK1: test pin, direction per test file | tester.c:1710–1765 |
| 7 | GPB6 | bit 14 | `/* BJ1 */` tester.c:479 | `BJ1` (index 43) | card-edge finger BJ1: test pin, direction per test file | tester.c:1710–1765 |
| 8 | GPB7 | bit 15 | `/* BH1 */` tester.c:478 | `BH1` (index 42) | card-edge finger BH1: test pin, direction per test file | tester.c:1710–1765 |
| 21 | GPA0 | bit 0 | `/* BH2 */` tester.c:497 | `BH2` (index 60) | card-edge finger BH2: test pin, direction per test file | tester.c:1710–1765 |
| 22 | GPA1 | bit 1 | `/* BJ2 */` tester.c:498 | `BJ2` (index 61) | card-edge finger BJ2: test pin, direction per test file | tester.c:1710–1765 |
| 23 | GPA2 | bit 2 | `/* BK2 */` tester.c:499 | `BK2` (index 62) | card-edge finger BK2: test pin, direction per test file | tester.c:1710–1765 |
| 24 | GPA3 | bit 3 | `/* BL2 */` tester.c:500 | `BL2` (index 63) | card-edge finger BL2: test pin, direction per test file | tester.c:1710–1765 |
| 25 | GPA4 | bit 4 | `/* BM2 */` tester.c:501 | `BM2` (index 64) | card-edge finger BM2: test pin, direction per test file | tester.c:1710–1765 |
| 26 | GPA5 | bit 5 | `/* BN2 */` tester.c:502 | `BN2` (index 65) | card-edge finger BN2: test pin, direction per test file | tester.c:1710–1765 |
| 27 | GPA6 | bit 6 | `/* BP2 */` tester.c:503 | `BP2` (index 66) | card-edge finger BP2: test pin, direction per test file | tester.c:1710–1765 |
| 28 | GPA7 | bit 7 | `/* BR2 */` tester.c:504 | `BR2` (index 67) | card-edge finger BR2: test pin, direction per test file | tester.c:1710–1765 |

### Chip E = IC5 (`offset 4`, SPI data via `SO_E` / `SI_E`)

| MCP pin | MCP name | word bit | comment in `mapping[]` (source) | code-derived name (index) | usage | usage source |
|---|---|---|---|---|---|---|
| 1 | GPB0 | bit 8 | `/* GREEN  LED */` tester.c:514 | — (index 76, `PIN_LED_GREEN`) | **GREEN LED** output (default low = off); on = power/ground sense OK, in diags 1 and 2 (`green led: on = all power good …`) | tester.c:544, 553, 912, 991, 1000, 1090 |
| 2 | GPB1 | bit 9 | `/* RED    LED */` tester.c:515 | — (index 77, `PIN_LED_RED`) | **RED LED** output; on after successful init + UUT power check (normal operation); in diag 2 on = "exactly one test pin high" | tester.c:545, 554, 815, 1091 |
| 3 | GPB2 | bit 10 | `/* YELLOW LED */` tester.c:516 | — (index 78, `PIN_LED_YELLOW`) | **YELLOW LED** output; defined and driven low, **never switched on anywhere** | tester.c:546, 555 |
| 4 | GPB3 | bit 11 | `/* RED2   LED */` tester.c:517 | — (index 79, `PIN_LED_RED2`) | **RED2 LED** output; diag 1: on = "only one pin grounded" (`red2 led: on = only one pin grounded`); test run: pulsed on the configured trigger step (scope trigger, menu `3 set test trigger`) | tester.c:547, 556, 913, 992, 2247, 2389, 3156–3265 |
| 5 | GPB4 | bit 12 | `/* BV1 */` tester.c:489 | `BV1` (index 53) | card-edge finger BV1: test pin, direction per test file | tester.c:1710–1765 |
| 6 | GPB5 | bit 13 | `/* BU1 */` tester.c:488 | `BU1` (index 52) | card-edge finger BU1: test pin, direction per test file | tester.c:1710–1765 |
| 7 | GPB6 | bit 14 | `/* BT1 */` `/* PIN 51 is PIN_GROUND_BT1 */` tester.c:487 | `BT1` (index 51) | **ground sense** BT1: input, must read low | tester.c:522, 529, 655–664 |
| 8 | GPB7 | bit 15 | `/* BS1 */` tester.c:486 | `BS1` (index 50) | card-edge finger BS1: test pin, direction per test file | tester.c:1710–1765 |
| 21 | GPA0 | bit 0 | `/* BS2 */` tester.c:505 | `BS2` (index 68) | card-edge finger BS2: test pin, direction per test file | tester.c:1710–1765 |
| 22 | GPA1 | bit 1 | `/* BT2 */` tester.c:506 | `BT2` (index 69) | card-edge finger BT2: test pin, direction per test file | tester.c:1710–1765 |
| 23 | GPA2 | bit 2 | `/* BU2 */` tester.c:507 | `BU2` (index 70) | card-edge finger BU2: test pin, direction per test file | tester.c:1710–1765 |
| 24 | GPA3 | bit 3 | `/* BV2 */` tester.c:508 | `BV2` (index 71) | card-edge finger BV2: test pin, direction per test file | tester.c:1710–1765 |
| 25 | GPA4 | bit 4 | `/* PROBE_1 */` `/* PIN 72 */` tester.c:510 | — (index 72, `PIN_PROBE_1`) | **PROBE_1**: input, listed in `tester_input_w_pullup[]`; pull-up never actually enabled (§ 4 F1) and no external pull-up on the PCB (JH) → floating input; **never read** by any code path | tester.c:561, 568, 639–647 |
| 26 | GPA5 | bit 5 | `/* PROBE_2 */` tester.c:511 | — (index 73, `PIN_PROBE_2`) | **PROBE_2**: as PROBE_1 | tester.c:562, 569, 639–647 |
| 27 | GPA6 | bit 6 | `/* PROBE_3 */` tester.c:512 | — (index 74, `PIN_PROBE_3`) | **PROBE_3**: as PROBE_1 | tester.c:563, 570, 639–647 |
| 28 | GPA7 | bit 7 | `/* PROBE_4 */` `/* PIN 75 */` tester.c:513 | — (index 75, `PIN_PROBE_4`) | **PROBE_4**: as PROBE_1 | tester.c:564, 571, 639–647 |

## 4. Comment-vs-code discrepancies and other findings

| # | finding | comment / intent | code | source |
|---|---|---|---|---|
| F1 | **Probe pull-ups are never enabled.** `set_default_pullups()` zeroes the array and then `&=` the probe mask — the result stays 0. The array name `tester_input_w_pullup` and the `/* pullup enables */` comment show `\|=` was intended. Diag 1 additionally enables pull-ups on *unused* pins, but the probes are in `used[]`, so they stay without pull-up there too; only diag 3 (`0xFFFF`) enables them. Since the PCB has no external pull-ups on the probe pins either (JH, 2026-11-25), the four probe inputs float in normal operation | "input w/ pullup" | `data_out[offset] &= mask;` on a zeroed array | tester.c:566–572, 639–647, 930, 1152 |
| F2 | **Probes are never read.** `PIN_PROBE_*` appear only in the definitions and in the `used[]`/direction/pull-up bookkeeping; no code path samples their GPIO bits | `/* PROBE_1 */` … | no reader | tester.c:510–513, 561–572, 684–702 |
| F3 | **YELLOW LED is never switched on** | `/* YELLOW LED */` | only in `tester_output_lo[]` (driven low) | tester.c:516, 546, 555 |
| F4 | **BA2 classified inconsistently**: `get_pin_type_char()` prints it as `T` (tester-fixed) via `tester_output_lo[]`, the test-file stats printer prints `P` (power) via `PIN_POWER_BA2_NC`; it is *not* in `power_pin[]`, so `verify_power()` ignores it | `/* PIN 54 is PIN_POWER_BA2_NC (no connection) */`, `/* no connect, so just make it an output lo */` | output, latch 0 | tester.c:491, 543, 552, 578–600, 2112–2113 |
| F5 | **Status-line polarity is split across layers**: `tester.c` samples MISO as `== 0` → bit set (inverter assumed in hardware); `SPI_SI_E_PIN_11_IN` additionally inverts for the LPT Busy line; `dos.c` XORs status bits 0–6 (`lp_invert[1] = 0x80`) to compensate the removed LS06 | `/* Tricky inverted inversion here compensates for removed LS06 inverter chip. */` | see sources | tester.c:195–201, 278–282; dos.c:42–56; README lines 16–19 |
| F6 | Diag 2 ("walking one output") writes `REG_GPIO` instead of `REG_OLAT` — functionally identical on the MCP23S17 (a GPIO write goes to OLAT) | — | `reg_write( REG_GPIO, reg_out )` | tester.c:1032 |
| F7 | The stats printer reports `66 - number_columns` as "not used", i.e. the author counts 72 fingers minus 4 ground minus 2 power (AA2, BA2) = 66 testable fingers | — | literal `66` | tester.c:2150 |
| F8 | **BA2 is VPP on the PCB, not "no connection".** JH (2026-11-25): the board has two VPP fingers, which per the firmware's own power/ground classification are the two `A2` positions, AA2 and BA2. Vince's comment calls BA2 "no connection" and the code makes it an output driven low (`tester_output_lo[]`), i.e. IC3 pin 23 (GPA2) sinks the UUT supply whenever the chips are configured | `/* PIN 54 is PIN_POWER_BA2_NC (no connection) */` | output, latch 0 | tester.c:491, 543, 552, 606–618 |

## 5. Cross-check against the PCB inventory

PCB inventory (JH, 2026-11-25): 4 LEDs, 4 probe pins, 72 potential flip-chip
fingers (2 slots × 2 sides × 18 letters) = 80 signals = 5 × 16 GPIO.

| PCB item | found in § 3 | not found / not usable |
|---|---|---|
| 4 LEDs | 4 — GREEN, RED, YELLOW, RED2 (IC5 GPB0…GPB3) | none missing; YELLOW is mapped but never lit (F3) |
| 4 probe pins | 4 — PROBE_1…4 (IC5 GPA4…GPA7) | none missing; mapped but never read, floating (F1, F2) |
| 72 fingers | 72 — every `<slot><letter><side>` combination appears exactly once (`verify_mapping()` asserts that all 80 bits are used exactly once, tester.c:722–766) | **6 fingers are mapped but not available as test pins** — see below |

Fingers that a `.tst` file cannot use (expected: 2 VPP + 4 GND):

| finger | chip / pin | firmware role | source |
|---|---|---|---|
| AA2 | IC1 GPA7 (pin 28) | VPP: `power_pin[]`, input, must read high | tester.c:535, 539, 666–670 |
| BA2 | IC3 GPA2 (pin 23) | VPP on the PCB; firmware: "no connection", output driven low (F4, F8) | tester.c:543, 552 |
| AT1 | IC2 GPB0 (pin 1) | GND: `ground_pin[]`, input, must read low | tester.c:520, 527, 655–664 |
| AC2 | IC1 GPA5 (pin 26) | GND: `ground_pin[]`, input, must read low | tester.c:521, 528, 655–664 |
| BT1 | IC5 GPB6 (pin 7) | GND: `ground_pin[]`, input, must read low | tester.c:522, 529, 655–664 |
| BC2 | IC3 GPA4 (pin 25) | GND: `ground_pin[]`, input, must read low | tester.c:523, 530, 655–664 |

72 − 6 = 66 testable fingers, which is the literal `66` in the stats printer
(F7). The test-file parser does not refuse these six fingers explicitly — it
only checks that a finger is not used twice (tester.c:1767–1775) — so a
`.tst` naming AA2, BA2 or a ground finger would silently override the
power/ground role for that run.

## 6. Open questions

All three questions from the first version (chip↔IC mapping, probe pull-ups,
package) were answered by JH on 2026-11-25 and folded into § 1a, § 4 F1 and
the introduction. Currently none open.
