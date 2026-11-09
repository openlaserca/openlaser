# OpenLaser

Open-source laser controller firmware for the **Cloudray HQPI V1.4**
(GigaDevice GD32F303CCT6), built on [grblHAL](https://github.com/grblHAL)
and compatible with GRBL 1.1 / LightBurn.

> **Status: Milestone 1–2 (research + build environment).** Nothing has
> been flashed. The HQPI pin map is **not verified**, and the HQPI build is
> deliberately blocked until it is. Do not run development firmware with
> the laser connected. Read [docs/safety.md](docs/safety.md) first.

## Quick start

```bash
git clone --recurse-submodules <repo-url> OpenLaser
```

```bash
pio run
```

| Environment | What it is | Flashable on HQPI? |
|---|---|---|
| `bringup` | Minimal image with no GPIO; checks clocks and IDs and runs a watchdog | After approval (see [flashing.md](docs/flashing.md)) |
| `grblhal_generic` | grblHAL + GD32 driver + USB CDC, generic pin map | **Never.** Compile test only. |
| `hqpi_v1_4` | grblHAL for the HQPI | Blocked until [pinout.md](docs/pinout.md) is verified |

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
