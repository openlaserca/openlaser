/*
  hqpi_pins.h - Cloudray HQPI V1.4 verified pin assignments (single source of truth)

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Every assignment here was verified by owner continuity measurement on a
  real V1.4 board on 2026-11-09, with the MCU orientation check passed.
  Evidence: docs/pinout.md. Do not add anything here that is not verified.

  Plain C: no grblHAL dependencies, so the early-init code and the bring-up
  image can use it too.
*/

#ifndef OPENLASER_HQPI_PINS_H
#define OPENLASER_HQPI_PINS_H

/* ---- Host serial (via WCH CH341F USB-UART bridge) ---------------------- */
#define HQPI_UART_TX_PORT       GPIOA   /* PA9  = USART0_TX, pkg 30 */
#define HQPI_UART_TX_PIN        9
#define HQPI_UART_RX_PORT       GPIOA   /* PA10 = USART0_RX, pkg 31 */
#define HQPI_UART_RX_PIN        10

/* ---- Laser (through TI SN74LVC2G17, non-inverting, 5 V) ---------------- */
/* LO goes to the MYJG-60W PSU "L" input: ACTIVE LOW. Laser OFF = PA1 HIGH. */
#define HQPI_LASER_LO_PORT      GPIOA   /* PA1, pkg 11 */
#define HQPI_LASER_LO_PIN       1
#define HQPI_LASER_LO_OFF_LEVEL 1
/* PWM goes to PSU "IN". Zero power = PA8 LOW. PA8 = TIMER0_CH0. */
#define HQPI_LASER_PWM_PORT     GPIOA   /* PA8, pkg 29 */
#define HQPI_LASER_PWM_PIN      8
#define HQPI_LASER_PWM_OFF_LEVEL 0

/* ---- Stepper drivers (2 x HR4988, 1/16 microstep strapped) -------------- */
#define HQPI_X_STEP_PORT        GPIOB   /* PB6, pkg 42 */
#define HQPI_X_STEP_PIN         6
#define HQPI_X_DIR_PORT         GPIOB   /* PB7, pkg 43 */
#define HQPI_X_DIR_PIN          7

#define HQPI_Y_STEP_PORT        GPIOB   /* PB8, pkg 45 */
#define HQPI_Y_STEP_PIN         8
#define HQPI_Y_DIR_PORT         GPIOB   /* PB9, pkg 46 */
#define HQPI_Y_DIR_PIN          9

/* Shared /ENABLE of BOTH HR4988s: PC15, active low. Verified powered
   2026-11-10: with PC15 LOW and PC14 HIGH, both the X and the Y driver hold
   and step; with PC14 LOW and PC15 HIGH the Y driver stays disabled (its
   pin 2 reads 3.3 V). An earlier continuity reading of PC14 -> Y pin 2 was a
   mis-probe. One enable for both axes: they are always enabled together. */
#define HQPI_DRV_EN_PORT        GPIOC   /* PC15, pkg 4: /ENABLE (both), active low */
#define HQPI_DRV_EN_PIN         15

/* PC14 (pkg 3): function UNKNOWN. Not the Y enable (see above). Left as an
   input (reset default) and never driven. TODO: trace. */

/* Shared /RESET of both HR4988s: active low. Held LOW (drivers in reset)
   from early init until the motion firmware releases it. */
#define HQPI_DRV_RESET_PORT     GPIOB   /* PB11, pkg 22 */
#define HQPI_DRV_RESET_PIN      11

/* ---- Limit inputs (about 10 kOhm pull-up to 3V3, ~0.9 kOhm series) ---- */
/* Idle HIGH; the switch/sensor pulls LOW. (Earlier PB14/PB15 readings of
   ~22 kOhm were pull-up-chain artefacts: LX/LY read 0.9 kOhm to PA4/PA3.) */
#define HQPI_X_LIMIT_PORT       GPIOA   /* PA4, pkg 14 */
#define HQPI_X_LIMIT_PIN        4
#define HQPI_Y_LIMIT_PORT       GPIOA   /* PA3, pkg 13 */
#define HQPI_Y_LIMIT_PIN        3

/* Motor current reference: HR4988 REF (pin 17) of BOTH drivers <- PA5 = DAC1_OUT.
   Calibrated powered 2026-11-10: REF follows PA5 directly (DAC 0 / 1000 /
   3300 mV -> REF 5 mV / 1.0 V / 3.3 V). Current limit I = VREF / (8 x Rsense);
   X Rsense ~0.47R (max ~0.88 A), Y ~0.36R (max ~1.15 A), Rsense from markings.
   Driven LOW (zero current) by early init until the firmware sets the DAC. */
#define HQPI_DRV_VREF_PORT      GPIOA   /* PA5, pkg 15 */
#define HQPI_DRV_VREF_PIN       5

/* ---- Status LED (on-board 0603) ------------------------------------------ */
/* PB0 (pkg 18) -> LED, ACTIVE LOW (other end to 3V3). Verified powered
   2026-11-10: lit while PB0 held LOW, dark while HIGH (PB1/PB2 tested first:
   neither lights it). Driving PB0 does NOT disturb the CH341: 86/86 serial
   request/replies over 12 s with the LED heartbeat pulsing PB0. Original
   Cloudray behaviour (owner): solid when ready, blinking while engraving.
   Status indicator only, never a laser-safety indicator. */
#define HQPI_STATUS_LED_ENABLE  1
#define HQPI_STATUS_LED_PORT    GPIOB   /* PB0, pkg 18 */
#define HQPI_STATUS_LED_PIN     0
#define HQPI_STATUS_LED_ON_LEVEL 0      /* active low (verified powered) */

/* ---- Not connected (verified) ------------------------------------------ */
/* PA11/PA12 (native USB) and PD0/PD1 (no crystal) are not connected. */
#define HQPI_NC_PA11_PIN        11      /* used as the dummy Z limit input */

#endif
