# Resonance measurement (FYSETC Portable Input Shaper)

Measures the X/Y resonances of the laser and prints settings to paste into
LightBurn's console. LightBurn stays connected to the laser the whole time;
this tool only talks to the sensor.

## One-time: sensor firmware

The PIS ships with a slow demo firmware (about 2 readings/s). Install the
OpenLaser streamer (ADXL345 at ~3200 samples/s):

1. Hold the PIS button, plug in USB-C, release -> drive `RPI-RP2` appears.
2. Copy `tools/pis_firmware/olpis-streamer.uf2` onto it. The PIS restarts as
   a USB serial port.

To rebuild: `pio run` in `tools/pis_firmware` (PlatformIO, Arduino-Pico core).
To go back to Klipper later: copy a Klipper `.uf2` the same way.

Pins (from FYSETC's official PIS.cfg): CS gpio13, SCLK gpio10, MOSI gpio11,
MISO gpio12 (RP2040 SPI1).

## Measuring

Needs Python 3 with pyserial (PlatformIO's Python has it):

```
python olresonance.py run --accel-x 6000 --accel-y 3000 --max-rate-x 30000 --max-rate-y 6000 --steps-per-mm 78
```

Use your machine's actual `$120`, `$121`, `$110`, `$111`, `$100`. The guided
run, per axis:

1. Fix the sensor firmly on the laser head; laser PSU power at zero.
2. It writes `sweep-x.gc` / `sweep-y.gc`. Load it in LightBurn.
3. Press Enter to start recording, start the file in LightBurn, press Enter
   when the head has stopped (about 1.5 minutes per axis).
4. It prints the resonance peaks, input-shaper candidates and a `$120=` /
   `$121=` line to paste into LightBurn's console.

Single steps: `sweep`, `record`, `analyze` (see `--help`).

## What the numbers mean

- **Resonance peaks**: frequencies where the machine rings.
- **`$120=` / `$121=`**: the acceleration at which ringing after a speed
  change stays under `--ring-tol` (default 0.05 mm), estimated as
  tol x (2 pi f)^2 for the main peak. A starting point; confirm on real
  engravings.
- **Shaper candidates (ZV/MZV/EI)**: for when the firmware gets input
  shaping (docs/roadmap.md). Method after Klipper's shaper_calibrate,
  re-implemented here.

## Checked so far

- Simulated 42 Hz resonance: found at 41.7 Hz; shapers fitted at 41-42 Hz.
- Real sensor at rest: ~3145 samples/s (the ADXL345 clock runs ~1.7 % slow;
  the analysis uses the measured rate), no lost frames, gravity 1.01 g.
