# Building, Flashing and Debugging

## Build (reproducible)

Requirements: VS Code with the PlatformIO extension, or PlatformIO Core
6.1.x, plus Git.

```bash
git clone --recurse-submodules <repo-url> OpenLaser
```

```bash
pio run
```

`pio run` builds the default environments `bringup`, `grblhal_generic` and
`hqpi_v1_4_compiletest`.
Everything is pinned in `platformio.ini`:

- the platform-gd32 commit;
- the GD32 SPL package commit;
- GCC 9.2.1;
- the grblHAL core submodule commit.

Reference build (2026-11-09). The earlier `bringup`/`grblhal_generic` builds were
bit-identical across clean rebuilds; re-check after changes with a clean `pio run`:

| Env | Flash | RAM | firmware.bin SHA-256 |
|---|---|---|---|
| bringup | 4,020 B | 1,584 B | `f5cc88ef8a43307de963deab35cca544962ebd12ba2de57a95d5714a14e2eb67` |
| grblhal_generic | 173,980 B | 19,100 B | `2dd39eabc2b588b621d1d0881ffc3c41fb9c1768ce4d875a6cf1b30e40982647` |
| hqpi_v1_4_compiletest | 165,276 B | 15,100 B | `6e3a321d2094c6ad7a2efbe151c3c9a36f9e4a028c4e73d3efdb50ef339f1b8a` |

(Sizes: flash = text + data, RAM = data + bss.)

`env:hqpi_v1_4` fails on purpose with `#error` until `HQPI_LASER_PULLS_FITTED`
is set (see `boards/hqpi_v1_4/board_config.h`).

**Paths with spaces:** platform-gd32 writes `firmware.lst` with unquoted
paths. `tools/pio_fix_lst_quoting.py` fixes this. Without it, the build fails
and leaves a stray empty file at the first space in the path.

## Flashing — NOT YET APPROVED

Upload is disabled in every environment. **Do not flash
`grblhal_generic` to the HQPI.** Its generic pin map drives arbitrary pins,
any of which could be the laser.

### Commands that must never be run

These all erase, unlock or change option bytes:

- OpenOCD: `stm32f1x unlock`, `stm32f1x mass_erase`, `stm32f1x options_write`, `flash protect`
- ST-Link utility / STM32CubeProgrammer: "Read Out Protection" changes, "Full chip erase", option-byte edits
- FlyMcu or the serial bootloader "clear" / option operations

### First safe contact (proposed, needs approval)

1. Wire ST-Link to SWDIO (PA13), SWCLK (PA14), GND and NRST. Use the
   board's own 3.3 V as reference; don't power the board from the ST-Link
   unless the circuit has been checked. Keep the laser disconnected and the
   motors unplugged. The board's 24 V comes from the laser PSU, so **do not
   power the laser PSU for flashing**: USB does not power the MCU (3.3 V
   reads 0 V on USB alone, owner 2026-11-10), so use a separate bench 24 V
   supply on the board's 24V/GND pins, with LO left unconnected.
2. **Read-only** probe of the chip ID:

   ```bash
   openocd -f interface/stlink.cfg -c "set CPUTAPID 0x2ba01477" -f target/stm32f1x.cfg -c "init; reset halt; mdw 0xE0042000; mdh 0x1FFFF7E0; shutdown"
   ```

   - `0xE0042000` is `DBG_ID`.
   - `0x1FFFF7E0` holds the flash size in KB; expect `0x0100` = 256.

3. Only after approval, write `bringup` (a write to the erased flash, no
   option bytes):

   ```bash
   openocd -f interface/stlink.cfg -c "set CPUTAPID 0x2ba01477" -f target/stm32f1x.cfg -c "program .pio/build/bringup/firmware.elf verify reset exit"
   ```

   Caveat: OpenOCD's `stm32f1x` driver against GD32F303 is still **to be
   validated**. Alternatives are GigaDevice GD-Link with "GD32 All-In-One
   Programmer", or a J-Link with device `GD32F303CC`.

## Using `bringup` (HQPI V1.4)

Open the CH341 serial port at **115200 8N1**: LightBurn's console or any
terminal works. On reset the image prints:

- version, `DBG_ID`, flash/SRAM size, unique ID;
- `CK_SYS` (expect 120000000 Hz, from the internal oscillator) and APB1/APB2;
- the reset cause (power-on, pin, watchdog, software);
- a **safe-pin readback** for PA1 (LO), PA8 (PWM), PC14/PC15 (enables) and
  PB11 (driver reset), each marked `ok` or `FAULT`;
- the LX/LY limit input levels.

Type `?` to repeat the report. A heartbeat line appears every 5 s.
The on-board status LED (PB0) is solid while the image runs and idles, and
blinks while the drivers are released, so it also shows "alive" without a
serial terminal.

The image never changes a laser or motor pin after early init. Still, the
laser PSU stays disconnected until the safety resistors are fitted and
verified (docs/safety.md).

## First SWD contact (2026-11-10, read-only)

Setup: board powered only from the ST-Link's 3.3 V output (24 V off, laser
PSU unplugged, motors disconnected). Tool: OpenOCD v0.11.0-esp32-20220706
(PlatformIO `tool-openocd-esp32`), `interface/stlink.cfg`, `hla_swd`,
`CPUTAPID 0x2ba01477`, `target/stm32f1x.cfg`, `reset_config none`. Commands:
`init; halt; mdw/mdh ...; resume; shutdown` (no reset, no writes).

| Item | Read | Meaning |
|---|---|---|
| Adapter | STLINK V2J29S7, 0483:3748 | ST-Link/V2 (USB-stick type), WinUSB driver (Zadig) |
| Target voltage | 3.17 V | |
| Core | Cortex-M4 r0p1 | GD32F303 |
| DBG_ID | 0x21040414 | high-density device ID |
| Flash / SRAM | 0x0100 / 0x0030 | 256 KB / 48 KB, as expected |
| FMC_OBSTAT | 0x03FFFFFC | SPC (read protection) = 0 |
| Option bytes | 0x00FF5AA5 ... | RDP = 0xA5 = **unprotected**, no write protection |
| Flash 0x08000000 | 2000C000 08000B8D 0801A635 ... | **valid firmware present** (vector table) |
| Flash end | FFFFFFFF x4 | last bytes erased |

**The chip is not blank**, contrary to the earlier report. A backup was taken
(read twice, identical; `firmware-backup/2026-11-10_hqpi_onchip/`, git-ignored,
flash SHA-256 `b39c903c...0add1`). The image is a **generic DimDimKo grblHAL
build (`GENERICGD32F303CC`, USB CDC)**, not Cloudray stock. Its generic pin map
was never meant for the HQPI, so do not power the machine's laser PSU with it
on the chip.

## First flash: `bringup` (2026-11-10, owner-approved)

Same setup as above (3.3 V from the ST-Link only). Image: clean `bringup`
build, firmware.bin SHA-256
`c9f9de18363df7d6937fcd9decc19915b960116f0de0276f3000653fd5340a0e` (3,848 B).

```
openocd -f interface/stlink.cfg -c "transport select hla_swd" -c "set CPUTAPID 0x2ba01477" \
  -c "reset_config none" -f target/stm32f1x.cfg \
  -c "init; halt; flash probe 0; program firmware.elf verify; reset run; shutdown"
```

Result: `Verified OK`. OpenOCD erased only pages 0-1 (0x08000000-0x080017FF).
The rest of the old image and its settings page at 0x0803F000 are still in
flash, unused. Warning seen: "STM32 flash size failed, probe inaccurate -
assuming 512k": harmless here, but **pass the size explicitly for larger
images** (e.g. `flash bank` with 0x40000), so nothing is ever written past
256 KB.

Live readback over SWD (no halt), all as designed:

| Check | Read | Verdict |
|---|---|---|
| uptime_ms over a 2 s sleep | 17797 -> 19811 (+2014) | SysTick 1 kHz: clock correct |
| SystemCoreClock | 120000000 | ok |
| RCU_CTL / CFG0 | PLL on + stable; SCS = PLL; APB1 /2 | 120 MHz from IRC8M |
| USART0 BAUD | 0x412 (120 MHz / 1042 = 115 163 baud) | 115200, TX/RX enabled |
| PA1 laser LO | output, HIGH | laser off |
| PA8 laser PWM | output, LOW | zero power |
| PA5 VREF | output, LOW | zero motor current |
| PB6-PB9 step/dir | outputs, LOW | ok |
| PB11 driver /RESET | output, LOW | drivers held in reset |
| PC14/PC15 /ENABLE | outputs, HIGH | drivers disabled |
| PB1 status LED | output (heartbeat) | ok |
| PA3/PA4 limits | inputs, HIGH | idle (pull-ups) |
| Reset flags | pin + power-on + software | no watchdog reset |

### Serial link verified (2026-11-10)

Power: separate 24 V bench supply on the 24V/GND pins (LO open, laser PSU
unplugged, motors unplugged); ST-Link 3.3 V wire removed. **The CH341 only
enumerates with the board's 5 V rail powered (24 V input): USB alone does not
power it.** It appears as `USB-SERIAL CH341` (VID 1A86, PID 5523), COM5 on the
owner's PC. Report received at 115200 after `?`:

```
=== OpenLaser bring-up 0.0.1-dev (HQPI V1.4) ===
MCU DBG_ID   0x21040414
Flash / SRAM 256 KB / 48 KB
CK_SYS       120000000 Hz (IRC8M x PLL)
APB1 / APB2  60000000 / 120000000 Hz
Reset flags  0x0C000000 POWER-ON PIN
  PA1  laser LO   HIGH  ok     PA8  laser PWM  LOW   ok
  PC15 X /ENABLE  HIGH  ok     PC14 Y /ENABLE  HIGH  ok
  PB11 drv /RESET LOW   ok
  PA4 LX HIGH (idle)           PA3 LY HIGH (idle)
ok uptime_s=205
```

Open issue: the status LED stays dark although PB1 pulses LOW ~100 ms every
2 s (sampled over SWD). Not a 5 V supply problem (still dark on 24 V).
Follow-up test: PB1 held LOW 8 s, then HIGH 8 s (firmware halted, OCTL read
back 0x10 / 0x12): the LED never lit. See docs/pinout.md "Status LED".
Second test: PB2 driven LOW 10 s, then HIGH 10 s (OCTL 0x12 / 0x16, CTL0
restored to 0x22484424 afterwards): the LED never lit either. As an input
PB2 read LOW (ISTAT 0x143B), consistent with a BOOT1 pull-down. Next: LED
diode test and re-trace (unpowered), no further blind pin driving.
Third test: PB0 first probed with the internal pull-up / pull-down (followed
both: not hard-wired), then driven LOW 10 s / HIGH 10 s: **the LED lit while
PB0 was LOW**. Status LED = PB0, active low. The first `bringup` image (which
pulses PB1) predates this; reflash to get the LED heartbeat.

### Second flash: `bringup` with the PB0 LED (2026-11-10, owner-approved)

Image SHA-256 `73d22fd631ca54e75e4d2555f91362e68cd280dc266b63764a4cfad02be42d20`.
Flashed with `-c "set FLASH_SIZE 0x40000"` before `target/stm32f1x.cfg`
(OpenOCD then reports `flash size = 256kbytes`; use this for every flash).
`Verified OK`; only pages 0-1 erased. After `reset run` + 3 s: uptime 2955 ms
(fresh boot), GPIOB CTL0 = 0x22484442 (PB0 output, PB1 back to input).
Owner confirmed visually: the LED flashes briefly every 2 s. **Bring-up milestone
passed on real hardware**: flash, clock, serial, safe pins and status LED.

### Serial outage and power-up order (2026-11-10)

After the second and third flashes the CH341 failed to enumerate, dropped off
USB, or passed no data. It was first blamed on PB0 (the LED pin), but that was
**retracted**: with the LED heartbeat pulsing PB0, 86/86 serial replies
succeeded. The cause was the CH341 left stuck by the power sequence (24 V off
while USB stayed plugged in and the MCU ran from the ST-Link's 3.3 V); a USB
replug with 24 V already on cleared it.

Power rules for bench work:

1. **Power up:** 24 V first, then plug in USB. The CH341 runs from the board's
   5 V rail, which only the 24 V input feeds.
2. **Power down:** unplug USB first, then switch off 24 V.
3. Connect the ST-Link's 3.3 V wire only with 24 V off, for flashing. If the
   MCU runs from the ST-Link while 5 V is off, PA9 back-feeds the unpowered
   CH341; replug USB after 24 V is restored.

### VREF calibration (2026-11-10, motor-test image, no motor)

| DAC (`vref`) | REF, HR4988 pin 17 |
|---|---|
| 0 mV | 5 mV |
| 1000 mV | 1.0 V |
| 3300 mV | 3.3 V |

REF follows PA5 directly, on both drivers.

### First motor test: X axis (2026-11-10)

Image: motor-test `bringup`, SHA-256
`fd04fcbb33f4c7368ca827973448b2cd32362d4c9ae56c35bc657b7d8642313b`
(LED on PB0 restored). Test motor on the X connector, shaft free, 24 V bench
supply, laser PSU unplugged.

| Step | Command | Result |
|---|---|---|
| Current | `vref 1130` | REF ≈ 1.13 V → X ≈ 0.30 A |
| Release + enable | `drv on`, `en x` | holding torque; LED blinking |
| 3200 steps @ 800 Hz | `move x 3200 800` | smooth **half** turn (4.2 s), twice |
| 6400 steps @ 1600 Hz | `move x 6400 1600` | **exactly one turn** |
| Reverse | `move x -6400 1600` | one turn back, onto the mark |
| Safe | `off` | disabled, reset, VREF 0 |

Findings:

- **6400 steps/rev** on X: 1/16 microstepping (strapped) × 400 full steps, i.e.
  the test motor is a **0.9° motor** (to confirm from its label).
- STEP, DIR, /ENABLE and /RESET work from the MCU's 3.3 V outputs at these
  rates, despite the HR4988's 0.7 × VDD (3.5 V) input spec on paper. Higher
  step rates still to be tested (scope).
- DIR polarity: positive steps = DIR LOW. Which way that moves the machine is
  set later with `$3`.

### Y axis test and shared enable (2026-11-10)

Test motor moved to the Y connector, `vref 1130` (Y ≈ 0.39 A).

- `en y` (PC14 LOW, PC15 HIGH): **no holding torque**; Y driver pin 2 read 3.3 V.
- `en x` (PC15 LOW, PC14 HIGH): **Y holds**. So Y's /ENABLE is on PC15.
- With PC15 LOW: `move y 6400 1600` = one turn, `move y -6400 1600` = one
  turn back. Y step (PB8), dir (PB9) and current confirmed.

Conclusion: **one shared /ENABLE (PC15) for both drivers**; PC14's function
is unknown and it is no longer driven. Code updated: `HQPI_DRV_EN` in
hqpi_pins.h, `STEPPERS_ENABLE_PORT/PIN` in board_map.h (grblHAL's shared-enable
mode; the compiled driver writes only GPIOC bit 15), bring-up `en` / `dis`.

### Limit inputs (2026-11-10, bench jumper test)

| Condition | PA4 LX | PA3 LY |
|---|---|---|
| Nothing connected | HIGH (idle) | HIGH (idle) |
| LX jumpered to GND | **LOW (active)** | HIGH |
| LY jumpered to GND | HIGH | **LOW (active)** |

Both inputs verified: correct pins, no cross-talk, idle HIGH / active LOW
(grblHAL `$5` will need the limit inversion set accordingly once the real
switches' type is known). Idle LX pin voltage: 3.7 V to GND (see docs/pinout.md: pull-up likely to 5 V,
clamped by the MCU pin's protection diode).

### Laser-signal bench tests (bring-up commands, added 2026-11-10)

**Laser PSU unplugged from mains AND from the board for all of these.** The
commands drive the laser control lines; they exist only to measure the
board's outputs with a meter.

| Command | Effect | Measure (DC V to GND) | Expected |
|---|---|---|---|
| `pwm 0` | PA8 plain LOW | PWM pin, left 3-pin connector | ≈ 0 V |
| `pwm 50` | 20 kHz, 50 % | PWM pin | ≈ 2.5 V average; ≈ 20 kHz on a Hz range |
| `pwm 100` | constant HIGH | PWM pin | ≈ 5 V |
| (idle) | LO HIGH | LO pin, top-left 4-pin connector | ≈ 5 V (laser off) |
| `lo test` | LO LOW for 3 s, then HIGH | LO pin | ≈ 0 V for 3 s, then ≈ 5 V |
| `hang` | stops feeding the watchdog | serial report after reset | reset within ~1 s, "WATCHDOG" in reset flags, all pins safe |

Guards: `lo test` refuses unless PWM is 0; `pwm` refuses while LO is on;
`off` returns PWM to 0 and LO HIGH; any reset returns everything to the
early-init safe state.

#### Results (2026-11-10, bench supply, no laser PSU connected)

Image SHA-256 `c799ea8f1eab834e7f7969d56548568ba41bdbf5477e8e98bac126f23baf1097`.

| Test | Measured / observed | Verdict |
|---|---|---|
| LO idle | ≈ 5 V | laser-off level ✔ |
| `pwm 50` | PWM pin ≈ 2.5 V average | 20 kHz 0-5 V PWM through the 5 V buffer ✔ |
| `pwm 100` | ≈ 5 V | ✔ |
| `lo test` with PWM 100 % | refused ("set 'pwm 0' first") | guard ✔ |
| `pwm 0` | ≈ 0 V | ✔ |
| `lo test` (run twice) | LO ≈ 0 V for 3 s, then ≈ 5 V | LO path (PA1 → buffer → LO) ✔, active low confirmed |
| `hang` | reset within ~1 s; reset flags `0x20000000 WATCHDOG`; LO HIGH, PWM LOW, /ENABLE HIGH, /RESET LOW, VREF 0 | watchdog recovery to the safe state ✔ |

Both laser control signals and the buffer are confirmed. The SN74LVC2G17
outputs swing the full 0-5 V the PSU inputs need (high ≥ 3 V, low ≤ 0.8 V).
Not covered here (needs the resistors fitted): LO/PWM levels while the MCU is
held in reset.

### Factory pulls on the laser inputs (2026-11-10, powered SWD test)

MCU halted; each pin switched to input with the MCU's internal pull (≈ 40 kΩ),
level read from GPIOA_ISTAT; both restored to laser-off afterwards.

| Pin | Internal pull-down | Internal pull-up | Floating | Conclusion |
|---|---|---|---|---|
| PA1 (LO) | LOW | HIGH | - | **no external pull**: LO floats during reset |
| PA8 (PWM) | LOW | **LOW** | LOW | **external pull-down present** (≤ ~15 kΩ): PWM held at 0 |

So only one safety resistor is needed: 10 kΩ PA1 → 3V3 (buffer part 8,
top-right leg, to SWD header pin 3).

## grblHAL bench build (`hqpi_v1_4_bench`, 2026-11-10)

Real grblHAL firmware for bench testing with **no laser PSU connected**. It
skips the LO-resistor gate and says so: board name "Cloudray HQPI V1.4 BENCH
(no laser PSU!)", a warning at startup, and `[OPENLASER:BENCH BUILD ...]` in `$I`.

Included since the bring-up image:

- **Step timer fixes** (driver.c): `hal.f_step_timer` now = 2 x CK_APB1 = 120 MHz
  (was 60 MHz: every step rate would have been 2x too fast); periods longer
  than 65535 ticks are split into equal 16-bit chunks (TIMER1 is 16-bit on the
  GD32F303), so slow moves are timed correctly.
- **Motor current** (`src/openlaser_grbl/hqpi_motor_current.c`): `$140` (X) and
  `$141` (Y) in mA set the shared REF on PA5. The lower requested REF wins so no
  motor exceeds its setting; `$I` reports REF and each axis's real current.
  Limits: X 877 mA, Y 1145 mA. Default 500 mA both.
- **Settings storage**: last flash page 0x0803F800 (erased; the old image's
  settings page 0x0803F000 is not used), so first boot loads defaults.

Not yet in this build: a watchdog and a HardFault handler that forces the
laser off (bench: no laser connected).

First configuration for the bench test motor (0.9°, 1/16, GT2 20 T):
`$100=160`, `$101=160`, `$110=6000`, `$111=6000` (100 mm/s to start),
`$120=1000`, `$121=1000`, `$140=500`, `$141=500`.

### grblHAL bench build on the board (2026-11-10)

Image `d6fc4da4258cc670b0eff4e4ddbc571c86bd6285a114a97ef36f71729cea2d6c`
(hqpi_v1_4_bench). Earlier attempts and fixes, in order:

1. First flash hard-faulted at startup: `hal.coolant.set_state` was NULL
   (coolant disabled, but the core calls it unconditionally). Fixed with
   no-op coolant stubs; probe and control hooks checked (G38 is refused
   cleanly without a probe; control get_state is always registered).
2. Factory defaults were ignored by the core (LO left active): see
   docs/safety.md. Fixed with global build flags and the LO polarity guard.

Results:

| Check | Result |
|---|---|
| `$I` | `[BOARD:Cloudray HQPI V1.4 BENCH (no laser PSU!)]`, `[OPENLASER:REF=...]`, bench warning |
| `$RST=$` defaults | `$5=7`, `$16=1`, `$32=1`, `$33=20000` from the firmware |
| `$16=0` guard | forced back to 1 with a warning; PA1 stays HIGH |
| Jog Y +10 mm @ 600 mm/min, 160 steps/mm | **exactly a quarter turn** of the 0.9° test motor (owner): step-clock fix confirmed (the old bug would give a half turn) |
| Jog Y -10 mm | back to -10.000, ~1 s |
| Motor current | `$140=$141=500`: REF 1440 mV, X 382 mA, Y 500 mA (lower REF wins) |

## Raster stutter investigation (2026-11-10)

Symptom: in the machine, raster engraving paused mid-line ("thinking"), with
deeper burns at the pauses. Test file: LightBurn raster, 500 mm/s, 20 %,
0.1 mm line interval, 12.5 mm overscan, constant power (M3).

Findings (bench, streamed with status logged every ~20 ms):

1. **Not the serial link.** At 921600 (and even at 115200) the planner and RX
   buffer stayed full; the file needs only ~1.8 KB/s on average.
2. **Cause: grblHAL forces a full buffer sync for zero-step moves in M3 laser
   mode** (`motion_control.c`). LightBurn emits sub-step moves such as
   `X-0.006 S0` (one step = 1/78 mm); the file had 93. Each one drained the
   planner, the head stopped, and constant power kept the laser on.
3. Fixes: LightBurn M4 ("Constant Power Mode" off) avoids the sync (owner
   confirmed on the stock board too); for M3, core patch
   `patches/grbl-0001-m3-zero-step-nosync.patch` (THIRD_PARTY.md).

| Same 25 000 lines | Planner-empty stops | Laser-on stalled samples | Slowest line |
|---|---|---|---|
| M3, unpatched | 16 | 36 | 0.866 s |
| M4, unpatched | 1 | 0 | 0.662 s |
| M3, patched | 2 (start/end) | 0 | 0.653 s |

Also found: line ends are engraved below full speed (~23 200 mm/min) because
the 12.5 mm overscan is shorter than the braking distance at 500 mm/s and
6000 mm/s² (21 mm). Use ~22 mm overscan or more acceleration.

### Serial reply integrity

- A real TX race in the driver (head published before the character) was
  fixed with barriers (THIRD_PARTY.md), but did not change the loss below.
- Measured with firmware byte counters (`ol_tx_*`, `ol_rx_*` in serial.c, read
  over SWD): **PC -> board: 310 000 bytes sent, 310 000 received, 0 UART
  errors** (G-code arrives intact). **Board -> PC: every byte is transmitted by
  the MCU, but ~1 in 10 000 is lost before the PC** (CH341 / USB / Windows
  driver side), at 921600 and at exactly matched 1 000 000 baud alike. Effect:
  an occasional lost `ok` or status character; LightBurn tolerates it.

## Real firmware: `hqpi_v1_4` (2026-11-10)

The LO-resistor gate was relaxed from `#error` to a warning (owner decision)
after the early reset handler cut the post-reset float of PA1 to ~3 µs.
Without the resistor the build warns and `$I` shows
`[OPENLASER:LO pull-up (10k PA1-3V3) not fitted ...]`. Set
`HQPI_LASER_PULLS_FITTED 1` in board_config.h once it is fitted.

Image SHA-256 `c769245dbf9ffd25cd2b6aab5158fc1e70b4c01dd47c53677bab131974cc4de7`
(168 KB). Contents verified in the binary: early reset handler, watchdog,
crash handler, LO polarity guard, motor current ($140/$141), M3 zero-step
patch, 921600 baud; no bench-only code (`$OLTEST`, bench warnings); axes as
labelled (HQPI_SWAP_XY 0: X = PB6/PB7, Y = PB8/PB9).

Settings stored on the board (steps/mm, speeds, currents, $398 ...) are kept
across flashing: the settings page is not erased.
