# OpenLaser roadmap (parked and planned work)

Items here are agreed directions, not commitments. Each is done one
subsystem at a time, with its own testing, after the basics work.

## Input shaping (resonance calibration)

Goal: measure the machine's X/Y resonances and let the firmware shape every
acceleration so higher acceleration does not cause ringing (shorter overscan,
faster raster jobs, sharper vector corners). Same idea as Klipper / Bambu.

Measurement hardware (owner, 2026-11-10): **FYSETC Portable Input Shaper V1,
ADXL345 accelerometer** (exact sensor marking reported as "345B"). Still to
verify before writing code: the MCU on it (expected RP2040), its USB
interface/firmware, and the SPI pins between the MCU and the ADXL345, from
FYSETC's own documentation or schematic (do not assume).

Planned pieces:

1. **Resonance test command in the firmware**: the controller itself vibrates
   X or Y over a frequency sweep (about 5-130 Hz) with small moves, laser off.
   Streamed G-code cannot produce clean high-frequency vibration.
2. **PC tool (Python)**: reads the accelerometer over USB during the sweep,
   computes the vibration spectrum, fits the shaper type and frequency per
   axis, and writes them to the controller as `$` settings. Klipper's
   `shaper_calibrate` maths is GPLv3 (compatible) and can be reused with
   attribution (THIRD_PARTY.md).
   - Sensor access options: talk to the device's existing (Klipper) firmware,
     or load a small streaming firmware onto it. If it is an RP2040, a UF2
     reflash is reversible: the original firmware can be put back.
3. **Input shaper in the stepper/planner path** (ZV / MZV / EI shapers),
   with laser power kept in sync with the shaped (actual) position.

Order: after grblHAL motion, current, acceleration and overscan are tuned.

## Performance board option: BTT SKR 1.4 / 1.4 Turbo + TMC2209

**Owner has SKR 1.4 boards and TMC2209 drivers on hand (2026-11-10) and will
do the wiring.** Variant (owner, 2026-11-10): **plain SKR 1.4, LPC1768,
100 MHz** (not the Turbo). 100 MHz is ample for grblHAL at the ~40 kHz step
rate needed for 500 mm/s with 1.8° motors; input shaping CPU load to be
evaluated on this chip when that work starts.


Reasons (see the HQPI limits in docs/hardware.md): the HQPI caps X at
~0.88 A on 1.5 A motors, has one shared enable and one shared current
setting, fixed 1/16 HR4988 drivers and almost no spare I/O. An SKR 1.4 Turbo
(LPC1769) with TMC2209s gives independent per-axis current up to ~1.2-1.4 A,
quiet/spread modes, sensorless homing, MOSFET outputs (air assist, exhaust),
spare inputs (door, water flow), extra axes and native USB. grblHAL has an
LPC176x driver (exact SKR board support to verify).

Needs its own laser interface: 5 V level shifting for LO/PWM, reset-time
safety pulls, water-protect interlock. Most OpenLaser work carries over
(grblHAL config, LightBurn setup, tuning, input shaping, safety design);
only the board layer is HQPI-specific.

## Other

- Watchdog and HardFault handler forcing the laser off (grblHAL build):
  required before the board goes back in the machine.
- Higher serial baud over the CH341 (up to ~2 Mbaud) for dense raster jobs.
- EX1-EX3 mapping on the HQPI.
- LightBurn scanning-offset calibration (PSU response <= 1 ms).
