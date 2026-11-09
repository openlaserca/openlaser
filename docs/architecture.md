# Architecture

OpenLaser is built on **grblHAL** and doesn't reimplement it. The brief's
module list maps onto the codebase like this:

| Brief module | Where it lives | Owner |
|---|---|---|
| A. HAL / board definition | `src/driver_gd32f30x/` (GD32 driver: GPIO, timers, USB, EXTI, flash NVS) and `boards/<board>/` (pin maps) | OpenLaser fork of DimDimKo |
| B. Motion engine / planner | `third_party/grbl/` (`planner.c`, `stepper.c`, `motion_control.c`, `machine_limits.c`) | grblHAL core, pinned |
| C. Laser engine | grblHAL spindle/laser layer + driver PWM (TIMER0). Later: OpenLaser laser plugin (PPI, raster sync) | core + OpenLaser |
| D. G-code interpreter | `third_party/grbl/gcode.c` | grblHAL core |
| E. USB communication | `src/driver_gd32f30x/Src/usb_serial.c` and `lib/GD32F30x_usbd_library/` | driver |
| F. Diagnostics | `src/openlaser/` plugin (planned): `$OL...` commands + `$I` extension | OpenLaser |
| Safety | `src/openlaser/` plugin (planned) + driver fixes (watchdog, fault handler) | OpenLaser |
| Bring-up | `src/bringup/`: standalone, no grblHAL, no GPIO | OpenLaser |

## Principles

- **Core stays pristine.** Never edit `third_party/grbl`. Hook in through
  grblHAL's plugin and HAL function pointers (`hal.*`, `grbl.on_*`).
- **Board specifics only in `boards/`.** The driver reads the selected map.
  The planner and parser never see pin numbers.
- **Every driver change is tagged** with `OpenLaser fix:` / `OpenLaser:` so
  it can be sent upstream.
- **Deterministic timing.** The stepper timer runs at NVIC priority 0. USB
  and EXTI run at priority 2. Nothing blocking runs in an ISR.

## Directory layout

```
platformio.ini              build envs: bringup, grblhal_generic, hqpi_v1_4
boards/generic/             compile-test map (NOT for HQPI)
boards/hqpi_v1_4/           HQPI board config + map (blocked until verified)
include/                    OpenLaser-wide headers (version)
src/bringup/                standalone bring-up image
src/driver_gd32f30x/        vendored + fixed GD32F30x grblHAL driver
src/openlaser/              OpenLaser plugins (diagnostics, safety) - planned
lib/GD32F30x_usbd_library/  GigaDevice USBD library (modified for grblHAL)
third_party/grbl/           grblHAL core (git submodule, pinned)
tools/                      build helpers
test/                       unit / simulation / hardware test plans
docs/                       this documentation
```

## Future expansion hooks

The grblHAL core already supports extra axes (`N_AXIS` up to 8), rotary
axes, a safety door, extra aux inputs and outputs, and networking through
plugins. OpenLaser enables these only when the hardware actually has them.
