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

## The app (recommended): OpenLaserResonance.exe

A Windows app with buttons for the whole workflow; nothing else to install.
Build it with `build_exe.bat` (Python 3 with tkinter + `pip install pyserial
pyinstaller`); output: `tools/resonance/dist/OpenLaserResonance.exe` (~11 MB).

1. **Machine settings**: enter your `$100`, `$120`, `$121`, `$110`, `$111`
   (remembered for next time).
2. **Save sweep files…**: choose a folder; writes `sweep-x.gc` and
   `sweep-y.gc`. Run them with LightBurn **File > Run GCode** (not Import: Import
   finds "nothing" because the files contain only motion). Laser power at zero.
   The sweep moves relative to where the head is: jog to a free spot first.
3. **Sensor**: found automatically (USB 2E8A); "Test sensor" checks it.
4. **Record X**, then in LightBurn **File > Run GCode** `sweep-x.gc`, press **Stop X** when the
   head has stopped. Same for Y. Recordings are kept in
   `Documents\OpenLaser\resonance\` ("Load recording…" re-analyses one).
5. **Results**: resonance peaks, shaper candidates, and the `$120=` /
   `$121=` lines; **Copy** puts them on the clipboard for LightBurn's console.

If the recording shows no real sweep motion (sensor loose, sweep not
running), the app says so and suggests no settings.

## Command line (same engine)


Needs Python 3 with pyserial (PlatformIO's Python has it):

```
python olresonance.py run --accel-x 6000 --accel-y 3000 --max-rate-x 30000 --max-rate-y 6000 --steps-per-mm 78
```

Use your machine's actual `$120`, `$121`, `$110`, `$111`, `$100`. The guided
run, per axis:

1. Fix the sensor firmly on the laser head; laser PSU power at zero.
2. It writes `sweep-x.gc` / `sweep-y.gc` (run later with File > Run GCode).
3. Press Enter to start recording, start the file in LightBurn, press Enter
   when the head has stopped (about 1.5 minutes per axis).
4. It prints the resonance peaks, input-shaper candidates and a `$120=` /
   `$121=` line to paste into LightBurn's console.

Single steps: `sweep`, `record`, `analyze` (see `--help`).

## What the numbers mean

- **Gain table**: the sweep shakes the axis at a rising frequency. For each
  short window the app finds the frequency being driven and compares the
  head's measured acceleration with what the motor commanded (the sweep's
  square-wave acceleration +-a has a fundamental of 4a/pi). Gain 1 = the
  head follows the motor exactly; above 1 the machine resonates. This needs
  the acceleration the sweep ran with, so set `$120`/`$121` in the app (or
  `--accel` on the command line) to the machine's actual values.
- **Main resonance**: centre of the gain peak (all bins within 80 % of the
  highest gain). "At or above" (shown as >=) when the gain is still rising
  at the end of the sweep.
- **`$120=` / `$121=`**: ringing after a speed change stays under
  `--ring-tol` (default 0.05 mm) up to tol x (2 pi f)^2. If that is below
  the current acceleration, the app suggests lowering to it. If it is far
  above, ringing is not the limit, motor torque is (not measured here): the
  app suggests only one test step (+33 %). Raise stepwise with a test
  engraving each time; stop when the start position drifts (skipped steps)
  and back off ~20 %.
- **Raster speed range** (section 4 in the app; `speedrange` on the command
  line): ringing depends on acceleration, not speed, but speed decides how
  long the head cruises through the overscan before reaching the image, so
  how much of the line-end ringing has died out. For each speed between
  your slowest and fastest it shows the X ripple (from the line-end
  reversal) and Y ripple (from the line step) left at the image edge, and
  the shortest overscan that keeps both below the allowed ripple (default
  0.01 mm). It runs for the current settings and again for the suggested
  ones. Model: one resonance per axis, damping ratio estimated from the
  width of the gain peak (worst-case phase; Y over f0 +-10 %). Example:

  ```
  python olresonance.py speedrange --x resonance-x.csv --y resonance-y.csv --accel-x 6000 --accel-y 3000 --vmin 150 --vmax 400 --overscan 20
  ```
- **Shaper candidates (ZV/MZV/EI)**: for when the firmware gets input
  shaping (docs/roadmap.md). Method after Klipper's shaper_calibrate,
  re-implemented here.

## Checked so far

- GUI (scripted test): saves both sweep files, analyses a recording, fills the
  paste field and copies it; records from the real sensor via Record/Stop.
- A recording without motion (sensor at rest: 0.016 g in 5-110 Hz) is
  rejected instead of producing a bogus "resonance".

- Simulated 42 Hz resonance: found at 42.4 Hz (gain tracking).
- Cloudray machine, 2026-11-10 (sensor on the head): X gain ~1 from 20 to
  65 Hz, broad peak 81-99 Hz (centre 91 Hz, gain 4.2): ringing is not the
  limit up to ~16500 mm/s^2, suggestion is a torque test step to 8000.
  Y peak 35 Hz (gain 2.7): $121=2400. Damping ~0.11 (X), ~0.21 (Y).
  Speed range 150-500 mm/s at $120=6000: 20 mm overscan is enough up to
  ~430 mm/s; 500 mm/s needs 26 mm (21 mm of it is the acceleration
  distance). At $120=8000: 23 mm.
- Real sensor at rest: ~3145 samples/s (the ADXL345 clock runs ~1.7 % slow;
  the analysis uses the measured rate), no lost frames, gravity 1.01 g.
