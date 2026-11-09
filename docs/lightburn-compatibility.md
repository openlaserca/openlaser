# LightBurn Compatibility

**Status: untested.** No claim of GRBL or LightBurn compatibility is made
until the tests below pass on real hardware.

## Expected behaviour

grblHAL presents itself as GRBL 1.1 (`Grbl 1.1f ['$' for help]` banner,
`<...|MPos:...|FS:...>` status reports, `$$` settings). LightBurn supports
grblHAL as device type "GRBL" or "grblHAL".

## Test plan (Milestone 5)

| # | Test | Pass criterion |
|---|---|---|
| 1 | Connect over USB CDC, device type GRBL | Banner detected, status polling stable for 30 min |
| 2 | `$$`, `$I`, `$G` from the console | Valid responses, no errors |
| 3 | Jog (`$J=`) in all directions, with jog cancel (0x85) | Motion stops right away |
| 4 | Frame (laser off) | Correct path; laser output stays low on the scope |
| 5 | Feed hold `!`, resume `~`, soft reset `0x18` | grblHAL state changes correctly |
| 6 | Homing `$H` with `$22=1` | Homes, and the laser stays off throughout |
| 7 | Vector job with M4, `$32=1` | PWM proportional to S on the scope |
| 8 | Raster image, 300 DPI, bidirectional | No buffer underruns; consistent PWM |
| 9 | Unplug USB mid-job | Defined safe state (see safety.md) |

The forum thread linked in compatibility-report.md (an HQPI "burn without
frame lands in the wrong place" report) is worth checking against our build.
