# OpenLaser on BTT SKR 1.3 / 1.4: plan

Status: **plan, nothing built yet** (2026-12-14; job-file design updated 2026-12-15). Owner goal: a full laser
controller on SKR 1.3 / 1.4 (LPC1768) with A4988, TMC2130 and TMC2209 drivers
(all microstep settings), a touch screen for offline control (jog, home,
frame, run jobs that are stored on the screen's microSD card), USB and WiFi connection to LightBurn, and
Bambu-style self-tuning: smooth corners, fast moves, resonance compensation.

Same rules as the HQPI work: no invented pins (every pin from the grblHAL map
or BTT schematic, checked on the board), laser circuit disconnected during
bring-up, one subsystem at a time, licences checked, verified facts kept
apart from assumptions.

## Owner decisions (2026-12-14)

- Tuning "probe" = **accelerometer self-tune** (no Z focus probe for now).
- Boards: owner has a **plain SKR 1.4 (LPC1768, not Turbo)** and an
  **SKR 1.3**; build first whichever has the better reason (below).
- Drivers: **TMC2209 first**, then A4988 and TMC2130.
- Screen: owner proposed the **Guition JC8048F550C** (5.0" 800x480 IPS,
  capacitive touch, ESP32-S31). Assessment below; not decided yet.

### Job files and the SD card (decided 2026-12-15)

This replaces the earlier idea of running files straight from the SKR's own
card with the screen as a remote control.

- **Files live on the screen's microSD card.** The machine will always be used
  with the screen, so that is the single place to add, sort, preview and delete
  files. The screen keeps name, size, date, preview and time estimate.
- **Jobs run locally on the controller**, as on a DSP controller: pressing
  Start **copies the file from the screen's card to the SKR's SD card**, then
  runs it there with `$F=`. A file already on the SKR (same name and size) is
  not sent again. A running job then no longer depends on the screen or the
  link, so a screen restart cannot stall it. Pause and Stop from the screen
  still need the link; LightBurn over USB keeps working as before.
- **Upload path:** the grblHAL SD plugin's YModem upload (`SDCARD_ENABLE 2`),
  which its README calls experimental. **Not proven over the second UART in MPG
  mode, or within the LPC1768's 64 KB RAM. Test this before building the rest.**
  Fallbacks, in order: raise the UART baud rate; copy files to the SKR's card
  by hand; stream the file from the screen (last resort, because a stalled
  stream leaves the machine waiting mid-job).
- **Time cost:** at 115200 baud (about 11 KB/s) a 400 KB file takes about 40 s
  to copy and a 5 MB raster about 8 minutes. Only the wait before the start is
  affected, not the job.
- **Progress** comes from `|SD:<percent>,<name>` in the status report. `$F`
  lists names and sizes only, so dates come from the screen's own card.
  A LightBurn job over USB gives no percentage.
- **Real-time commands** (feed hold, resume, reset, overrides, jog cancel,
  safety door) are accepted from the second UART even when the screen is not in
  control. Line commands (`$J=`, `$$`, `$F=`, macros, upload) need the screen to
  take control (MPG mode), which is refused unless the machine is Idle or in
  Alarm. USB input is ignored while the screen has control. Checked in the
  vendored core (`third_party/grbl/stream.c`); to be confirmed on the SKR.
- **Stream-loss cutoff needed.** In the vendored core only dynamic power (`M4`)
  switches the laser off when motion ends. A streamed `M3` job that stops being
  fed would probably leave the laser on with the head still. Add a stream-loss
  timeout in the SKR firmware and test it with the laser supply disconnected.

Other owner decisions for the screen (2026-12-15), shown in the UI mockup
(`docs/ui-mockups/`, live demo on the project site):

- Bed size is typed on the screen and saved to `$130` / `$131` (the board
  cannot measure it). Reference machine: 600 x 400 mm.
- Home corner is selectable on the screen and writes `$23`; **default back
  right**. It must match the limit switches and LightBurn's device origin.
- Speeds in **mm/s** by default, mm/min selectable (display only; G-code stays
  in mm/min).
- Lid and water-flow switches stay in the hardware chain and also get one
  sense input each, so the screen can say which one failed (grblHAL safety door
  input and the laser coolant plugin, which is marked under development). See
  `docs/ui-mockups/wiring.html`.
- Guarded test pulse (off by default, arming, hold-to-fire, low power cap) and a
  start checklist that is on by default but can be switched off.

### Which board first: SKR 1.4

Both use the same LPC1768 at 100 MHz, so motion performance is the same.
Proposed order: SKR 1.4 first, because the grblHAL 1.4 (Turbo) map already
defines per-driver TMC UART/SPI pins, which is what TMC2209 needs; the
display controller needs a spare UART, and the 1.4's WiFi header is the
candidate (to verify on the schematic). The SKR 1.3 follows: grblHAL has a
map for it, but its TMC2209 wiring is to be checked first.

### Screen candidate: Guition JC8048F550C (ESP32-S31)

Read from the listing (2026-12-14): "5.0-inch ESP32-S31 Display Development
Board with 800*480 IPS Capacitive Touch", brand GUITION, model JC8048F550C,
about C$52-57.

- Fits the architecture well: the screen comes with its own MCU, WiFi and
  touch already integrated (the display controller box in the diagram).
- ESP32-S31 (Espressif datasheet): two RISC-V cores at up to 320 MHz,
  512 KB SRAM, in-package PSRAM 16 or 32 MB, Wi-Fi 6, Bluetooth 5.4.
  Plenty for an LVGL UI, the TCP bridge and resonance analysis.
- Risks: the ESP32-S31 is brand new (just in mass production; datasheet
  still preliminary). ESP-IDF support is announced; Arduino support and LVGL
  drivers for this exact board are unverified. No schematic for this board
  found yet: free GPIOs (UART to the SKR, SPI for an ADXL345) are unknown.
  800x480 RGB panels usually use most GPIOs.
- Lower-risk sibling: Guition **JC8048W550** (same 5" 800x480 format,
  ESP32-S3, widely used with LVGL; its manual lists a 4-pin JST 1.25
  +5V/TX/RX/GND serial header). Same UI code either way (LVGL), so starting
  on the S3 and moving to the S31 later is possible.

### Screen candidate 2: Guition JC8048Q350 (not recommended unverified)

Listing (2026-12-14): "GUITION HMI interface screen 5.0 inch capacitive
touch IPS ... 800x480 400MHz", model JC8048Q350, about C$28-34; variants
without touch / capacitive / "no touch with wifi" / "capacitive with wifi".

- The chip is not named anywhere. The linked user manual (19 pages, images
  only) is Guition's generic text in many languages: "single-core MCU with
  integrated Wi-Fi and Bluetooth", programmable with Arduino / ESP-IDF /
  MicroPython, CH340 USB, 5 V 1 A. It does not match the listing (400 MHz,
  WiFi as an option), so it says nothing reliable about this board.
- 400 MHz with WiFi as a separate option suggests an ESP32-P4 (400 MHz, no
  radio of its own) with an optional radio chip, but that is a guess, not
  verified.
- One buyer review says the no-touch version could not be programmed.
- Verdict: not a candidate until the chip and the UART header are confirmed
  (photo of the board, or the seller's schematic / download page).

### Screen candidate 3: Guition JC4880P443C (ESP32-P4 + ESP32-C6) - best fit so far

Listing (2026-12-14): "4.3-inch IPS capacitive screen (480 * 800)
development board supports ESP32-P4/ESP32-C6", model JC4880P443C_I_W, about
C$40-46, 900+ sold, 4.9 stars (66 reviews). Details from CNX Software
(2025-08-12) and the EspControl project page:

- ESP32-P4 (Espressif: dual-core RISC-V up to 400 MHz with FPU) on a Guition
  module with 32 MB PSRAM and 16 MB flash; ESP32-C6 for Wi-Fi 6 / BLE.
- 4.3" 480x800 IPS, capacitive touch, MIPI-DSI.
- **4-pin UART connectors for UART0 and UART1** (link to the SKR), a 4-pin
  RS-485 connector, a UART debug port.
- **26-pin 2.54 mm GPIO header** with SPI / I2C (ADXL345 for self-tuning).
- microSD slot, two USB-C ports, 5 V via USB-C, battery input; camera and
  audio connectors (not needed).
- Software: ESP-IDF, LVGL, SquareLine Studio; ESPHome support exists.

Seller's "Development Board Introduction" (owner screenshot, 2026-12-14):
ESP32-P4 at **360 MHz** dual-core RISC-V, ESP32-C6 for Wi-Fi 6 / Bluetooth 5,
32 MB PSRAM in the chip package, 16 MB flash on the module, 768 KB L2MEM,
interfaces SPI, I2S, I2C, LED PWM, MCPWM, RMT, ADC, UART, TWAI, and
**"supports USB OTG 2.0 HS"** at board level; SD card over SDIO 3.0.

**Schematic** (seller package `JC4880P443C_I_W.zip`, 5-Schematic/
JC4880P443_V1.0, read 2026-12-14; package kept outside the repo):

- Two USB-C ports: "Full speed USB" (USB2, P4 USB1P1 pins) and "High speed
  USB" (USB3, ESP_USB pins = the P4's USB 2.0 OTG HS). Both have 5.1 kOhm
  CC pull-downs (device-style) and **both VBUS pins sit directly on the
  same net USB5V_IN** (no switch, no current limit).
- CN2 "INPUT" (MX1.25 4-pin): VIN, UART0_TXD (TX0_BOOT), UART0_RXD, GND.
  VIN reaches USB5V_IN through an AO3401 P-MOSFET (reverse protection) and
  an SMBJ6.0CA TVS.
- So whatever powers USB5V_IN (either USB-C port or CN2 VIN) also puts 5 V
  on the other USB-C port's VBUS: **the FYSETC sensor will be powered** in
  the High-speed port while the board is powered from the other port or CN2.
- Power path: USB5V_IN -> IP5306 (battery charger/boost) -> VOUT-BAT ->
  1 A fuse -> VCC5V -> TLV62569 3.3 V regulator.
- J5 (4-pin): USB5V_IN, TX1, RX1, GND; UART1 is **also wired to an RS-485
  transceiver (MAX485, auto-direction) through 0 Ohm resistors**: its
  receiver output drives RX1, so J5 cannot be used as a plain TTL UART
  without removing R70. UART0 (CN2) prints the boot log. Use neither for
  the SKR link.
- JP1 26-pin header: 3.3 V, 5 V (VCC5V), GND, P4 GPIO28-35 and GPIO49-52
  (12 free GPIOs, 3.3 V), ES_I2C SDA/SCL, and ESP32-C6 UART0 / IO9 /
  CHIP_PU. **SKR link: a UART on two of these GPIOs** (3.3 V on both sides,
  no level shifting). Exact pin numbers to read from the PDF before wiring.

Fits every role in the architecture: touch UI, WiFi bridge for LightBurn,
accelerometer host with FPU for the analysis. To verify on the board: header
pinout (no public schematic found), touch controller, how the C6 is
connected (Wi-Fi goes through it), and the P4 chip revision: EspControl notes
that boards with P4 revision < v3.0 and v3.x need different display
firmware and different C6 Wi-Fi images, so the firmware must check the
revision.

## Verified facts (sources checked 2026-12-14)

| Fact | Source |
|---|---|
| grblHAL has an LPC176x driver, actively maintained (last commit 2026-12-12), GPLv3-or-later (Terje Io) | github.com/grblHAL/LPC176x |
| Board maps exist for **BTT SKR 1.3** (`BOARD_BTT_SKR_13`) and **SKR 1.4 Turbo** (`BOARD_BTT_SKR_14_TURBO`); **no map for the plain SKR 1.4** | `src/my_machine.h`, `src/boards/` |
| SKR 1.4 Turbo map: X step P2.2 / dir P2.6 / en P2.1; Y P0.19 / P0.20 / P2.8; Z P0.22 / P2.11 / P0.21; limits X P1.29, Y P1.28, Z P1.27; probe P0.10; spindle PWM P2.5 (bed MOSFET) or P2.4; SD on SPI1, CS P0.6 | `btt_skr_1.4_turbo_map.h` |
| Trinamic pins in that map: SPI (TMC2130/5160) MOSI P1.17, MISO P0.5, SCK P0.4, CS X P1.10 / Y P1.9 / Z P1.8; UART (TMC2209) on the same per-driver pins | same file |
| Options in the driver: `TRINAMIC_ENABLE` (2130/2209/5160...), `SDCARD_ENABLE` (onboard slot on SKR 1.3/1.4T), `USB_SERIAL_CDC` (default on), `MPG_ENABLE`, `KEYPAD_ENABLE`, `LB_CLUSTERS_ENABLE` (LightBurn clusters), `BLUETOOTH_ENABLE` | `my_machine.h` |
| No network stack on LPC176x; the 1.4 Turbo map has a "WiFi port" UART (serial 3) | same |
| grblHAL core has 3rd-order (jerk / S-curve) acceleration (`G187`, jerk settings; disabled for jog/probe) | core changelog |
| grblHAL core has **no input shaping** (no match for shaping/shaper in the changelog or our pinned core) | core changelog, `third_party/grbl` |
| No grblHAL graphical TFT plugin in the official plugin list | github.com/grblHAL/plugins |
| LightBurn connects to GRBL over **Ethernet or WiFi/TCP** | docs.lightburnsoftware.com, "GRBL Network Connection" |
| MKS TS24-R is documented by Makerbase as the screen for the **MKS DLC32** (ESP32 laser board), via EXP1/EXP2 ribbon cables: a "dumb" SPI display driven by the main board | Makerbase TS24-R manual |
| grblHAL SD plugin: `$F` lists name and size only (no date); `$F=` runs a file; `$FD=` deletes; YModem upload with `SDCARD_ENABLE 2` is experimental | grblHAL Plugins_SD_card README |
| MPG (second UART) stream: real-time bytes are accepted even when not in control; line commands need control | `third_party/grbl/stream.c` |
| MKS TFT32 is a self-contained screen with its own MCU that talks G-code over UART; BTT's open TouchScreenFirmware (GPLv3) has an MKS_TFT32 target, but it speaks Marlin, not grbl | BTT TouchScreenFirmware README, reprap.org Tft32 |

## To verify (do not assume)

- Plain SKR 1.4 uses the same pins as the 1.4 Turbo (same PCB, LPC1768 vs
  LPC1769): check against BTT's SKR 1.4 schematic and on the board before
  using the Turbo map. Clock: 100 MHz instead of 120 MHz.
- SKR 1.3 map contents and its TMC2209 UART wiring (jumpers).
- Building the LPC176x driver under PlatformIO (the upstream project may
  target another IDE).
- SKR bootloader: flashing by `firmware.bin` on the SD card (no SWD needed);
  confirm the app offset the driver builds for, and keep the stock
  `firmware.bin` as the backup.
- YModem upload from the screen to the SKR's SD card over the second UART in
  MPG mode, and its RAM use on the LPC1768 (see "Job files and the SD card").
- Stream-loss cutoff: what the laser does when a streamed `M3` job stops
  being fed.
- Plain SKR 1.4 inputs for the lid and water-flow sense, and the safety door
  and coolant plugin behaviour on the LPC176x driver.
- Laser output levels: the SKR outputs are 3.3 V logic or low-side MOSFETs;
  the laser PSU inputs (IN/PWM, L) need a buffer or level shifter with
  defined reset-state pulls. Choose and document the circuit before wiring.

## Architecture (recommended)

```
 LightBurn --USB--> SKR 1.3/1.4 (grblHAL LPC176x + OpenLaser)  --> drivers, laser PSU
                          ^ UART (second stream / MPG)               SD card (onboard)
                          |
          Display controller: Guition JC4880P443C (ESP32-P4 + C6, 4.3" touch)
          - its own microSD holds the job files; Start copies the file to the
            SKR's SD card (YModem, to be proven) and the SKR runs it locally
          - touch UI: status, jog, home, frame, files, start/pause/stop, overrides
          - WiFi: TCP bridge so LightBurn can connect over the network
          - optional: ADXL345 for one-button resonance calibration
```

Why the screen gets its own ESP32 instead of running on the SKR:

- The LPC1768 has 64 KB RAM, no FPU, and already runs step generation at up
  to ~40 kHz plus USB, SD and Trinamic. A touch UI (LVGL needs tens of KB of
  RAM plus frame buffers) on the same chip risks step timing, which matters
  more than anything else here.
- It also gives WiFi (the LPC1768 has none) and an FPU for on-device
  resonance analysis.
- Earlier plan (superseded by the screen choice above): one firmware for
  several small SPI screens (TS24-R, bare ILI9341). The MKS TFT32 has its own
  MCU (STM32) and would need its own port of the UI (a later, separate target).

Alternative considered: MKS DLC32 (ESP32 laser board, the TS24-R's native
board, WiFi built in). Simpler for the screen, but its drivers are plug-in
A4988/TMC sockets without per-driver UART/SPI lines, and ESP32 step rates are
lower. Kept as an option, not the plan.

## Phases (each ends with a tested, tagged build)

1. **Base port, bench only.** Add grblHAL LPC176x as a vendored driver like
   the GD32 one; builds for SKR 1.3 and SKR 1.4 (Turbo map after the pin
   check); USB CDC; steps/dir/enable, limits, homing on a test motor. Port the
   OpenLaser layer: M3 no-sync patch, watchdog + fault handler forcing the
   laser off, status LED, laser defaults ($32=1). Laser outputs not wired.
2. **Drivers.** One build per driver type: A4988 (microsteps by jumpers;
   firmware only needs $100/$101), TMC2209 (UART; microsteps, current,
   StealthChop/SpreadCycle per axis via $ settings), TMC2130 (SPI, same
   settings). Check each on the bench.
3. **Laser interface.** Buffer / level-shifter circuit, safe reset state,
   PWM pin and frequency, door / water-flow interlock inputs, air-assist
   output. Tested with the laser PSU disconnected, then with the mA pot at
   zero, as on the HQPI.
4. **SD card jobs on the SKR.** grblHAL SD plugin on the onboard slot. From the
   console first: YModem upload of a test file over the second UART (MPG
   mode), then `$F=` run, pause and stop. This is the gate for the screen's
   copy-then-run design; if upload fails, decide on the fallbacks before
   phase 5. Add the stream-loss laser cutoff here.
5. **Display controller.** ESP32-P4 firmware: LVGL UI as in the mockups
   (`docs/ui-mockups/`), file browser on its own microSD, copy-then-run to the
   SKR, jog and macros through MPG mode, plain-language alarms; WiFi TCP bridge
   for LightBurn (USB stays the recommended link for dense raster jobs).
6. **Motion quality.** Junction deviation, jerk (S-curve) settings, the
   resonance app, overscan from the speed-range check.
7. **One-button calibration.** The display controller reads the
   accelerometer, runs the sweeps through the SKR, analyses them (same
   method as tools/resonance) and offers the settings on screen.
   Sensor (owner, 2026-12-14): the FYSETC PIS (RP2040 + ADXL345, USB-C),
   already running the OpenLaser streamer firmware (USB CDC, binary frames).
   Preferred: plug it into the screen's "High speed USB" USB-C port with the
   ESP32-P4 as USB host (ESP-IDF has a CDC-ACM host driver), so the sensor
   and its firmware stay unchanged. Schematic: that port's VBUS is the
   board's 5 V input net, so the sensor is powered (see the schematic notes
   above). Still to test with the real board. Fallbacks: the PC
   app as today, or a bare ADXL345 module on the 26-pin header (SPI).
8. **Input shaping in firmware.** Not in grblHAL today: new work in the
   step generator, with laser power following the shaped position. Largest
   and riskiest item; CPU budget on the LPC1768 to be measured first.
   Last, once everything else works.

## Licences

grblHAL core and LPC176x driver: GPLv3-or-later (compatible with OpenLaser).
LVGL (if used for the UI): MIT. BTT TouchScreenFirmware: GPLv3. Each to be
re-checked and recorded in THIRD_PARTY.md when it is actually brought in.
