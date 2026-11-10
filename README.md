# OpenLaser

Open-source laser controller firmware for the **Cloudray HQPI V1.4**
(GigaDevice GD32F303CCT6), built on [grblHAL](https://github.com/grblHAL)
and compatible with GRBL 1.1 / LightBurn.

> **Status (2026-11-09): HQPI V1.4 pin map verified by continuity, HQPI
> firmware compiles.** Nothing has been flashed. The real `hqpi_v1_4` build
> stays blocked until the laser safety resistors are fitted. Do not run development firmware with the laser
> connected. Read [docs/safety.md](docs/safety.md) first.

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
