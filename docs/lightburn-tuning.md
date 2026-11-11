# LightBurn tuning for fast raster engraving

Practical steps, in order of effect, for getting clean raster engravings at
high speed on the Cloudray machine. Menu names below are as described in
LightBurn's documentation; they may differ slightly between LightBurn
versions (check docs.lightburnsoftware.com for your version).

## 0. Background: why high-speed raster blurs

- **Laser response time.** The MYJG PSU responds in up to ~1 ms. At 500 mm/s
  the head moves 0.5 mm in 1 ms, while a 0.1 mm pixel lasts 0.2 ms. Glass CO2
  tubes cannot switch that fast, so fine detail smears and edges shift in the
  direction of travel. This is a physical ceiling; most glass-tube machines
  give their best detailed raster around 250-400 mm/s.
- **Bidirectional shift.** Because of that delay, left-to-right and
  right-to-left lines land at different positions: edges look doubled or
  fuzzy. LightBurn can compensate per speed (step 1).
- **Acceleration at line ends.** The head must be at full speed before the
  engraved area starts: overscan >= v^2 / (2 a). At 500 mm/s and 6000 mm/s^2
  that is 21 mm (measured on the bench: with 12.5 mm overscan the line ends
  were engraved at ~387 mm/s).

## 1. Scanning offset (biggest visible gain, free)

LightBurn: Device Settings -> **Scanning Offset Adjustment** (enable it; a
table of speed -> offset).

Method for each speed you use (e.g. 100, 200, 300, 400, 500 mm/s):

1. Engrave a small test, bidirectional, at that speed: e.g. a 20 x 20 mm
   square with a thin vertical line pattern, or text with sharp vertical
   edges, line interval ~0.2 mm so the passes are easy to see.
2. Under a loupe, vertical edges show as a sawtooth or a double edge. Measure
   the misalignment between the left- and right-going passes.
3. Enter **half** of the total misalignment as the offset for that speed (the
   correction is applied to each direction). Re-engrave to confirm: edges
   should be straight.
4. LightBurn interpolates between the speeds in the table.

Expect the offset to grow roughly linearly with speed (it is mostly a
constant time delay): e.g. if 300 mm/s needs 0.15 mm, 500 mm/s needs ~0.25 mm.

## 2. Find the tube's practical speed limit

Use LightBurn's **Material Test** (Laser Tools) to engrave a grid:

- Rows: speed 150, 250, 350, 450, 500 mm/s.
- Columns: power steps.
- Run it twice: once with a **grayscale** image mode, once with a
  **dither** mode (e.g. Jarvis or Stucki), on the same material.

What to look for: the speed above which dots stop being crisp. Dithered and
threshold images usually hold up at higher speeds than grayscale, because
each dot is fully on or off (the tube never has to settle at an
intermediate power).

## 3. Settings that help at high speed

| Setting | Recommendation | Why |
|---|---|---|
| Image mode | Dither (Jarvis/Stucki) or Threshold at high speed | Suits the tube's slow response |
| Line interval / DPI | Coarser at high speed (e.g. 0.1-0.15 mm) | Longer, cleaner dots; fewer G-code lines |
| Bidirectional | On, **with** scanning offset calibrated | Halves the time; offset fixes the shift |
| Overscan | >= v^2 / (2 a) plus time for ringing to die out: OpenLaserResonance section 4 gives it per speed (measured machine: 20 mm up to ~430 mm/s, 26 mm at 500 mm/s with $120=6000) | Full speed, settled head across the whole engraved area |
| Constant Power Mode (M3) | Either M3 or M4 is fine with OpenLaser | M3 stutter fixed in firmware (docs/flashing.md) |
| Min power (M4) | Raise if the middle of lines comes out faint | Keeps the tube above its firing threshold |
| Fast whitespace scan | On | Crosses empty areas at travel speed |

## 4. Acceleration ($120 / $121)

Measure the machine's resonances with `tools/resonance` (OpenLaserResonance)
and set acceleration from the result, then confirm with a test engraving
(edges without ghost lines, start position does not drift). Higher
acceleration shortens the overscan needed.

## 5. Firmware features in progress

- Jerk-limited ("S-curve") acceleration: experimental build
  `hqpi_v1_4_bench_jerk` ($220/$221). Softens the start of each
  acceleration, which reduces ringing; too soft a setting slows line-end
  reversals.
- Input shaping (docs/roadmap.md).
