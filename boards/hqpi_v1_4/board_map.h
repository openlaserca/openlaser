/*
  board_map.h - grblHAL pin map for the Cloudray HQPI V1.4

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  X/Y, laser and limit pins come from hqpi_pins.h: verified by continuity on a
  real board (docs/pinout.md). Z is virtual: no step/dir pins (see below).
*/

#include "board_config.h"
#include "hqpi_pins.h"

/* LO safety resistor (10k PA1 -> 3V3). Relaxed from #error to a warning on
   2026-11-10 (owner decision) after the early reset handler
   (src/openlaser/hqpi_reset.S) cut the post-reset float of PA1 from ~2.7 ms to
   ~3 us (SWD-measured). Remaining uncovered case: power-up with a blank or
   debugger-halted chip (bench/flashing only). The build warns, and $I reports
   it (openlaser_plugins.c). */
#if !defined(OPENLASER_COMPILE_TEST) && !defined(OPENLASER_BENCH_BUILD) && !HQPI_LASER_PULLS_FITTED
#warning "HQPI: LO safety resistor (10k PA1->3V3) not declared fitted: PA1 floats while the chip is blank or halted. See docs/safety.md."
#endif

#if N_ABC_MOTORS > 0 || N_GANGED
#error "HQPI V1.4 has only two stepper drivers (X, Y)."
#endif

/* All step and direction pins are on GPIOB, so the driver can update them
   with one port write each (GPIO_MAP mode).

   grblHAL needs N_AXIS >= 3, but the HQPI has no Z driver. Z is made VIRTUAL:
   its step/dir bit masks are 0, so step and direction writes never touch a
   pin for Z, and the driver leaves Z out of its pin table (OPENLASER_Z_VIRTUAL).
   No spare pins are needed. Z_*_PIN only satisfy macro syntax and are unused. */
#define OPENLASER_Z_VIRTUAL
#define Z_STEP_BIT              0
#define Z_DIRECTION_BIT         0

// ---- Step / direction outputs ------------------------------------------------
// HQPI_X_* / HQPI_Y_* name the board's DRIVERS ("X"/"Y" connectors).
// HQPI_SWAP_XY (board_config.h) puts the X AXIS on the stronger "Y" driver.
#define STEP_PORT               (void *)GPIOB
#define DIRECTION_PORT          (void *)GPIOB
#if HQPI_SWAP_XY
#define X_STEP_PIN              HQPI_Y_STEP_PIN      // PB8: "Y" connector driver (R360)
#define X_DIRECTION_PIN         HQPI_Y_DIR_PIN       // PB9
#define Y_STEP_PIN              HQPI_X_STEP_PIN      // PB6: "X" connector driver (R470)
#define Y_DIRECTION_PIN         HQPI_X_DIR_PIN       // PB7
#else
#define X_STEP_PIN              HQPI_X_STEP_PIN      // PB6
#define X_DIRECTION_PIN         HQPI_X_DIR_PIN       // PB7
#define Y_STEP_PIN              HQPI_Y_STEP_PIN      // PB8
#define Y_DIRECTION_PIN         HQPI_Y_DIR_PIN       // PB9
#endif
#define Z_STEP_PIN              0                    // unused: Z is virtual
#define Z_DIRECTION_PIN         0                    // unused: Z is virtual
#define STEP_OUTMODE            GPIO_MAP
#define DIRECTION_OUTMODE       GPIO_MAP

// ---- Driver enable: ONE shared HR4988 /ENABLE for X and Y (active low) -----
// Verified powered 2026-11-10 (hqpi_pins.h). grblHAL drives it from the X
// enable state; X and Y are always enabled/disabled together.
#define STEPPERS_ENABLE_PORT    (void *)GPIOC
#define STEPPERS_ENABLE_PIN     HQPI_DRV_EN_PIN      // PC15

// ---- Limit inputs (all on GPIOA: the driver reads them from one port) ------
#define LIMIT_PORT              (void *)GPIOA
#define X_LIMIT_PIN             HQPI_X_LIMIT_PIN     // PA4
#define Y_LIMIT_PIN             HQPI_Y_LIMIT_PIN     // PA3
#define Z_LIMIT_PIN             HQPI_NC_PA11_PIN     // PA11: verified NOT connected (dummy)
#define LIMIT_INMODE            GPIO_MAP

// ---- Laser (driver spindle 0: enable + PWM) --------------------------------
#define AUXOUTPUT0_PORT         (void *)GPIOA        // laser PWM -> PSU IN
#define AUXOUTPUT0_PIN          HQPI_LASER_PWM_PIN   // PA8 = TIMER0_CH0 (driver's PWM timer)
#define AUXOUTPUT1_PORT         (void *)GPIOA        // laser LO  -> PSU L (active low)
#define AUXOUTPUT1_PIN          HQPI_LASER_LO_PIN    // PA1

#if DRIVER_SPINDLE_ENABLE & SPINDLE_PWM
#define SPINDLE_PWM_PORT        AUXOUTPUT0_PORT
#define SPINDLE_PWM_PIN         AUXOUTPUT0_PIN
#endif
#if DRIVER_SPINDLE_ENABLE & SPINDLE_ENA
#define SPINDLE_ENABLE_PORT     AUXOUTPUT1_PORT
#define SPINDLE_ENABLE_PIN      AUXOUTPUT1_PIN
#endif

// ---- Shared HR4988 /RESET (not a grblHAL signal) ---------------------------
// Held LOW by early init; released HIGH by driver_setup() (OpenLaser addition).
#define HQPI_DRIVER_RESET_PORT  GPIOB
#define HQPI_DRIVER_RESET_PIN   HQPI_DRV_RESET_PIN   // PB11
