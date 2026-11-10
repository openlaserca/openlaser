# Third-Party Code and Provenance

| Path | Source | Revision | License | Modified? |
|---|---|---|---|---|
| `third_party/grbl/` | https://github.com/grblHAL/core | `70ae0c1f50a3402e74aa3e8ec90ece9c0ff5ac55` (git submodule) | GPLv3-or-later | No |
| `src/driver_gd32f30x/` | https://github.com/DimDimKo/GD32F30X (`Src/`, `Inc/`) | `9ba7086c34625ce8c62b7183124cf1bd4c3bb4fa` | GPLv3-or-later per file headers (derived from grblHAL STM32F3xx driver, © Terje Io). The upstream repo has no LICENSE file. | Yes: changes marked `OpenLaser` |
| `boards/generic/generic_map.h` | same, `boards/generic_map.h` | same | GPLv3-or-later | No |
| `lib/GD32F30x_usbd_library/` | GigaDevice GD32F30x firmware library V3.0.2, via DimDimKo | same | BSD-3-Clause (GigaDevice) | Yes, by DimDimKo (grblHAL coupling) |
| `src/openlaser/system_gd32f30x_irc8m.c` | Adapted from GigaDevice `system_gd32f30x.c` (SPL package `431ebde`) | same | BSD-3-Clause (ARM/GigaDevice notice retained) | Yes: IRC8M clock, early-init hook |
| PlatformIO platform / SPL | CommunityGD32Cores/platform-gd32, gd32-pio-spl-package | `b805211`, `431ebde` | Apache-2.0 / BSD-3 | Downloaded at build time, not vendored |

Not imported: `FlyMcu.exe` / `FlyMcuConfig.ini` (third-party binary in the
DimDimKo repo), `boards/lunyee3axis.h`.

## OpenLaser modifications to vendored code

1. `src/driver_gd32f30x/Inc/driver.h`: board-map selection now uses
   `boards/`, and the build fails if no board is selected.
2. `src/driver_gd32f30x/Src/driver.c`: renamed `EXTI9_5_IRQHandler` to
   `EXTI5_9_IRQHandler` and `EXTI15_10_IRQHandler` to `EXTI10_15_IRQHandler`
   to match the GD32 vector table. This is defect D1 in the compatibility
   report.
3. `src/driver_gd32f30x/Inc/my_machine.h`: includes the selected board's
   `board_config.h`, so feature switches and factory defaults precede
   grblHAL's `config.h`.
4. `src/driver_gd32f30x/Src/driver.c`:
   - limit reads in `GPIO_MAP` mode use `GPIO_ISTAT()`; the STM32 `->IDR`
     field doesn't exist on GD32 and didn't compile;
   - the Z enable output is optional (`#ifdef Z_ENABLE_PORT`), and Z step/dir
     pins can be omitted entirely (`OPENLASER_Z_VIRTUAL`) for 2-axis boards;
   - coolant code is compiled only when `COOLANT_ENABLE` is set;
   - `driver_setup()` releases the HQPI's shared HR4988 /RESET (PB11) once
     all stepper outputs are configured.
5. Later driver fixes (all marked `OpenLaser` in the code):
   - step timer clock = 2 x CK_APB1, and periods > 16 bits split into chunks
     (TIMER1 is 16-bit on the GD32F303);
   - no-op coolant hooks when coolant is disabled (the core calls them);
   - shared stepper enable support used by the HQPI board map;
   - host baud rate selectable per board (`DRIVER_SERIAL_BAUD`, HQPI 921600);
     `serial.c` opens at the requested rate;
   - `serial.c`: memory barriers in the TX `serialPutC` (character written
     before `head` is published) and RX `serialGetC`. GCC had reordered the
     TX stores, so the TX interrupt occasionally sent a stale byte
     (bench-measured ~4 corrupted `ok` replies per 10k-20k lines);
   - fault handlers (`gd32f30x_it.c`) call `openlaser_fault_safe()` on HQPI.

## Patches to the grblHAL core (applied at build time)

The core submodule stays at its pinned commit and is not edited in this repo.
`tools/apply_core_patches.py` (PlatformIO pre-script) applies every
`patches/grbl-*.patch` with `git apply` before a build, and skips patches that
are already applied.

| Patch | Change | Active when |
|---|---|---|
| `grbl-0001-m3-zero-step-nosync.patch` | `mc_line()`: a zero-step move in M3 laser mode no longer forces `protocol_buffer_synchronize()` while blocks are queued (its power change is superseded by the next block's own power); with an empty planner the original sync + `set_state` is kept. Fixes mid-line stops with the laser on (constant power) when LightBurn emits sub-step moves such as `X-0.006 S0` (bench-measured: 16 stops in 25k lines of an M3 raster). | `-D OPENLASER_M3_ZERO_STEP_NOSYNC` (HQPI builds) |
