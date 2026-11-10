/*
  hqpi_early_init.c - force every HQPI V1.4 output to its safe level at reset

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Called as the very first thing in SystemInit(), before clock setup. Runs at
  the 8 MHz reset clock, right after the startup code's .data/.bss
  initialisation (a few tens of microseconds after reset is released).

  Between reset and this point, and while the chip is blank or held in reset,
  the pins float. Only external resistors can cover that window (docs/safety.md):
    - 10 kOhm PA1 -> 3V3 (laser LO held OFF): to be fitted by the owner
    - PA8 -> GND pull-down (laser PWM held at zero): already on the board
      (verified powered 2026-11-10)

  Safe levels (all verified against the real board, docs/pinout.md):
    PA1  laser LO       HIGH  (PSU "L" is active low: high = OFF)
    PA8  laser PWM      LOW   (zero power)
    PB6..PB9 STEP/DIR   LOW   (no stray steps)
    PC15 shared /ENABLE HIGH  (both drivers disabled; PC14 is NOT an enable)
    PB11 driver /RESET  LOW   (both drivers held in reset)
    PA5  driver VREF    LOW   (zero motor current until the DAC is set)
    PB0  status LED     ON    (not safety-related; solid = code is running)

  Output level is written BEFORE the pin is switched to output mode, so the
  pin never drives the wrong level, even for one cycle.
*/

#include <stdint.h>
#include "gd32f30x.h"
#include "hqpi_pins.h"

/* GD32F30x GPIO CTLx nibble: MODE[1:0]=10 (output, 2 MHz), CTL[1:0]=00 (push-pull) */
#define PIN_CFG_OUT_PP_2MHZ  0x2u

static void pin_out_safe(uint32_t port, uint32_t pin, uint32_t level)
{
    if(level)
        GPIO_BOP(port) = (1u << pin);
    else
        GPIO_BC(port) = (1u << pin);

    volatile uint32_t *ctl = (pin < 8u) ? &GPIO_CTL0(port) : &GPIO_CTL1(port);
    uint32_t shift = (pin & 7u) * 4u;
    *ctl = (*ctl & ~(0xFu << shift)) | (PIN_CFG_OUT_PP_2MHZ << shift);
}

void openlaser_early_init(void)
{
    RCU_APB2EN |= RCU_APB2EN_PAEN | RCU_APB2EN_PBEN | RCU_APB2EN_PCEN | RCU_APB2EN_AFEN;

    /* Laser first: most safety-critical. */
    pin_out_safe(HQPI_LASER_LO_PORT,  HQPI_LASER_LO_PIN,  HQPI_LASER_LO_OFF_LEVEL);
    pin_out_safe(HQPI_LASER_PWM_PORT, HQPI_LASER_PWM_PIN, HQPI_LASER_PWM_OFF_LEVEL);

    /* Motors: disabled, held in reset, no step/dir activity. */
    pin_out_safe(HQPI_DRV_EN_PORT,    HQPI_DRV_EN_PIN,    1u);   /* both drivers */
    /* PC14: unknown function, left as an input (never driven). */
    pin_out_safe(HQPI_DRV_RESET_PORT, HQPI_DRV_RESET_PIN, 0u);
    pin_out_safe(HQPI_DRV_VREF_PORT,  HQPI_DRV_VREF_PIN,  0u);
    pin_out_safe(HQPI_X_STEP_PORT,    HQPI_X_STEP_PIN,    0u);
    pin_out_safe(HQPI_X_DIR_PORT,     HQPI_X_DIR_PIN,     0u);
    pin_out_safe(HQPI_Y_STEP_PORT,    HQPI_Y_STEP_PIN,    0u);
    pin_out_safe(HQPI_Y_DIR_PORT,     HQPI_Y_DIR_PIN,     0u);

    /* Status LED ON from the very start: "LED lit right after reset" means the
       code is running. Solid = ready; the status code blinks it when busy. */
    pin_out_safe(HQPI_STATUS_LED_PORT, HQPI_STATUS_LED_PIN, HQPI_STATUS_LED_ON_LEVEL);
}
