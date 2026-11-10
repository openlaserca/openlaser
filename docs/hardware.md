# Hardware — Cloudray HQPI V1.4

## Verified / reported facts

| Item | Value | Status |
|---|---|---|
| MCU | GigaDevice GD32F303CCT6 (LQFP48, Cortex-M4F, 120 MHz, 256 KB flash, 48 KB SRAM) | Reported by owner; re-confirm from the chip marking photo |
| Original firmware | Earlier report: read-protected, and a backup attempt caused a mass erase. **Superseded by the SWD probe of 2026-11-10: the flash is NOT erased and NOT read-protected.** Option byte RDP = 0xA5 (unprotected), FMC_OBSTAT SPC = 0. Flash holds a valid image: initial SP 0x2000C000, reset vector 0x08000B8D, CPU found running at 0x0801E5BE; the last 16 bytes of flash are erased. Backup (read twice, identical) in `firmware-backup/` (git-ignored). **Identified from its strings as a grblHAL 1.1f build of the DimDimKo GD32F30x driver, board `GENERICGD32F303CC`, USB CDC, built with gnu-tools-for-stm32 14.3 (2025-10-27): NOT Cloudray stock firmware.** | OpenOCD read-only probe |
| Host software | LightBurn (GRBL device) | Vendor |
| Supply | 24 V, **taken from the laser PSU** in this machine (owner 2026-11-10). Powering the board normally therefore means powering the laser PSU. For bench work, power the board from a separate 24 V supply with the laser PSU unplugged from mains. **USB does NOT power the MCU**: 3.3 V reads 0 V with only USB plugged in (owner 2026-11-10). | Vendor listing / owner |
| Axes | 2 (X/Y), on-board drivers | Vendor listing |
| Stepper drivers | HR4988 family (from photo; suffix unclear) | Photo. Check the HR4988 datasheet pin order before tracing. |
| Board revision | V1.4. A Cloudray SKU suffix `V13` suggests V1.3 exists; the layout is *reported* to be identical. | **Unverified.** Treat V1.3 material as a lead, not a fact. |

## Photo observations (2026-11-09)

Source: `docs/Board Photos/26-11-09 15-24-22 2904.jpg` (component side) and
`26-11-09 15-24-35 2905.jpg` (back). These are **visual observations only**.
They are not continuity-verified.

| Item | Observation | Confidence |
|---|---|---|
| Silkscreen | "HQPi H2-V1.4", date code "250818" (2025-08-18 presumably) | High |
| MCU | **GD32F303CCT6**, lot "CUME520 AS24??", GigaDevice / ARM (photo 0002) | **High: marking clearly legible** |
| Stepper drivers | 2 × QFN, marking "HR4988…" (suffix unclear), not A4988 | High for HR4988 family |
| **Crystal** | **None visible** anywhere near the MCU (only decoupling caps and one 10 kΩ "1002"). No component on the back side. | Medium-high. **Critical:** SPL `SystemInit()` expects an 8 MHz HXTAL and hangs without one. Firmware must run from IRC8M. |
| **USB path** | The USB-B socket goes through two "470" (47 Ω, corrected from the photo 0005 close-up) series resistors to a **WCH CH341F** (QFN28, WCH logo, photo 0001), a USB-to-UART/I2C/parallel bridge with a built-in oscillator (no crystal needed). | **High for the part.** The host link is the CH341's UART into an MCU USART: **no native USB CDC on this board.** Still to trace: which MCU pins the CH341 TXD/RXD reach (PA9/PA10 = USART0 is the usual choice), and whether PA11/PA12 are left unconnected. Hosts need the WCH CH341 serial driver (built into Linux/macOS; Windows installs it automatically or from WCH). |
| 4-pin header | Through-hole, below the MCU, square pad = pin 1, unpopulated | Likely SWD or UART. Trace it. |
| User I/O | Reset button ("Rest"), one 0603 LED (bottom right) | High |
| CH341 ↔ MCU area (photo 0005) | A row of "1000" (100 Ω) resistors between the CH341 and the MCU, probably series resistors on the UART lines. A SOT-23 part beside the USB socket (ESD protection or a switch?). A "2x1" assembly-option block with a "0" Ω link and empty pads. | Visual only. Trace the 100 Ω parts to find the UART pins. The 2x1 option may select CH341 mode/power. |
| Large empty rectangle | Silkscreen outline below the MCU, no pads visible: probably a label or display area | Low |
| Power | Buck converter: SOIC-8 marked like an **XLSEMI XL1509** (suffix unclear) with a 68 µH inductor "680", for 24 V → 5 V (presumably). Plus an unmarked-in-photo SOT-223 LDO, probably for 3.3 V. An SMB diode "GK B1? MG" on the input is probably reverse-polarity/TVS protection. | Medium |
| Laser buffer (part 8) | **TI SN74LVC2G17** (marking "C175"), 5 V supply, non-inverting push-pull. PA1 → LO, PA8 → PWM, about 10 Ω series on each output. | **High:** marking plus pinout match |
| Laser / EX3 interface (lower-left) | SOT-23-6 and SOT-23 transistors, three SOD-123 diodes, 1 kΩ/2 kΩ/10 kΩ resistors, a "0" Ω link, and several empty pads, next to the PWM and EX3 connectors | Visual only. This is almost certainly the PWM/LO output stage and the EX3 input conditioning. Trace it to find each output's **reset-state level**. |
| Stepper sense | "R360" (0.36 Ω) on the Y driver, "R470" (0.47 Ω) on the X driver, "6801" (6.8 kΩ) parts nearby | **High** (re-checked 2026-11-10 on photo 2904 turned upright: the "X ◄" connector's driver carries the two R470 parts, the "Y ►" connector's driver the two R360; see docs/probing/sense_resistors.jpg). X max ≈ 0.88 A, Y ≈ 1.15 A. **X and Y use different sense resistors, so the motor current differs per axis.** Probably intentional; it limits `$` current assumptions. |
| Unpopulated options | Several empty pads with "2x1" brackets near the EX1/EX2 inputs and near USB, suggesting assembly-option jumpers | Medium |

### Connectors (from silkscreen, front + back)

| Connector | Pins (silkscreen order) | Presumed use |
|---|---|---|
| Top-left 4-pin (power/laser) | LO · NC · GND · 24V | 24 V input and **LO = laser fire (L) to the laser PSU** |
| Y motor (4-pin) | B− · B+ · A+ · A− | Y stepper coils |
| X motor (4-pin) | B− · B+ · A+ · A− | X stepper coils |
| EX2 (2-pin) | EX2 · GND | Auxiliary input 2 |
| EX1 (2-pin) | EX1 · GND | Auxiliary input 1 |
| Left 5-pin | GND · LY · LX · GND · 5V | **X/Y limit switches** (5 V supply suggests K40-style optical endstops) |
| Left 3-pin | NC · GND · PWM | **Laser PWM (IN) to the laser PSU** |
| Left 2-pin | GND · EX3 | Auxiliary input 3 (water protect / door?) |

## Unknowns

See [compatibility-report.md §7](compatibility-report.md#7-information-needed-for-an-accurate-hqpi-v14-board-definition)
for the full checklist, and record the results in [pinout.md](pinout.md).

## Safety-relevant hardware questions

1. Is there a hardware path that holds the laser OFF while the MCU is in reset
   or erased (pull-down/pull-up on the L/TTL line)?
2. Is water-protect (WP) wired straight to the laser PSU, or only read by the MCU?
3. Does anything other than the MCU gate laser power, such as a key switch,
   interlock or E-stop on the machine side?

Until these are answered, assume that **software is the only protection** and
keep the laser PSU's fire input physically disconnected
(see [safety.md](safety.md)).

## Motion hardware (owner, 2026-11-10)

| Item | Value | Status |
|---|---|---|
| X test motor | NEMA 17, label "17HA512H"; family 17HA, maker reported as Smooth Motor | Owner. No public datasheet found (web search 2026-11-10). Maker: owner-supplied, unverified. |
| Step angle | **0.9°** (400 full steps/rev) | Measured: 6400 microsteps = 1 rev at the strapped 1/16 |
| Rated current | **estimated 0.5–0.6 A/phase** (owner-supplied estimate, not a datasheet value) | TODO: confirm (label, seller, or coil resistance). Run at ≤ 0.5 A until confirmed |
| Pulley | 20 teeth | Owner |
| Belt | ? (GT2, 2 mm pitch, assumed) | TODO: confirm |
| Steps/mm | 6400 / (20 × 2 mm) = **160** if GT2 | Calculated, to verify by a measured move |
| Step rate at 500 mm/s | 160 × 500 = **80 kHz** | Calculated |

### Machine motors (owner, 2026-11-10)

The 17HA512H above is a bench **test** motor only. The machine itself has two:

| Item | Value | Status |
|---|---|---|
| Model | **17HS4401S-SZ**, NEMA 17, 40 mm body, 4-lead | Owner |
| Rated current | **1.5 A/phase** | Owner (label) |
| Holding torque | 0.4 N·m | Owner (label) |
| Step angle | 1.8° expected for the 17HS4401 family | To confirm on the machine: 3200 microsteps should = 1 rev |
| Steps/mm (20 T GT2, 1/16) | 3200 / 40 = **80** | Calculated; verify by measured move |
| Step rate at 500 mm/s | **40 kHz** | Calculated |

**The board cannot reach the rated 1.5 A**: with REF ≤ 3.3 V the sense
resistors cap X at ≈ 0.88 A and Y at ≈ 1.15 A (docs/pinout.md). This matches
the original Cloudray firmware's `$60` maximum of 0.9. X therefore runs at
≈ 59 % of rated current (Y ≈ 77 %), so torque is reduced in proportion.
Higher current would need a hardware change (lower Rsense), outside the
current scope.

### Option: X axis on the stronger driver (`HQPI_SWAP_XY`, 2026-11-10)

Raster engraving puts the hardest work (fast reversals) on X, but the
driver behind the board's "X" connector is the weaker one (R470, ~0.88 A).
Build option `HQPI_SWAP_XY=1` (env `hqpi_v1_4_bench_swapxy`) swaps the axes:

| | Default (connectors as labelled) | `HQPI_SWAP_XY=1` |
|---|---|---|
| X motor plugs into | "X" connector | **"Y" connector** |
| Y motor plugs into | "Y" connector | **"X" connector** |
| X axis step/dir | PB6 / PB7 | PB8 / PB9 |
| `$140` (X) max | 877 mA | **1145 mA** |
| `$141` (Y) max | 1145 mA | 877 mA |
| Limit inputs | LX = X, LY = Y | unchanged: LX = X axis, LY = Y axis |

Verified in the compiled image: step map X = 0x100 (PB8), Y = 0x040 (PB6);
dir map X = 0x200 (PB9), Y = 0x080 (PB7). `$I` shows
`[OPENLASER:XY SWAPPED ...]`. Settings saved under the other mode that exceed
the new limits fall back to the 500 mA defaults at boot.

Trade-off: Y (the heavier gantry) gets the 0.88 A driver; it mostly takes
short line steps in raster, so keep its acceleration lower for vector work.
Alternative with no swap: replace the X driver's two R470 with R360.
