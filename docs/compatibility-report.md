# Hardware & Firmware Compatibility Report — Milestone 1

Date: 2026-11-09 · Status: research complete, nothing flashed

This report covers the First Task in the development brief: assessing the
existing GD32F30x grblHAL support for the GD32F303CCT6 and the Cloudray
HQPI V1.4.

Legend: **VERIFIED** means checked in source or build output during this
work. **SUSPECTED** means likely from source reading but not yet measured.
**UNKNOWN** means hardware information we don't have yet.

---

## 1. Summary

| Question | Answer |
|---|---|
| Official grblHAL GD32 driver? | **No.** The grblHAL org has no GD32 driver. The only GD32F30x driver is the third-party [DimDimKo/GD32F30X](https://github.com/DimDimKo/GD32F30X), which grblHAL lists in its `3rd_party_drivers` index. |
| Does it compile for GD32F303CCT6? | **Yes, VERIFIED.** It builds unmodified with USB CDC: 173,196 B flash (66.1%), 17,556 B RAM (35.7%). OpenLaser's build adds a 2-line fix and reproduces bit-for-bit. |
| Is it ready to run on the HQPI? | **No.** It has one safety-critical defect (now fixed), two suspected timing defects, no watchdog, and no HQPI pin map. |
| USB CDC? | **Yes.** It uses GigaDevice's USBD library V3.0.2 (BSD-3), modified to work with grblHAL streams. |
| Recommended foundation | grblHAL core (pinned) + a **forked, vendored** copy of the DimDimKo driver, fixed and extended by OpenLaser. Don't write a planner or G-code parser from scratch. |
| Smallest viable first build | `env:bringup`. It touches no GPIO, reads clocks and IDs into RAM for inspection over SWD, and runs a watchdog. It builds now: 1,516 B flash. |

---

## 2. Repositories inspected

| Repo | Revision used | License | Notes |
|---|---|---|---|
| grblHAL/core | `70ae0c1` (2026-07-18) | GPLv3-or-later | This is the core commit DimDimKo pins. Newer core may need driver updates, so bump it deliberately. |
| DimDimKo/GD32F30X | `9ba7086` (pushed 2026-07-18, 42 commits) | **No LICENSE file** (see §8) | Port of grblHAL's STM32F3xx driver. Targets a generic GD32F303CC ("BluepillPlus") map plus an incomplete "Lunyee 3-axis" map. |
| grblHAL/Plugins_laser | DimDimKo submodule | GPLv3 | Provides PPI and LightBurn clusters. **Not** used yet (see §5.4). |
| gnea/grbl | reference only | GPLv3 | Behavioural reference for GRBL 1.1. Not ported. |
| CommunityGD32Cores/platform-gd32 | `b805211` | Apache-2.0 | PlatformIO platform. `genericGD32F303CC` is a genuine GD32 target, not an STM32 alias. |
| CommunityGD32Cores/gd32-pio-spl-package | `431ebde` | GigaDevice BSD-3 | GD32F30x SPL, CMSIS, `startup_gd32f30x_hd.S`, `system_gd32f30x.c` |

The DimDimKo repo also ships `FlyMcu.exe`, a third-party Windows flashing
binary. It was **not** copied into OpenLaser and was not executed.

---

## 3. MCU / platform support (VERIFIED from the package sources)

- **Target:** `genericGD32F303CC`, which provides `GD32F30X_HD`, Cortex-M4, 120 MHz, 256 KB flash and 48 KB RAM.
- **Startup and linker:** GigaDevice `startup_gd32f30x_hd.S` with the platform's linker script. The vector table uses GD32 names (`EXTI5_9_IRQHandler`, `TIMER1_IRQHandler`, `USBD_LP_CAN0_RX0_IRQHandler`, …).
- **Clock:** `system_gd32f30x.c` selects `__SYSTEM_CLOCK_120M_PLL_HXTAL`. That means an **8 MHz crystal** is assumed, with AHB at 120 MHz, APB2 at 120 MHz and APB1 at 60 MHz.
  - **UNKNOWN:** the HQPI's crystal.
  - If the crystal is missing or wrong, `SystemInit()` loops forever in `while(1)`. No pins are driven in that state, so it is safe but dead.
- **Toolchain:** GNU Arm Embedded 9.2.1 (`toolchain-gccarmnoneeabi@1.90201.191206`).
- **Debug and flash:** the board JSON uses OpenOCD's `stm32f1x` target script with `set CPUTAPID 0x2ba01477` for the GD32 core.
  - Treat this as **to be validated** on our chip before any flash write.
  - The GD32F303 flash controller is close to the STM32F1's, but it is not identical.
  - See [flashing.md](flashing.md) for the commands that must never be run.

---

## 4. USB implementation (VERIFIED from source)

- **Peripheral and pins:** GD32 USBD (full-speed device). It is fixed to **PA11 (DM) / PA12 (DP)** in silicon.
- **Library:** `GD32F30x_usbd_library` (GigaDevice V3.0.2, BSD-3-Clause). `cdc_acm_core.c` was modified to feed grblHAL's stream layer directly, so it is no longer a standalone CDC class.
- **Clock:** `usb_serial.c` picks the USB prescaler from CK_SYS. At 120 MHz that is ÷2.5, which gives 48 MHz.
- **Interrupts:** `USBD_LP_CAN0_RX0` runs at priority 2, below the stepper timer at priority 0. That is the right order: USB shouldn't disturb step timing.
- **UNKNOWN: the D+ pull-up.** The GD32F303 USBD has no internal D+ pull-up. The HQPI must have either a fixed 1.5 kΩ resistor or a GPIO-switched one. If it's GPIO-switched, the board map must drive that pin, and the PC won't see the device until it does.

---

## 5. Timer, interrupt and DMA allocation (VERIFIED from source)

| Resource | Use | Notes |
|---|---|---|
| TIMER1 (APB1 timer) | Stepper ISR | Counts down; CH0/CH1 compare generate the delayed step pulse in the ISR. NVIC priority 0. |
| TIMER0 CH0 (PA8, APB2) | Spindle/laser PWM | Hard-coded. A branch for pin 7 (complementary output) still has **STM32 register code** and would not compile. |
| SysTick | 1 kHz delay/tick | |
| EXTI 0–15 | Limits/controls | Priority 2 |
| DMA | **None** | Step output is ISR-driven. |
| PPI timer | `PPI_ENABLE` path | Still STM32 register code, so it is non-functional on GD32. |

### 5.1 Defects found

**D1 — EXTI vector names (safety-critical) — FIXED in OpenLaser, VERIFIED with `nm`**

- The driver defines `EXTI9_5_IRQHandler` and `EXTI15_10_IRQHandler`. Those are STM32 names; the GD32 vectors are `EXTI5_9_IRQHandler` and `EXTI10_15_IRQHandler`.
- In the upstream build, both vectors resolve to the weak `Default_Handler`, which is an infinite loop.
- **Consequence:** any limit or control input on pins 5–15 that raised an interrupt would hang the MCU, with outputs frozen in their last state. If the laser was on, it would stay on.
- **Fix:** the handlers are renamed in `src/driver_gd32f30x/Src/driver.c`.

**D2 — Step-timer clock is probably off by 2× — SUSPECTED, not yet changed**

- `hal.f_step_timer = rcu_clock_freq_get(CK_APB1)`, which is 60 MHz.
- On GD32F30x, a timer on APB1 runs at 2 × PCLK1 when the APB1 prescaler isn't 1. Here it is ÷2, so TIMER1 counts at **120 MHz**.
- **Expected effect:** step rates about 2× faster than commanded, and step pulses about half the configured width.
- **Before changing anything:** measure on a logic analyzer with the motors disconnected.

**D3 — 16-bit timer overflow — SUSPECTED**

- GD32F30x TIMER1 is a 16-bit timer. `stepperCyclesPerTick()` writes values up to `0xFFFFF` into the 16-bit `TIMER_CAR` with prescaler 0, so long periods are truncated.
- **Expected effect:** step rates below roughly 1.8 kHz at 120 MHz (or roughly 0.9 kHz at 60 MHz) would run at the wrong speed. That affects slow jogs, homing pull-off and the start of acceleration ramps.
- **Possible fix:** grblHAL's STM32F1xx driver, which also has 16-bit timers, handles this with a prescaler, and could serve as the model.

**D4 — No watchdog.** The driver never starts FWDGT, which the safety brief requires. The bring-up image already does.

**D5 — PWM is fixed to TIMER0 CH0 / PA8.** If the HQPI's laser PWM is on a different pin, the PWM timer and channel selection must be generalised first.

### 5.2 Two-axis support

grblHAL core requires `N_AXIS >= 3`, so Z needs a step pin and a direction pin even though the HQPI has no Z driver. The options are:

- an unconnected MCU pin, or
- a rotary/Z header, if the board has one.

LightBurn works with a 3-axis grblHAL that ignores Z. Laser mode (`$32=1`), M3, M4 and M5 come from core.

### 5.3 Motion engine

The planner and look-ahead, junction deviation, acceleration, AMASS, homing, `$J` jogging, real-time commands and status reports all come from grblHAL core. That is a mature replacement for the AVR implementation, so OpenLaser should extend it rather than rewrite it.

### 5.4 Laser features

grblHAL core supports M3 (constant power) and M4 (dynamic power). `Plugins_laser` adds PPI and LightBurn clusters, but the driver's PPI glue is STM32 code. Raster optimisation comes later (Milestone 7).

---

## 6a. Update from board photos (2026-11-09)

See [hardware.md](hardware.md#photo-observations-2026-11-09). Two findings
change the plan:

1. **No crystal is visible.** The SPL default clock (120 MHz from an 8 MHz
   HXTAL) would hang in `SystemInit()`. OpenLaser needs a clock setup
   based on IRC8M. Its accuracy is about ±1–2 %, which is fine for
   steppers and a UART link but not for native USB.
2. **USB goes through a WCH CH341F USB-to-UART bridge** (marking legible in
   photo 0001), with 47 Ω series resistors on D+/D−. The MCU talks to
   LightBurn over a **USART**, so `USB_SERIAL_CDC` must be off. That is
   simpler: grblHAL's UART stream is mature, the DimDimKo driver already
   has a UART build, and the CH341 is crystal-free, so the host link
   doesn't depend on MCU clock accuracy beyond normal UART tolerance.
   Still to trace: the exact USART pins.

The MCU is confirmed as **GD32F303CCT6** (marking legible in photo 0002).
Drivers are **HR4988** (A4988-compatible family).

## 6. HQPI V1.4 hardware — what is known

The public record is thin: vendor listings, a LightBurn forum thread, and a
Cloudray SKU `LC08HQPiIH2V13` that suggests V1.3. No schematic or pin map
was found. Nothing about the PCB is VERIFIED in this report. Everything in
[pinout.md](pinout.md) is UNKNOWN until we trace it.

## 7. Information needed for an accurate HQPI V1.4 board definition

Collect the items below with photos and continuity-meter evidence, and record
each in [pinout.md](pinout.md). Do all of this with the board **unpowered**.

1. High-resolution photos of both PCB sides, including the MCU marking, its date code and its pin-1 orientation.
2. The crystal marking and frequency, from the can near pins 5/6 (PD0/PD1).
3. The SWD header pinout (SWDIO = PA13, SWCLK = PA14, GND, 3V3, NRST), and how **BOOT0** is strapped.
4. For each stepper driver chip:
   - the exact part marking (A4988, HR4988 or other);
   - the STEP, DIR and /ENABLE nets traced to MCU pins;
   - MS1/MS2/MS3 strapping (microstepping);
   - the Vref and current-sense resistor values.
5. The laser connector pinout (typically L/TL, PWM/IN, WP, G, 24V, 5V), plus:
   - which MCU pins drive it;
   - the buffer stage (optocoupler, transistor, 5V level shifter);
   - the pull-up/pull-down that sets the state **while the MCU is in reset**.
6. Water-protect (WP), door and interlock inputs, if any, and whether any of them gates the laser in hardware.
7. Endstop connectors: MCU pins, pull-ups, filtering, and whether they are mechanical or optical (NO/NC).
8. USB: the D+ pull-up (fixed resistor or GPIO-switched), and ESD/series parts.
9. LEDs, buttons, buzzer, panel header, and any spare broken-out pins (a candidate for the dummy Z).
10. Power: the 24 V input, regulators (5 V / 3.3 V), and anything that switches the stepper or laser supply.

## 8. Licensing

- **grblHAL core and Plugins_laser:** GPLv3-or-later. **OpenLaser must therefore be GPLv3-or-later**, and so it is (`LICENSE`).
- **DimDimKo driver files:**
  - The files carry Terje Io's GPLv3-or-later headers from the STM32F3xx driver, which makes them a GPLv3 derivative. We can redistribute them under GPLv3.
  - The repo itself has **no LICENSE file**. Ask DimDimKo to add one (an issue upstream) to remove any doubt.
- **GigaDevice USBD library and SPL:** BSD-3-Clause, which is GPL-compatible. Keep the notices.
- **Provenance:** see [../THIRD_PARTY.md](../THIRD_PARTY.md).

## 9. Recommended firmware foundation

1. **grblHAL core as a git submodule pinned to a known commit** (`third_party/grbl`). Never edit it in place. OpenLaser features go in plugins under `src/openlaser/`.
2. **GD32F30x driver forked and vendored** into `src/driver_gd32f30x/`, with every change marked `OpenLaser fix:`. Send fixes upstream to DimDimKo where possible.
3. **Board maps under `boards/<board>/`**, selected by a `BOARD_*` define. The HQPI map refuses to build until it is verified.
4. **Separate bring-up image** (`src/bringup/`) for hardware validation steps that shouldn't depend on grblHAL.

## 10. Recommended next steps

| Step | Deliverable | Needs |
|---|---|---|
| 1 | Hardware tracing per §7 | You, the board, a multimeter |
| 2 | Validate the SWD connection **read-only**: IDCODE and `DBG_ID`, no erase or write (see flashing.md) | ST-Link plus your approval |
| 3 | Flash `bringup`, then read `ol_bringup` over SWD to confirm the clock tree and crystal | Your approval |
| 4 | Add USB CDC to bring-up (version and diagnostics only), once the D+ pull-up is known | — |
| 5 | Fix D2/D3 with logic-analyzer evidence, and add a FWDGT watchdog to the driver | Logic analyzer |
| 6 | Write the HQPI board map and enable `env:hqpi_v1_4`, with motors unplugged and the laser electrically disconnected | Steps 1–5 |

## Sources

- grblHAL organisation repositories: https://github.com/grblHAL
- grblHAL 3rd-party drivers index: https://github.com/grblHAL/3rd_party_drivers
- DimDimKo GD32F30X driver: https://github.com/DimDimKo/GD32F30X
- GD32F303xx datasheet: https://www.gd32mcu.com/data/documents/datasheet/GD32F303xx_Datasheet_Rev1.9.pdf
- GD32F30x/GD32F403 hardware development guide (AN053): https://www.gd32mcu.com/data/documents/applicationNote/AN053_GD32F30xGD32F403_Hardware_Development_Guide_Rev1.1.pdf
- Cloudray HQPI product page: https://www.cloudraylaser.com/products/cloudray-laser-controller-card-for-co2-laser-machine
- LightBurn forum, HQPI thread: https://forum.lightburnsoftware.com/t/has-anyone-used-the-cloudray-hqpi-grbl-card-on-lightburn-i-cant-get-mine-to-work/191992
