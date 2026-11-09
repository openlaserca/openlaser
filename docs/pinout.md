# HQPI V1.4 Pin Map — Verification Record

**Status: NOTHING VERIFIED.** Do not copy pins from the V1.3 board, from other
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
| SWDIO | PA13 | 34 | datasheet | TODO: confirm it reaches the SWD header |
| SWCLK | PA14 | 37 | datasheet | TODO |
| NRST | — | 7 | datasheet | TODO |
| BOOT0 | — | 44 | datasheet | TODO: strapping (resistor to GND?) |
| USB DM | PA11 | 32 | datasheet | TODO |
| USB DP | PA12 | 33 | datasheet | TODO: D+ pull-up fixed or GPIO-switched? |
| HXTAL in/out | PD0/PD1 | 5/6 | datasheet | TODO: crystal frequency |

## Board functions (all UNKNOWN)

| Function | Port | Pkg pin | Polarity / idle state | Buffer / pulls | Status | Evidence |
|---|---|---|---|---|---|---|
| X STEP | ? | ? | | | UNKNOWN | |
| X DIR | ? | ? | | | UNKNOWN | |
| X /ENABLE | ? | ? | active-low (A4988) | | UNKNOWN | |
| Y STEP | ? | ? | | | UNKNOWN | |
| Y DIR | ? | ? | | | UNKNOWN | |
| Y /ENABLE | ? | ? | | | UNKNOWN | |
| Driver MS1/2/3 | strap or GPIO? | | | | UNKNOWN | |
| X limit | ? | ? | NO/NC? | | UNKNOWN | |
| Y limit | ? | ? | | | UNKNOWN | |
| Laser PWM (IN) | ? | ? | | | UNKNOWN | must be a timer channel |
| Laser enable / TTL (L) | ? | ? | **state while the MCU is in reset?** | | UNKNOWN | |
| Water protect (WP) | ? | ? | hardware-gated? | | UNKNOWN | |
| LED(s) | ? | ? | | | UNKNOWN | |
| Spare pin for dummy Z step/dir | ? | ? | must be unconnected | | UNKNOWN | |

## Stepper driver details

| Item | X | Y |
|---|---|---|
| Chip marking | ? | ? |
| Microstep strapping | ? | ? |
| Rsense / Vref | ? | ? |
