# OpenLaser

Open-source laser controller firmware for the **Cloudray HQPI V1.4**
(GigaDevice GD32F303CCT6), built on [grblHAL](https://github.com/grblHAL)
and compatible with GRBL 1.1 / LightBurn.

> **Status (2026-11-09): HQPI V1.4 pin map verified by continuity, HQPI
> firmware compiles.** Nothing has been flashed. The real `hqpi_v1_4` build
> stays blocked until the laser safety resistors are fitted. Do not run development firmware with the laser
> connected. Read [docs/safety.md](docs/safety.md) first.

## Supported boards

One firmware project, one folder per board. A board is only listed as
supported when its pin map has been checked against the hardware.

| Board | Chip | Folder | PlatformIO environments | Status |
|---|---|---|---|---|
| Cloudray HQPI V1.4 | GD32F303 | [`boards/hqpi_v1_4`](boards/hqpi_v1_4) | `hqpi_v1_4`, `hqpi_v1_4_bench*` | Pin map verified; compiles; not yet run on a laser |
| BTT SKR 1.4 / 1.3 | LPC1768 | `boards/skr_1_4` (planned) | planned | Plan only: [docs/skr-port-plan.md](docs/skr-port-plan.md) |
| Generic GD32F303 | GD32F303 | [`boards/generic`](boards/generic) | `grblhal_generic` | Compile test only. Never flash |

**How the repo is organised**

- `boards/<board>/` holds that board's pin map and settings. Nothing in it
  applies to any other board.
- `src/driver_<chip>/` is the driver for a chip family (today
  `driver_gd32f30x`). A new chip needs a new driver folder.
- `src/openlaser/` and `src/openlaser_grbl/` hold the safety and laser logic
  shared by all boards.
- Each board gets its own PlatformIO environment in `platformio.ini`, named
  after the board. Pick the one for your hardware; flashing a build made for a
  different board can fire the laser or damage the machine.
- Board-specific facts (photos, probing, pin checks) live in `docs/`, named for
  the board. Do not copy pins from one board to another.

Adding a board? Open an issue with the board name, chip, a photo of both sides
and the laser power supply wiring, and follow the "no invented pins" rule in
[docs/safety.md](docs/safety.md): every pin comes from a schematic or a
continuity check.

## Quick start

```bash
git clone --recurse-submodules <repo-url> OpenLaser
```

```bash
pio run
```

| Environment | What it is | Flashable on HQPI? |
|---|---|---|
| `bringup` | HQPI bring-up: internal-oscillator clock, laser/motor pins forced safe at reset, 115200 serial console, watchdog | After approval (see [flashing.md](docs/flashing.md)) |
| `grblhal_generic` | grblHAL + GD32 driver + USB CDC, generic pin map | **Never.** Compile test only. |
| `hqpi_v1_4_compiletest` | HQPI grblHAL firmware with its safety gates bypassed | **Never.** Compile test only. |
| `hqpi_v1_4` | HQPI grblHAL firmware | Refuses to build until the laser safety resistors are fitted |

## Documentation

- [Compatibility report (Milestone 1)](docs/compatibility-report.md)
- [Architecture](docs/architecture.md)
- [Hardware](docs/hardware.md) · [Pin map record](docs/pinout.md)
- [Build / flash / debug](docs/flashing.md)
- [Safety](docs/safety.md)
- [LightBurn compatibility](docs/lightburn-compatibility.md)
- [Third-party code](THIRD_PARTY.md)

## License

GPLv3-or-later (required by grblHAL). See [LICENSE](LICENSE) and
[THIRD_PARTY.md](THIRD_PARTY.md).
