# HQPI V1.4 Pin Map — Verification Record

**Status: PARTIALLY VERIFIED (2026-11-09).** Orientation check passed: pins 8/23/35/47 = GND, so the pin numbering in docs/probing/mcu_pins.jpg is confirmed. Rows marked "owner" are continuity-verified. Do not copy pins from the V1.3 board, from other
GRBL boards or from `boards/generic/generic_map.h`.

## How to fill in a row

- Trace each net with a continuity meter, **board unpowered**, from the
  connector or driver pin to the MCU pin.
- Record the evidence: the photo filename and how the net was measured.
- Note any series resistor, pull-up/pull-down, optocoupler or buffer on the net.
- A row counts as VERIFIED only when the evidence column is filled in.

GD32F303CCT6 is LQFP48. Pin numbers below are package pins; "port" means, for
example, PA8.

## MCU-fixed functions (from the datasheet; still confirm the routing)

| Function | Port | Pkg pin | Status | Evidence |
|---|---|---|---|---|
| SWDIO | PA13 | 34 | **continuity** | 4-pin header, leftmost hole (owner 2026-11-09) |
| SWCLK | PA14 | 37 | **continuity** | 4-pin header, 2nd hole (owner 2026-11-09) |
| NRST | — | 7 | datasheet | TODO |
| BOOT0 | — | 44 | **owner (resistance)** | Owner 2026-11-09: **7.87 (presumed kΩ) to GND**, so a pull-down (likely a 10 kΩ part read in-circuit). BOOT0 = low: **the chip boots from main flash.** To confirm: unit kΩ, measured against GND. |
| USB DM | PA11 | 32 | datasheet | TODO |
| USB DP | PA12 | 33 | datasheet | TODO: D+ pull-up fixed or GPIO-switched? |
| HXTAL in/out | PD0/PD1 | 5/6 | **owner continuity** | **Not connected (2026-11-09). No crystal: firmware must clock from IRC8M.** |

## Connector → MCU tracing worksheet

Connector labels come from the silkscreen (see [hardware.md](hardware.md#connectors-from-silkscreen-front--back)).
Fill in the MCU pin for each one.

| Connector pin | MCU port | Pkg pin | Parts in between | Resistance to GND / 3V3 / 5V | Evidence |
|---|---|---|---|---|---|
| LO (laser fire) | **PA1** via SN74LVC2G17 | 11 | ~10 Ω series (10.2–10.5 Ω measured) | No pull on PA1. LO → GND ≈ **69 kΩ** (owner, unpowered; likely leakage through the unpowered buffer, not a deliberate pull-down). LO → 5V: **OL**, LO → 24V: **OL** (owner 2026-11-09). **No pull-up on LO.** | Machine wiring (owner 2026-11-09): LO → PSU **L** (yellow wire), **active-LOW**. Laser off = PA1 high. |
| PWM (laser power) | **PA8** via SN74LVC2G17 | 29 | ~10 Ω series (10.4–10.5 Ω). PWM → GND ≈ **69 kΩ** (owner 2026-11-09; supersedes an earlier "4.1" reading), the same as LO: leakage through the unpowered buffer, **no deliberate pull-down**. PWM → 5V ≈ **74 kΩ** (owner): also leakage-level, **no pull-up**. PWM → 24V ≈ **79 kΩ** (owner): leakage-level. | Owner 2026-11-09 (corrected): **part 8 right side: top-right = PA1, middle-right = GND, bottom-right = PA8.** (An earlier note placed PA8 on middle-right; superseded.) This is the standard dual buffer/gate SOT-23-6 arrangement (inputs on the corners, GND in the middle, outputs opposite the inputs, supply on middle-left), which suggests **PA1 → LO and PA8 → PWM**. Owner 2026-11-09: **middle-left = 5V**, so part 8 is powered from 5 V and translates the MCU's 3.3 V signals to 5 V for the laser PSU. **Part 8 marking "C175" = TI SN74LVC2G17DBVR** (dual Schmitt-trigger buffer, push-pull outputs; "C175" is listed by TI as a valid top-side marking for that part). Its pinout (1A, GND, 2A / 2Y, VCC, 1Y, each output opposite its input) matches every measurement. **PA1 → 1Y → LO and PA8 → 2Y → PWM are therefore established** (non-inverting: output follows input). **SAFETY:** a floating CMOS input gives an undefined output. During MCU reset or with blank flash, PA1/PA8 float, so LO/PWM are undefined unless pull-downs exist on pins 11/29. Owner 2026-11-09: **pins 11 and 29 show no reading to GND, so there is NO pull-down.** Owner 2026-11-09: **no reading to 3V3 either, so NO pull-up.** Confirmed: **LO and PWM are undefined whenever PA1/PA8 are not actively driven** (reset, power-up, blank or crashed MCU). Still unconfirmed until the marking is read or a powered test is done. Part 8 is a 6-leg SOT-23-6 device (dual transistor, or a dual buffer/gate: marking not yet read), so both laser signals go through this one part. Legs are named by position with the board oriented as in photo 0004 (connectors on the left). Owner measurements: PA1/PA8 → right legs ≈ 0.2 Ω (direct). **Top-left leg → LO ≈ 10.5 Ω; bottom-left leg → PWM ≈ 10.5 Ω** (probably a ~10 Ω series resistor on each output). So part 8 has its inputs on the right (PA1, PA8) and outputs on the left (LO, PWM). Still open: which input drives which output (can't be measured with an ohmmeter through an active part; needs the part marking or a powered logic test), the middle-left and bottom-right legs (likely supply/GND), and the part marking. Earlier note: "PA8 and PA1 feed to a transistor, I think to PWM". Not yet established which transistor (8/13), through which parts, or which connector each output reaches. Note: PA8 = TIMER0_CH0, the driver's current PWM pin. PA1 = TIMER1_CH1, but **TIMER1 is the driver's stepper timer**, so PA1 can't be a hardware PWM output without reallocating timers. Likely split (unconfirmed): PA8 = PWM, PA1 = LO enable. | | |
| LX (X limit) | **PA4** | **14** | | ~10 kΩ pull-up (9.1 kΩ to 3V3, 10.8 kΩ to 5V measured, unpowered); idles HIGH, switch/sensor pulls LOW. **Powered: LX connector pin reads 3.7 V to GND** (owner 2026-11-10, nothing connected): suggests the pull-up goes to **5 V** and PA4's protection diode clamps at ≈ 3.3 + 0.4 V (injection ≈ 0.1 mA with ~10 kΩ: tolerable, but note PA4 is not 5 V tolerant). TODO: confirm the pull-up rail. | **owner continuity** | LX → PA4 = **0.9 kΩ** (series resistor). Earlier LX → PB14 = 22.45 kΩ was a pull-up-chain artefact (owner 2026-11-09) |
| LY (Y limit) | **PA3** | **13** | | same as LX | **owner continuity** | LY → PA3 = **0.9 kΩ**. Earlier LY → PB15 = 21.55 kΩ was an artefact |
| EX1 | ? | ? | | | |
| EX2 | ? | ? | | | |
| EX3 | ? | ? | | | |
| LED connector | ? | ? | | | | Function unknown (readings inconclusive) |
| **4-pin header = SWD** | left → right, as in photo 0001 (connectors at top, square pad on the right): **SWDIO (PA13, pkg 34) · SWCLK (PA14, pkg 37) · 3V3 (pkg 24) · GND (square pad)** | 34 / 37 / 24 / — | | | Owner continuity test 2026-11-09 (an earlier beep-mode pass missed these). TODO: confirm the left/right reference matches photo 0001, i.e. that the square pad is GND. NRST is **not** on the header, so connect under-reset needs NRST wired separately or software reset. |
| PA11 / PA12 (pkg 32/33) | — | 32/33 | | Owner 2026-11-09: "no tone", recorded as **not connected** (to confirm the test referred to pins 32/33). | |
| CH341F UART ↔ MCU TX | **PA9** (USART0_TX) | **30** | part 11 (100 Ω series), **bottom** end on pin 30 | 100 Ω series | Owner continuity test 2026-11-09 |
| CH341F UART ↔ MCU RX | **PA10** (USART0_RX) | **31** | part 10 (100 Ω series per photo marking "1000"), **bottom** end on pin 31 | 100 Ω series | Owner continuity test 2026-11-09 |
| | | | | | **UART link = USART0 on PA9/PA10.** This matches the DimDimKo driver's `serial.c` exactly (USART0, PA9/PA10), so no driver change is needed. Step 0 passed: **verified.** Optional: the top ends of parts 10/11 → CH341 pin positions. |

## Board functions (all UNKNOWN)

| Function | Port | Pkg pin | Polarity / idle state | Buffer / pulls | Status | Evidence |
|---|---|---|---|---|---|---|
| X STEP | **PB6** | **42** | rising edge = step | | **owner continuity** | Owner 2026-11-09: X driver (right chip) pin 16 → PB6 |
| X DIR | **PB7** | **43** | | | **owner continuity** | Owner 2026-11-09: X driver pin 19 → PB7 |
| X+Y /ENABLE (shared) | **PC15** | **4** | active-low (HR4988) | | **verified powered** | **One /ENABLE for BOTH drivers** (2026-11-10): PC15 LOW enables X and Y (both hold and step); with PC14 LOW and PC15 HIGH, Y stays disabled and its pin 2 reads 3.3 V. Owner continuity 2026-11-09 had X pin 2 → PC15. PC13–PC15 are backup-domain pins (low drive, ≤ 2 MHz): fine for a CMOS enable; the firmware must not enable the LSE oscillator. |
| Y STEP | **PB8** | **45** | rising edge = step | | **owner continuity** | Owner 2026-11-09: Y driver (left chip, next to the Y connector) pin 16 → PB8 |
| Y DIR | **PB9** | **46** | | | **owner continuity** | Owner 2026-11-09: Y driver (left chip) pin 19 → PB9 |
| PC14 | **PC14** | **3** | unknown | | **function UNKNOWN** | Not the Y enable (powered test 2026-11-10); the 2026-11-09 continuity reading PC14 → Y pin 2 was a mis-probe. Left as an input, never driven. TODO: trace. |
| Driver MS1/2/3 (pins 9–11) | not found on any MCU pin | | | | owner 2026-11-09: no MCU connection found | Owner readings: MS1 4.6 kΩ GND / 0.9 kΩ 5V; MS2 4.6 kΩ GND / 0.9 kΩ 5V; MS3 **9.9 kΩ GND** (5V reading to confirm). Interpretation: the 5V rail itself reads ≈ 3.7 kΩ to GND in-circuit, so "0.9 kΩ to 5V + 4.6 kΩ to GND" = **strapped HIGH via ~1 kΩ** (MS1, MS2). MS3 at 9.9 kΩ to GND looks like a **~10 kΩ pull-down = LOW**. MS3 → 5V re-measured: **0.948 kΩ**, the same ~1 kΩ strap as MS1/MS2 (the 9.9 kΩ to-GND reading is treated as a mis-probe; the low-resistance reading is the reliable one). → **MS1=H, MS2=H, MS3=H = 1/16 microstep** (HR4988 datasheet table). Steps/mm = (motor steps/rev × 16) / (mm per rev), to be calibrated on the machine. |
| Driver /RESET (pin 12) | **PB11** | **22** | active-low | | **owner continuity** | Owner 2026-11-09: **both chips' pin 12 → PB11 (shared reset line).** |
| Driver /SLEEP (pin 14) | no MCU pin | | active-low | | owner 2026-11-09: no MCU pin | to 5V **0.986 kΩ**, to GND 4.6 kΩ → **pulled HIGH via ~1 kΩ = always awake.** Good. |
| Driver VDD (pin 15) | 5V | | | | **owner continuity** | Owner 2026-11-09: tied to 5V. **Logic-level concern:** HR4988 datasheet VIN(1) = 0.7 × VDD = 3.5 V at 5 V, but the GD32 outputs 3.3 V, so out of spec on paper. Owner readings to 5V (2026-11-09): **STEP (16) 64 kΩ** = no pull-up (driven at 3.3 V, marginal vs the 3.5 V spec); **DIR (19) 15 kΩ** (re-measured; the first 0.8 kΩ reading was a mis-probe); **/ENABLE (2) 15 kΩ**, the same as DIR. Because DIR and ENABLE read identically, 15 kΩ is most likely an in-circuit path through the chips, **not a deliberate pull-up**. So the drivers' default (enabled/disabled) while the MCU isn't driving PC14/PC15 is **UNKNOWN**: verify powered, with a scope and motors unplugged. Note PC14/PC15 are likely not 5 V-tolerant: verify in the GD32F303 datasheet; **/RESET (12) OL** = no pull-up, driven only by PB11 (floats during MCU reset). |
| X limit | ? | ? | NO/NC? | | UNKNOWN | |
| Y limit | ? | ? | | | UNKNOWN | |
| Laser PWM (IN) | ? | ? | | | UNKNOWN | must be a timer channel |
| Laser enable / TTL (L) | ? | ? | **state while the MCU is in reset?** | | UNKNOWN | |
| Water protect (WP) | ? | ? | hardware-gated? | | UNKNOWN | |
| Status LED (on-board 0603) | **PB0** | **18** | **active LOW** (other end → 3V3) | | **verified (powered SWD test)** | 2026-11-10: lit while PB0 held LOW, dark while HIGH. PB1/PB2 tested first and do not drive it (an earlier PB1 continuity reading was a mis-probe). Driving PB0 does not disturb the CH341 (86/86 serial replies with the heartbeat running). Original Cloudray behaviour: solid when ready, blinking while engraving. |
| Spare pin for dummy Z step/dir | ? | ? | must be unconnected | | UNKNOWN | |

## Stepper driver details

| Item | X | Y |
|---|---|---|
| Chip marking | HR4988 (photo) | HR4988 (photo) |
| Pin-1 orientation (top-left) | **verified**: pins 3/18 = GND, 22/28 = 24V (owner 2026-11-09) | **verified** (owner 2026-11-09) |
| Microstep strapping | ? | ? |
| Rsense / Vref | ? | ? |
| Motor outputs → connector | owner 2026-11-09: **A+ → 24 (OUT1A), A− → 21 (OUT1B), B+ → 26 (OUT2A), B− → 1 (OUT2B).** Exactly per datasheet. **Measured on the Y axis (left chip ↔ Y connector): X/Y assignment confirmed.** The right chip ↔ X connector **measured too: same mapping** (owner 2026-11-09). | |

## Z axis: virtual (no pins needed)

grblHAL needs at least 3 axes; the HQPI has no Z driver. OpenLaser makes Z
**virtual**: the board map sets `Z_STEP_BIT`/`Z_DIRECTION_BIT` to 0 and the
driver omits Z from its pin table (`OPENLASER_Z_VIRTUAL`), so Z motion never
touches a pin. Verified in the compiled image: the step/dir output maps
contain only PB6/PB8 (step) and PB7/PB9 (dir). The Z limit input reads PA11,
which is verified unconnected.

PB12/PB13 are therefore unused. Owner readings, for the record: PB12 to
EX1/EX2/EX3/LED = 22/24/20/62 kΩ, PB13 = 14/18/14/14 kΩ. These are uniform,
chain-like readings with no direct connection identified. PB13 probably has a
resistor of its own; its function is unknown.

## Status LED (PB0)

Firmware status indicator, **not** a laser-safety indicator: it follows the
firmware's state, not the laser output, and works with the laser and motors
disconnected. Modelled on the original Cloudray firmware (owner: solid when
ready, blinking while engraving).

| Pattern | Meaning |
|---|---|
| Solid on | Powered, ready (on from early init: code is running) |
| Blink, 4 Hz | Job, jog or homing running (bring-up: drivers released) |
| Slow blink, 1 Hz | Feed hold / paused |
| Short flash once a second | Alarm or e-stop |
| Stuck on or off | Firmware not running or hung |

Verified 2026-11-10 (powered, over SWD): PB0 held LOW lights the LED, HIGH
turns it off (`HQPI_STATUS_LED_ON_LEVEL 0`). PB1 and PB2 were tested first and
do not drive it.

**Retracted:** a same-day hypothesis that driving PB0 breaks the CH341 was
wrong. With the heartbeat pulsing PB0, 86/86 serial request/replies succeeded
over 12 s. The serial outage that prompted it was the CH341 stuck after the
power sequence (see docs/flashing.md, power-up order).

Code: `src/openlaser/hqpi_status_led.h`,
`src/openlaser_grbl/hqpi_status_led_grbl.c` (grblHAL `my_plugin_init` hook).

## Driver current reference (HR4988 pin 17, REF)

Current limit = VREF / (8 × Rsense) (HR4988 datasheet). Rsense markings:
Y = "R360" (likely 0.36 Ω), X = "R470" (likely 0.47 Ω).

| Reading (owner 2026-11-09, unpowered) | Value |
|---|---|
| REF → GND | ≈ 9 kΩ |
| REF → 3V3 | ≈ 9 kΩ |
| REF → 5V | ≈ 64 kΩ (leakage-level) |
| Which chip / both chips? | **both chips read the same** (owner) |
| REF → MCU pin | **PA5 (pkg 15) = DAC1_OUT** (owner 2026-11-09), so motor current is set by the MCU's DAC, **shared by both drivers**. Exact series/divider network and REF-A ↔ REF-B continuity: to confirm |
| REF voltage, powered (motors unplugged, laser PSU disconnected) | **Calibrated 2026-11-10 (owner, 24 V bench supply, motor-test image): REF follows PA5 directly.** DAC 0 mV → REF **5 mV**; 1000 mV → **1.0 V**; 3300 mV → **3.3 V**; same on both drivers. So I = DAC / (8 × Rsense): X 0 … **0.88 A**, Y 0 … **1.15 A** (Rsense 0.47 / 0.36 Ω inferred from markings). An earlier reading of ≈1.0 V "with PA5 LOW" is superseded: it was not reproduced (5 mV at DAC 0). |

**Owner info (2026-11-09):** the original Cloudray firmware let the user set motor current
from LightBurn with `$60`, maximum 0.9. So the MCU almost certainly drives REF
(PWM through an RC filter, or the DAC on PA4/PA5), and the 9 kΩ/9 kΩ readings are
a series resistor into an MCU pin seen through its protection diodes. A single `$60`
hints at **one REF signal shared by both drivers** (to confirm: REF chip A ↔ REF chip B).
Note: in grblHAL `$60` is *Restore overrides*, so OpenLaser will use grblHAL's standard
per-axis current settings instead: **`$140` (X) / `$141` (Y)**.

Superseded interpretation: looks like a resistor divider from 3V3 to GND,
roughly equal halves, so VREF ≈ 1.6 V, unless REF also connects to an MCU pin.
If it's a fixed divider, current is set in hardware only.

## Limit-pin conflict (RESOLVED 2026-11-09)

LX/LY first appeared to reach PB14/PB15 at ~22 kΩ. They actually connect to
**PA4/PA3 at 0.9 kΩ**. A pull-up-chain artefact can never read below the
10 kΩ pull-up, so 0.9 kΩ is the real connection. Lesson: always confirm a
"connection" that reads near the pull-up value with a crossed measurement.
Consequence: **PA4 (DAC0) isn't free**, so independent per-axis current via a
second DAC isn't possible.
