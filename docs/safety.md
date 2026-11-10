# Safety

Laser safety comes first. Software alone is **never** sufficient emergency
protection.

## Bench rules (all milestones until laser validation)

1. The laser PSU's fire/enable input is **electrically disconnected** while
   OpenLaser development firmware runs. Use a logic analyzer or scope on the
   output pins instead.
2. Disconnect the motors until step/dir timing has been verified on a logic
   analyzer.
3. Never run `unlock`, `mass_erase`, option-byte writes or
   read-protection changes. Never try to recover the Cloudray firmware.
4. Every flash operation needs explicit owner approval. Upload is disabled
   in `platformio.ini`.

## HQPI finding: laser outputs float during reset (2026-11-09)

PA1 → LO and PA8 → PWM go through a TI SN74LVC2G17 buffer. The owner
measured **no pull-down to GND and no pull-up to 3V3 on either MCU pin**:
the inputs are completely unbiased. GD32 pins are floating inputs during reset and until firmware
configures them. A floating CMOS input gives an **undefined** buffer output,
so LO and PWM are undefined:

- during power-up and reset;
- with a blank chip (the board's current state);
- if the firmware hangs before configuring them.

Mitigations, from strongest to weakest:

1. **Hardware (recommended):** add a resistor (~10 kΩ) on each buffer input
   to hold the *inactive* level.
   - PWM (PA8): pull-down to GND, so idle = 0 % power.
   - LO (PA1): the direction depends on the laser PSU's L polarity. On most
     K40-style PSUs, L fires when LOW, so LO needs a **pull-up** to hold it
     high (= off). A pull-down there would hold the laser **on**.
   - **Confirm the PSU polarity before fitting anything.**
2. **Firmware:** drive PA1/PA8 to their inactive levels as the very first
   instructions in `Reset_Handler`, before clock setup or `.data/.bss` init.
   This shrinks the window to microseconds but can't cover reset itself or
   a blank chip.
3. **Machine side:** keep the PSU's own laser-enable switch, water-protect
   and interlock in the chain, and keep the PSU disconnected while
   developing.

### Laser PSU: Cloudray MYJG-60W, 110V/220V (owner, 2026-11-09)

Source: the manufacturer's Chinese-language manual for the 60 W unit
(济南振宇电子 / Jinan Zhenyu Electronics, "60W 激光电源说明书"), supplied by
the owner as a local PDF. It isn't copied into the repo. Terminal strip,
in order: **FG · AC · AC · H · L · P · G · IN · 5V**.

| Terminal | Manual definition (translated) | For OpenLaser |
|---|---|---|
| H | Laser fire control, **active HIGH** | if LO is wired here: off = LO low |
| L | Laser fire control, **active LOW** | if LO is wired here: off = LO high |
| P | Water-protect switch, active when grounded | interlock; keep it in the chain |
| G | Signal ground | common with HQPI GND |
| IN | Laser power control, 0–5 V analog; PWM also accepted | HQPI PWM → IN; 0 V = no power |
| 5V | 5 V output | |
| Levels | High ≥ 3 V, low ≤ 0.8 V (troubleshooting table: TL must be ≤ 0.3 V to fire) | buffer outputs 0 / 5 V: fine |

The manual's troubleshooting table also lists "laser always on" when TL is
held at 0 V. A floating or low LO on the L terminal is exactly that failure.

PWM frequency isn't specified in this manual. The MYJG-40 manual asks for
≥ 20 kHz. Use ≥ 20 kHz until shown otherwise.

**CONFIRMED (owner, 2026-11-09): the PSU's yellow L wire goes to HQPI LO.**
LO is therefore **active-LOW**:

| LO level | Laser |
|---|---|
| High (5 V from part 8; PA1 high) | **OFF** |
| Low (0 V; PA1 low) | **FIRES** |
| Floating PA1 (reset, blank chip) | **UNDEFINED, may fire** |

Required before the PSU is ever reconnected:

1. **Hardware:** fit a ~10 kΩ **pull-up from PA1 to 3.3 V** (part 8
   top-right leg → SWD header 3V3), and a ~10 kΩ **pull-down from PA8 to
   GND** (part 8 bottom-right → middle-right leg). Never pull PA1 to 5 V:
   it isn't 5 V-tolerant.
2. **Firmware:** drive PA1 **high** and PA8 **low** as the first
   instructions in `Reset_Handler`. In grblHAL, the laser enable output must
   be configured **active-low** (spindle-enable invert), so "M5 / idle"
   means PA1 high.
3. **Verify** with a scope or logic analyzer on LO and PWM, PSU
   disconnected: through power-up, reset button, a blank chip and a
   firmware hang, LO must never go low.

## Firmware requirements and current status

| Requirement | Status |
|---|---|
| Laser OFF at power-up / during MCU init | **Implemented:** `SystemInit()` first calls `openlaser_early_init()`, which drives PA1 HIGH (LO off), PA8 LOW, both /ENABLEs HIGH, PB11 LOW and STEP/DIR LOW, before clock setup. This runs a few tens of µs after reset; the window before that needs the external resistors. grblHAL: laser enable inverted by default (`DEFAULT_INVERT_SPINDLE_ENABLE_PIN On`). |
| Reset disables laser | GPIOs float during reset. **PA8 (PWM): factory pull-down present** (verified powered 2026-11-10: PA8 stays LOW against the MCU's ~40 kΩ internal pull-up, so ≤ ~15 kΩ to GND): PWM is held at 0 = zero power. **PA1 (LO): no pull** (follows both internal pulls): LO floats. **Needs one resistor: 10 kΩ PA1→3V3.** The `hqpi_v1_4` build refuses to compile until `HQPI_LASER_PULLS_FITTED=1`. Residual risk without it: LO may float active while PWM = 0; the MYJG manual implies zero output at IN = 0 V, unverified on this PSU. |
| Watchdog reset → laser off | `bringup`: FWDGT about 1 s. grblHAL driver: **no watchdog yet** (defect D4). |
| Communication loss | grblHAL finishes the buffered motion and then idles. M3/M4 power only applies during motion in laser mode (`$32=1`). Still TODO: a USB-disconnect → feed-hold/reset policy. |
| Invalid G-code never fires the laser | Handled by the grblHAL parser (error → line rejected). To be tested. |
| Fault → safe state | **D1 fixed:** limit interrupts on EXTI 5–15 used to hang the MCU in `Default_Handler` with outputs frozen. Still TODO: a HardFault handler that forces laser pins OFF before resetting. |
| Laser off during homing / config / diagnostics | grblHAL disables the spindle/laser during homing and `$` settings writes. To be verified on the scope. |

## Finding: LO held active by grblHAL's factory default (2026-11-10)

**What happened.** On the first grblHAL bench build, `$16` (spindle signals
invert) read 0 and an SWD read showed **PA1 = LOW, i.e. LO at the "laser
enabled" level while the machine was idle** (PWM was 0; no laser PSU was
connected). Cause: the board's `DEFAULT_INVERT_SPINDLE_ENABLE_PIN` (and the
other `DEFAULT_*` values) were defined in `board_config.h`, which only the
driver includes; grblHAL's core settings code never saw them and used its own
factory defaults.

**Fixes.**
1. Live board: `$16=1`, PA1 verified HIGH (laser off) over SWD.
2. Factory defaults moved to global build flags in `platformio.ini`
   ([hqpi] section), so the core uses them.
3. Runtime guard (`src/openlaser_grbl/openlaser_plugins.c`), wrapped in front
   of the driver's settings handler: if `$16` bit 0 is ever cleared (settings
   reset, `$RST`, `$16=0`), the bit is set again **before** the driver applies
   the settings, then saved, and a warning is printed. A first version ran
   after the driver: the setting was restored but PA1 stayed LOW. Fixed and
   re-tested.

**Verified on the bench (2026-11-10, image `d6fc4da4…`):** after `$RST=$`,
`$$` shows `$16=1`, `$32=1`, `$33=20000`, `$5=7` and PA1 reads HIGH; after
`$16=0` the firmware answers with the warning, `$16` reads back 1 and PA1
stays HIGH (GPIOA_OCTL 0xA81A).

**Lesson.** Verify every safety-relevant setting on the running firmware
(`$$` plus an SWD/meter check of the pin), not just in the source.

## Watchdog and crash handler (grblHAL build, 2026-11-10)

- **Crash handler** (`src/openlaser/hqpi_fault.c`): NMI, HardFault,
  MemManage, BusFault and UsageFault all call `openlaser_fault_safe()`, which
  writes the GPIO registers directly: LO HIGH (laser off), PA8 taken off the
  timer and driven LOW, shared /ENABLE HIGH, /RESET LOW, STEP/DIR LOW. It
  keeps re-asserting the laser-off levels and waits for the watchdog. Used by
  the grblHAL build (driver's gd32f30x_it.c) and the bring-up image
  (`-D OPENLASER_FAULT_HANDLERS`). Before this, a crash left every pin where
  it was (the first grblHAL boot hung in a plain `while(1)` HardFault loop).
- **Watchdog** (`src/openlaser_grbl/hqpi_watchdog.c`): FWDGT ~1 s (IRC40K,
  ~0.6-1.3 s with tolerance), fed only from grblHAL's foreground hooks
  (on_execute_realtime / on_execute_delay), never from interrupts. A hung
  main loop or a crash ends in a reset; early init makes the outputs safe;
  the firmware reports the recovery once at startup. Frozen while halted by
  the debugger.
- Residual window: during the reset itself PA1 floats until early init runs
  (microseconds), which the PA1 10 kΩ pull-up closes; PA8 already has a
  factory pull-down.
- Bench builds: `$OLTEST=HANG` / `$OLTEST=FAULT` exercise both paths.

**Verified on the bench (2026-11-10, image `dc0b3b5c…`, hqpi_v1_4_bench):**

| Test | Result |
|---|---|
| Idle 12 s of continuous `?` polling + jogs | no resets |
| `$OLTEST=HANG` (main loop frozen, ISRs running) | reset after ~1.06 s; startup reports "recovered from a WATCHDOG reset"; Idle; PA1 HIGH |
| `$OLTEST=FAULT` (NULL function call) | reset after ~1.08 s; same report; Idle; PA1 HIGH |
| FAULT, CPU halted over SWD inside the handler | exception 3 (HardFault), PC in `openlaser_fault_safe`; PA1 HIGH; PA8 switched from timer AF to output, LOW; PC15 HIGH (drivers disabled); PB11 LOW (reset); STEP/DIR LOW |

## Early reset handler: laser pins safe within microseconds (2026-11-10)

The framework's `Reset_Handler` copies `.data` and zeroes `.bss` at the 8 MHz
reset clock before `SystemInit()`, where `openlaser_early_init()` was called.
With this firmware's RAM size (640 + 2770 words) PA1 (LO) floated for
**~2.7 ms** after every reset, longer than the PSU's <= 1 ms response. Resets
can happen with the machine running and the laser armed (watchdog recovery,
24 V brown-out).

`src/openlaser/hqpi_reset.S` overrides the weak framework handler and calls
`openlaser_early_init()` **first**, then the unchanged RAM setup.
`openlaser_early_init()` is verified in the image to use no FPU instructions,
no RAM variables and no calls (83 straight-line instructions).

**Measured over SWD** (reset, halt, single-step; bench image `3eb670c7…`):
GPIOA all floating inputs at the first instruction; **PA1 driven HIGH (laser
off) after 18 instructions (~2-3 µs)**; PA8 LOW and PA5 LOW within the next
60. The ~1000x shorter window is far below the PSU's response time. The PA1
10 kΩ pull-up remains the only cover for power-up with a blank or halted chip.
