/*
  board_map.h - grblHAL pin map for the Cloudray HQPI V1.4

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  This file is intentionally incomplete. OpenLaser development rule #1:
  never invent hardware pin assignments. Each TODO below must be resolved by
  tracing the real V1.4 PCB and recording the evidence in docs/pinout.md.
*/

#include "board_config.h"

#if !HQPI_V1_4_PINMAP_VERIFIED
#error "HQPI V1.4 pin map is NOT verified. Complete docs/pinout.md, fill in boards/hqpi_v1_4/board_map.h and set HQPI_V1_4_PINMAP_VERIFIED=1. Refusing to build firmware that could drive unknown pins (laser!)."
#endif

#if N_ABC_MOTORS > 0 || N_GANGED
#error "HQPI V1.4 has no extra motor outputs (to be confirmed)."
#endif

// ---- Stepper outputs (X/Y on-board drivers, A4988-class: TODO verify part) --
// #define STEP_PORT               TODO
// #define X_STEP_PIN              TODO
// #define Y_STEP_PIN              TODO
// #define Z_STEP_PIN              TODO  // must be a pin that is NOT connected to anything
// #define STEP_OUTMODE            GPIO_MAP

// #define DIRECTION_PORT          TODO
// #define X_DIRECTION_PIN         TODO
// #define Y_DIRECTION_PIN         TODO
// #define Z_DIRECTION_PIN         TODO
// #define DIRECTION_OUTMODE       GPIO_MAP

// One shared or two separate driver ENABLE lines? A4988 /ENABLE is active-low.
// #define STEPPERS_ENABLE_PORT    TODO
// #define STEPPERS_ENABLE_PIN     TODO

// ---- Limit switches ---------------------------------------------------------
// TODO(hw): pins, pull-ups, NO/NC convention, optical vs mechanical endstops.
// #define LIMIT_PORT              TODO
// #define X_LIMIT_PIN             TODO
// #define Y_LIMIT_PIN             TODO
// #define Z_LIMIT_PIN             TODO  // likely unused
// #define LIMIT_INMODE            GPIO_MAP

// ---- Laser ------------------------------------------------------------------
// PWM must be on a timer channel. The current driver hard-codes TIMER0 CH0
// (PA8) for spindle/laser PWM - if the HQPI uses another pin the driver's
// PWM timer selection must be generalised first (see docs/compatibility-report.md).
// #define SPINDLE_PWM_PORT        TODO
// #define SPINDLE_PWM_PIN         TODO
// #define SPINDLE_ENABLE_PORT     TODO  // laser enable / TTL (L) line
// #define SPINDLE_ENABLE_PIN      TODO

// ---- Optional inputs (only if physically present) ---------------------------
// Water protection (WP), door/lid interlock, test-fire button, panel buttons:
// TODO(hw) - do not define until traced.
