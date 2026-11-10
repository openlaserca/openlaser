/*
  hqpi_status_led.h - status LED patterns (PB0), shared by bring-up and grblHAL

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  The LED shows what the FIRMWARE is doing, not whether the laser is firing.
  It works with the laser and motors disconnected. It is not a safety indicator.
  Modelled on the original Cloudray behaviour (solid when ready, blinking
  while engraving):

    Ready     solid on                  booted, idle, waiting for a job
    Run       blink, 4 Hz               engraving / jogging / homing
    Hold      slow blink, 1 Hz          feed hold (paused)
    Alarm     short flash once a second alarm / e-stop (limit hit, homing needed...)
    Frozen    stuck on or off           firmware not running or hung
*/

#ifndef OPENLASER_HQPI_STATUS_LED_H
#define OPENLASER_HQPI_STATUS_LED_H

#include <stdint.h>
#include <stdbool.h>
#include "gd32f30x.h"
#include "hqpi_pins.h"

typedef enum {
    OL_LED_IDLE = 0,
    OL_LED_RUN,
    OL_LED_HOLD,
    OL_LED_ALARM
} ol_led_mode_t;

static inline bool ol_led_pattern(ol_led_mode_t mode, uint32_t ms)
{
    switch(mode) {
        case OL_LED_RUN:   return (ms % 250U)  < 125U;
        case OL_LED_HOLD:  return (ms % 1000U) < 500U;
        case OL_LED_ALARM: return (ms % 1000U) < 150U;
        case OL_LED_IDLE:
        default:           return true;
    }
}

#if HQPI_STATUS_LED_ENABLE
/* Atomic set/reset (BOP/BC): safe alongside the stepper ISR's writes to GPIOB. */
static inline void ol_led_write(bool on)
{
    if(on == (HQPI_STATUS_LED_ON_LEVEL != 0))
        GPIO_BOP(HQPI_STATUS_LED_PORT) = 1U << HQPI_STATUS_LED_PIN;
    else
        GPIO_BC(HQPI_STATUS_LED_PORT) = 1U << HQPI_STATUS_LED_PIN;
}
#else
static inline void ol_led_write(bool on) { (void)on; }
#endif

static inline void ol_led_update(ol_led_mode_t mode, uint32_t ms)
{
    ol_led_write(ol_led_pattern(mode, ms));
}

#endif
