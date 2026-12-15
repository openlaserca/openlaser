# Touch-screen UI: research and design choices

Researched 2026-12-14 for the Guition JC4880P443C display controller.
Mockup: [index.html](index.html). Context: [../skr-port-plan.md](../skr-port-plan.md).

## 1. What other laser controllers offer

### Per product

| Product | Controls found | Confidence |
|---|---|---|
| **Ruida RDC6445GZ panel** | Keys: Reset, Start/Pause, Laser (pulse), Stop/Esc, Auto focus, Menu, Frame, File, Origin, Power, Speed, Z/U (functions), Enter, step/continuous jog switch, X/Y arrows, Z, U. Screen: toolpath preview, progress bar, working time, XYZ position, state (Idle/Run/Pause/Finish), file dimensions, layer speed/power, file management. | Manual pages 26-28. Key names are inferred from the manual's descriptions (the key pictures did not come through as text). |
| **MKS DLC32 + TS35/TS24 screen** | Home page: Control, Sculpture (files), Tool; machine and work position; WiFi. Control: jog at 0.1 / 1 / 10 mm, High/Mid/Low speed, Home (`$H`), go to X0 Y0, set zero (`G92`), unlock (`$X`), cooling on/off (`M8`/`M9`), laser power toggle (`M3 S`). Start popup: Yes / Frame / Cancel. Running: progress, Pause/Start, Stop (with "Do you want to stop carve?"), feed/spindle/rapid adjust by 1 % or 10 %, elapsed time. | Read from the firmware source. No toolpath preview seen. |
| **LightBurn Laser + Move windows** | Start, Pause, Stop, Frame (bounding box), Rubber-band frame, Home, Go to Origin, Start From (current position / user origin / absolute), Job origin, jog arrows with Distance and Speed, Continuous Jog, Get Position, Move to Position, Saved Positions, Set / Clear Origin, Set Finish Position, Fire + Power, speed/power adjust during a job. | Official docs. |
| **ESP3D-WebUI (grbl, FluidNC)** | Jog, SD card list/upload/run, `$$` settings editor, user macros (label, icon, G-code or SD file). | Macro docs page; the rest from the Grbl_ESP32 wiki (search result). Laser test panel: not confirmed. |
| **FluidNC tablet UI** (ESP3D extension) | Position readouts (tap to move or set), `X=0` set zero, `>X0` go to zero, jog distances, Start, Pause, file selector, toolpath view, feed and spindle override, MDI (type G-code). | README and source. |
| **xTool** | Framing from the XCS app (rectangle or outline, model dependent; P2/P2S preview by camera instead). | Support article. On-device screen buttons **not confirmed**; a user report says the P2 shows elapsed time only. |
| **Creality Falcon2** | Frame button and Start/Pause button; runs files from a TF card. | Creality wiki. Screen menu **not confirmed**. |
| **Atomstack** | Optional offline touch screen; resume after power loss; positioning calibration. | A6 Pro manual. Button list **not confirmed**. |
| **Sculpfun** | Nothing found. | **Not confirmed.** |

### What is common

| Function | Ruida | MKS | LightBurn | Grbl web UIs |
|---|---|---|---|---|
| Jog arrows + step size | yes | yes | yes | yes |
| Start / Pause / Stop | yes | yes | yes | yes (tablet: Start / Pause) |
| Home | menu (not confirmed) | yes | yes | yes |
| Set origin / go to origin | yes / - | yes | yes | yes |
| Frame | yes | yes (at start) | yes | - |
| File list on the machine | yes | yes | Ruida only | yes |
| Live position | yes | yes | on request | yes |
| Progress | yes | yes | - | not checked |
| Override speed / power | yes | yes | yes | yes |
| Test fire / pulse | yes | yes | yes (diode only advised) | not confirmed |
| Toolpath preview | yes | not seen | yes | yes (tablet) |
| Remaining-time estimate | not confirmed | not seen | estimate before the job | not seen |

**On almost every product:** Start, Pause, Stop, jog with step sizes, Home,
set origin, Frame, a file list for offline running, live position.
**Where OpenLaser can do better:** preview with time estimate on the device,
remaining time while running, plain-language alarms, guarded test pulse.

### Two warnings from the research

- LightBurn's docs say its Fire button is for diode lasers and should never be
  used for a CO2 laser (invisible beam). Ruida CO2 panels do have a pulse key,
  used for mirror alignment. So test fire here is a short, bounded pulse,
  disabled by default, never a toggle.
- The MKS firmware frames with the laser on at low power (`M3 S5`). OpenLaser
  must frame with the laser off.

## 2. Job files and the SKR link

**Owner decisions (2026-12-14):** job files are kept on the screen's microSD
card (the machine will always be used with the screen). The owner asked for
jobs to run locally, as DSP controllers do.

**Design: copy, then run.** Start copies the file from the screen's card to the
SKR's SD card, then runs it there with `$F=`. The screen keeps its own copy for
preview, estimate and dates. A file already on the SKR (same name and size) is
not sent again.

- The running job no longer depends on the screen or the link, so a screen
  restart cannot stall it. Pause and Stop on the screen still need the link.
- Serial speed only affects the wait before the start: at 115200 baud (about
  11 KB/s) a 400 KB file takes about 40 s and a 5 MB raster about 8 minutes. A
  higher baud rate would shorten it (not checked on the LPC1768).
- Upload uses the grblHAL SD plugin's YModem support (`SDCARD_ENABLE 2`), which
  its README calls experimental. **Not proven over the second UART in MPG
  mode, or within the LPC1768's RAM: test this first.** The fallback is moving
  the SKR's card by hand; streaming from the screen is the last resort.
- Progress comes from `|SD:<percent>,<name>` in the status report.

About the link (from the grblHAL core source, to verify on the SKR 1.4):

- Pause, resume, stop and overrides work from the screen even while LightBurn
  streams over USB: real-time bytes from the second UART are accepted without
  the screen being in control.
- Jogging, macros, `$$`, upload and `$F=` need the screen to take control
  (grblHAL MPG mode). This is refused unless the machine is Idle or in Alarm,
  and USB input is ignored while the screen has control. A status-bar button shows
  who has it as an icon (monitor = this screen, PC = computer) and switches it
  when pressed (owner).
- A LightBurn USB job reports no percentage to the screen.
- The time estimate comes from the file and `$110/$111/$120/$121`.

**Streamed jobs still need a cutoff.** LightBurn jobs are fed line by line. In
the vendored core (`third_party/grbl/stepper.c`) only dynamic power (`M4`)
switches the laser off when motion ends, so an `M3` job that stops being fed
would probably leave the laser on with the head still. Test with the PSU
disconnected; add a stream-loss timeout in the SKR firmware.

### Bed size and units

- Bed size is `$130` / `$131` on the SKR, read with `$$`. Settings > Machine
  edits and saves it. It is a typed value: the board cannot measure the bed.
  Owner's machine: **600 x 400 mm**.
- Home corner is selectable in Settings > Machine (owner: must be
  configurable; **default back right**). It writes `$23` (homing direction, X and Y bits), asks first,
  and marks the machine not homed. It must match where the limit switches are
  and LightBurn's device origin. Motor direction (`$3`) has to be right first,
  and how grblHAL numbers machine positions for each corner (`$22` options) is
  to be checked on the board.
- Speeds: **mm/s by default**, mm/min selectable. Display only: G-code and `$`
  settings stay in mm/min.

### Lid and water-flow feedback

Today the lid switch and flow switch are wired in series: a fault stops the
laser but nothing says which one. Goal: keep that hardware chain (it must work
with no firmware) and also give the SKR **one sense input for each**.

- How to sense them depends on the switches and on the laser supply's circuit:
  a second switch contact, or an isolated (optocoupler) tap on each. Do not
  connect the supply's interlock wiring straight to a board pin. No pins chosen.
- Lid: grblHAL's safety door input. The job holds (resumable) instead of
  running on with no beam.
- Water: the grblHAL laser coolant plugin takes a "coolant ok" input and
  raises an alarm (job aborted) if it is missing after `M8` for `$378` seconds
  or lost while on. It is marked under development. Air assist would then use
  `M7`, so `M8` stays for water. Showing flow while idle may need a small
  firmware addition.
- A switch stuck "OK" cannot be seen from its level alone. Settings > Machine >
  Test the switches asks the user to open the lid and stop the pump, and ticks
  each one that changes.

## 3. Design choices

**Portrait 480x800.** It is the panel's native orientation and the vendor UI's,
so no rotation cost. A vertical stack gives fixed places for state (top),
work (middle), Pause/Stop and navigation (bottom). A 5:3 bed preview still
gets the full 460 px width.

**Touch sizes larger than 48 px.** The panel is about 217 pixels per inch, so
48 px is only 5.6 mm. The mockup uses 64 px minimum (7.5 mm) for secondary
controls, 88-96 px for jog, Pause and Stop. Body text is 17 px or more and
positions and state are 24-52 px; some secondary labels are 13-16 px
(1.5-1.9 mm), to be judged on the real panel.

**Home screen = Move.** Position, step size (0.1 / 1 / 10 / 100 / continuous),
3x3 jog pad with the jog stop in the middle, then eight macro buttons: Home,
To centre, Set origin, Go origin, Frame, Air, Unlock, Test pulse. No Z: the
machine is XY.

**Speed and power while running.** A job can use different settings for each
part, so the Job screen shows the ones in use now, the file's own values when
an override is on, and the next change.
- Source: the screen reads `F` and `S` from its copy of the file at the point
  the controller reports (`|SD:<percent>`). That point is where the file has been
  read to, slightly ahead of the head, so a change may show a moment early
  (to measure on the board).
- A LightBurn USB job has no file on the screen: it shows the speed and power
  from the status report (`FS:`), which is the actual speed, so it dips in
  corners.
- Raster engraving changes power pixel by pixel: show the part's maximum, not
  a flickering value.

**Boot screen.** Logo, version, then a short list that doubles as a status
check: controller link and state, machine settings, card, lid, water, test
pulse disabled. Then "Home now" or "Skip": **nothing moves without a press**.
If the screen restarts while the controller is already running a job, it skips
the logo, keeps PAUSE and STOP available and opens the job. Real boot time on
the ESP32-P4 is not known yet; show the list as fast as each item is ready.

**Stop and Pause.** Whenever the machine runs, holds, or has the door open, a
bar with PAUSE and STOP is pinned above the navigation on every screen, and
dialogs never cover it. STOP sends feed hold (`!`) at once: no confirmation
stands between the finger and the motion stopping. Only the second, permanent
step (abort, soft reset `0x18` after the hold) asks, with "Resume" first and
"Abort job" set apart from where STOP was. While jogging, the centre key and
STOP send jog cancel (`0x85`). The on-screen Stop is **not** an emergency stop;
keep the hardware switch.

**Test pulse (guarded).**
1. Off by default. Enabled in Settings > Safety by holding a button for 2 s.
2. Tapping it opens an arm dialog with a checklist; all items must be ticked.
3. Armed: red banner and frame on every screen, auto-disarm after 30 s of no
   use, and on leaving the Move screen, door open, alarm, or loss of control.
4. Hold to fire. The screen must send **self-ending pulses** (for example
   `M3 S… / G4 P0.1 / M5`, repeated while held), so a lost UART link or a
   crashed screen leaves the laser off within one pulse. Never "on at press,
   off at release". Exact command to be proven on the bench with the PSU
   disconnected.
5. Power capped (default 10 %), maximum hold 2 s per press.

**Start checklist.** On by default: material, lid and water, exhaust must be
ticked before a job starts. Owner: it can be turned off (Settings > Safety,
hold 2 s), and the setting is kept after a restart. Off still leaves one
"Start now" confirmation, so a stray touch cannot start a job. It does not
affect the lid or water interlocks, which block Start either way.

**Continuous jog** likewise sends short repeated `$J=` segments while held,
then `0x85` on release, so a lost release cannot run the head to the limit.

**Frame** moves with `$J=` around the job's bounding box: laser cannot fire and
the move can be cancelled.

**Macros** are label + G-code, edited on the device. Built-ins are locked.
A user macro that would turn the laser on (`M3`/`M4`) is refused, so the
pulse guard cannot be bypassed.

**Alarms** open a dialog with what happened in plain words, what to do, and the
one button that does it. The mockup covers hard limit, soft limit, door open
and lost link.

**Colour.** Dark theme. Green = start, yellow = pause/hold, red = stop/alarm,
amber = laser and power. State is always written as a word too.

## 4. Owner answers and open questions

Answered 2026-12-14: files on the screen's card; jobs to run locally; test
pulse wanted; lid and flow switches fitted in series, separate detection
wanted; bed 600 x 400 mm, settable on screen; home corner settable on screen, default back right;
both speed units, mm/s default.

Still open:

1. Which lid and flow switches are fitted, and how are they wired to the laser
   supply? (A photo of the wiring would do.)
2. Air assist: can the controller switch it (a relay)?
3. PIN on enabling the test pulse? Proposed: none, unless other people use the
   machine.
4. LightBurn over WiFi shares the serial link with the screen. Proposed: while
   it is streaming, the screen offers only Pause, Stop and overrides.
5. Rotary, camera or a motorised Z table planned? None are in the mockup.

## Sources

- Ruida RDC6445GZ manual: https://www.manualslib.com/manual/1601663/Rd-Rdc6445gz.html?page=26 (pages 26-31)
- MKS DLC32: https://github.com/makerbase-mks/MKS-DLC32 ; firmware UI source https://github.com/makerbase-mks/MKS-DLC32-FIRMWARE/tree/main/Firmware/Grbl_Esp32/src/mks
- LightBurn Laser window: https://docs.lightburnsoftware.com/2.1/Reference/LaserWindow/
- LightBurn Move window: https://docs.lightburnsoftware.com/2.1/Reference/MoveWindow/
- ESP3D-WebUI macros: https://esp3d.io/esp3d-webui/version_3x/documentation/macros/
- ESP3D for Grbl_ESP32: https://github-wiki-see.page/m/bdring/Grbl_Esp32/wiki/ESP3D-Web-UI-for-Grbl_ESP32 (mirror, seen as a search result only)
- FluidNC tablet UI: https://github.com/MitchBradley/WebUI-tablet-extension
- xTool framing: https://support.xtool.com/article/2067 ; P2 elapsed time: a community post that appeared in search results (exact page not confirmed)
- Creality Falcon2: https://wiki.creality.com/en/laser-engraver/creality-falcon2-series-troubleshooting/press-the-preview-button-to-start-the-engraving
- Atomstack A6 Pro manual: https://www.manualslib.com/manual/3280626/Atomstack-A6-Pro.html?page=25
- grblHAL SD plugin: https://github.com/grblHAL/Plugin_SD_card
- grblHAL laser plugins (coolant monitor): https://github.com/grblHAL/Plugins_laser
- Board: https://www.cnx-software.com/2025/08/12/4-3-inch-touch-display-board-features-single-esp32-p4-esp32-c6-module-supports-camera-and-speakers/
