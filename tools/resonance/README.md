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

- **Resonance peaks**: frequencies where the machine rings.
- **`$120=` / `$121=`**: the acceleration at which ringing after a speed
  change stays under `--ring-tol` (default 0.05 mm), estimated as
  tol x (2 pi f)^2 for the main peak. A starting point; confirm on real
  engravings.
- **Shaper candidates (ZV/MZV/EI)**: for when the firmware gets input
  shaping (docs/roadmap.md). Method after Klipper's shaper_calibrate,
  re-implemented here.

## Checked so far

- GUI (scripted test): saves both sweep files, analyses a recording, fills the
  paste field and copies it; records from the real sensor via Record/Stop.
- A recording without motion (sensor at rest: 0.016 g in 5-110 Hz) is
  rejected instead of producing a bogus "resonance".

- Simulated 42 Hz resonance: found at 41.7 Hz; shapers fitted at 41-42 Hz.
- Real sensor at rest: ~3145 samples/s (the ADXL345 clock runs ~1.7 % slow;
  the analysis uses the measured rate), no lost frames, gravity 1.01 g.
