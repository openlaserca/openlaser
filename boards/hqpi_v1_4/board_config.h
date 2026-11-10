/*
  board_config.h - Cloudray HQPI V1.4: grblHAL feature switches and defaults

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Included from the driver's my_machine.h (driver side only: grblHAL's core
  does NOT include it, so factory DEFAULT_* values live in platformio.ini).

  Hardware facts (all verified 2026-11-09, evidence in docs/pinout.md):
    - MCU GD32F303CCT6, no crystal -> clocked from IRC8M (system_gd32f30x_irc8m.c)
    - Host link: CH341F USB-UART -> USART0 PA9/PA10. NO native USB CDC.
    - Laser LO (PA1) is wired to the MYJG-60W PSU "L" input: ACTIVE LOW.
    - Laser PWM on PA8 (TIMER0_CH0) -> PSU "IN".
    - 2 x HR4988, 1/16 microstep (strapped), per-axis /ENABLE.
*/

#ifndef OPENLASER_HQPI_V1_4_BOARD_CONFIG_H
#define OPENLASER_HQPI_V1_4_BOARD_CONFIG_H

#undef BOARD_NAME
#ifdef OPENLASER_BENCH_BUILD
#define BOARD_NAME "Cloudray HQPI V1.4 BENCH (no laser PSU!)"
#else
#define BOARD_NAME "Cloudray HQPI V1.4"
#endif

/* ---- Build gates (see board_map.h) ----------------------------------------
   HQPI_LASER_PULLS_FITTED: set to 1 once the LO safety resistor is fitted:
     10k PA1 -> 3V3 (docs/safety.md). Without it the real build still
     compiles (warning; reported in $I): the early reset handler keeps the
     post-reset float to ~3 us; only a blank/halted chip leaves PA1 floating. The PWM pull-down on PA8 is
     already on the board (verified powered 2026-11-10: PA8 reads LOW even
     with the MCU's internal pull-up on, so an external pull-down <= ~15k
     holds PWM at zero during reset). PA1 has no pull (verified the same day).
   A build with OPENLASER_COMPILE_TEST bypasses the gate. Such a build is for
   checking compilation only and must never be flashed. */
#ifndef HQPI_LASER_PULLS_FITTED
#define HQPI_LASER_PULLS_FITTED  0
#endif

/* ---- Axis-to-driver assignment ------------------------------------------
   The two HR4988s have different sense resistors (docs/hardware.md, photo
   evidence in docs/probing): the driver behind the "X" connector has R470
   (0.47 ohm, max ~0.88 A), the one behind "Y" has R360 (0.36 ohm, ~1.15 A).
   HQPI_SWAP_XY 1 gives the X AXIS the stronger driver: the X motor plugs into
   the board's "Y" connector and the Y motor into the "X" connector. Step/dir
   pins and the $140/$141 current limits follow. Limit inputs stay LX = X axis,
   LY = Y axis (wire each axis's switch to its own input). Default 0 =
   connectors used as labelled. */
#ifndef HQPI_SWAP_XY
#define HQPI_SWAP_XY 0
#endif

/* ---- Host serial speed ------------------------------------------------------
   921600 baud (the stock Cloudray firmware's rate, owner 2026-11-10). 115200
   was measured to keep up at 100 mm/s but the machine stuttered ("thinking")
   on raster at 300 mm/s. CH341 supports up to 2 Mbaud; USART0 on the 120 MHz
   APB2: BAUD register (120 MHz + 460800) / 921600 = 130 = 0x82 (USARTDIV
   8.125) -> 923 077 baud, +0.16 %. The CH341 (12 MHz / 13) lands on the same
   923 077, so the two ends match almost exactly.
   LightBurn's device baud rate must be set to the same value. */
#ifndef DRIVER_SERIAL_BAUD
#define DRIVER_SERIAL_BAUD 921600
#endif

/* ---- Feature switches: only what the board physically has --------------- */
#ifdef USB_SERIAL_CDC
#error "HQPI V1.4 has no native USB: the host link is the CH341 on USART0. Do not define USB_SERIAL_CDC."
#endif
#define PROBE_ENABLE            0
#define COOLANT_ENABLE          0
#define SAFETY_DOOR_ENABLE      0
#define CONTROL_ENABLE          0   /* no reset / feed-hold / cycle-start inputs wired */
#define SPINDLE0_ENABLE         SPINDLE_PWM0_NODIR   /* laser: enable (LO) + PWM, no direction */

/* ---- Factory defaults ------------------------------------------------------
   NOT here: grblHAL's core settings code does not include this file, so
   DEFAULT_* values must be global build flags. They live in platformio.ini
   ([hqpi] build_flags): laser mode $32=1, laser enable invert $16 bit 0
   (LO active low), PWM 20 kHz, S0..S1000, limits inverted ($5=7).
   The LO polarity is additionally enforced at runtime
   (src/openlaser_grbl/openlaser_plugins.c). */

/* HR4988 /ENABLE is active low. grblHAL's default already inverts the enable
   signals (DEFAULT_ENABLE_SIGNALS_INVERT_MASK = all axes), i.e. active low. */

/* TODO (next feature): motor current. Both HR4988 REF pins are driven by
   PA5 = DAC1_OUT. Early init holds PA5 LOW = ZERO motor current, so the motors
   have no torque until the firmware programs the DAC from a current setting.
   Plan: grblHAL's standard per-axis $140 (X) / $141 (Y) in mA. With one shared
   DAC, the firmware can set only one VREF (X runs ~77 % of Y's current because
   of the different sense resistors). PA4 (DAC0) is NOT free: it is the X limit input. */

/* Limit polarity ($5) and homing ($22) are left at grblHAL defaults on purpose:
   the endstops' real behaviour is confirmed on the machine first. Inputs idle
   HIGH (board pull-ups); the switch/sensor pulls LOW. */

#endif
