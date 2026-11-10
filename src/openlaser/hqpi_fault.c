/*
  hqpi_fault.c - force the HQPI V1.4 outputs safe on a CPU fault

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  openlaser_fault_safe() is called from every fault handler (HardFault, NMI,
  MemManage, BusFault, UsageFault). It writes the GPIO registers directly (no
  library calls, no stack-heavy code), so it works even when the C runtime
  state is corrupted:

    PA1 laser LO      HIGH  laser off (PSU "L" is active low)
    PA8 laser PWM     plain output, LOW (taken off TIMER0)
    PC15 /ENABLE      HIGH  both drivers disabled
    PB11 /RESET       LOW   both drivers held in reset
    PB6..PB9 STEP/DIR LOW

  It then waits without feeding the independent watchdog, which resets the
  MCU (~1 s); early init makes everything safe again and the firmware
  restarts. If the watchdog is not running, it stays here with the outputs
  safe until power is cycled.

  The grblHAL build calls it from the driver's gd32f30x_it.c handlers. The
  bring-up image (which does not compile the driver) gets the handlers below
  with -D OPENLASER_FAULT_HANDLERS.
*/

#include <stdint.h>
#include "gd32f30x.h"
#include "hqpi_pins.h"

#define CTL_OUT_PP_2MHZ  0x2u

static inline void out_level(uint32_t port, uint32_t pin, uint32_t high)
{
    if(high) GPIO_BOP(port) = 1u << pin;
    else     GPIO_BC(port)  = 1u << pin;
}

static inline void make_output(uint32_t port, uint32_t pin)
{
    volatile uint32_t *ctl = (pin < 8u) ? &GPIO_CTL0(port) : &GPIO_CTL1(port);
    uint32_t shift = (pin & 7u) * 4u;
    *ctl = (*ctl & ~(0xFu << shift)) | (CTL_OUT_PP_2MHZ << shift);
}

static inline void safe_out(uint32_t port, uint32_t pin, uint32_t level)
{
    out_level(port, pin, level);   /* level first, then mode: no glitch */
    make_output(port, pin);
}

__attribute__((noreturn)) void openlaser_fault_safe(void)
{
    __disable_irq();

    /* Clocks for the GPIO ports may be all that is still sane. */
    RCU_APB2EN |= RCU_APB2EN_PAEN | RCU_APB2EN_PBEN | RCU_APB2EN_PCEN;

    /* Laser first. */
    safe_out(HQPI_LASER_LO_PORT,  HQPI_LASER_LO_PIN,  HQPI_LASER_LO_OFF_LEVEL);
    safe_out(HQPI_LASER_PWM_PORT, HQPI_LASER_PWM_PIN, HQPI_LASER_PWM_OFF_LEVEL);

    /* Motors. */
    safe_out(HQPI_DRV_EN_PORT,    HQPI_DRV_EN_PIN,    1u);
    safe_out(HQPI_DRV_RESET_PORT, HQPI_DRV_RESET_PIN, 0u);
    safe_out(HQPI_X_STEP_PORT,    HQPI_X_STEP_PIN,    0u);
    safe_out(HQPI_X_DIR_PORT,     HQPI_X_DIR_PIN,     0u);
    safe_out(HQPI_Y_STEP_PORT,    HQPI_Y_STEP_PIN,    0u);
    safe_out(HQPI_Y_DIR_PORT,     HQPI_Y_DIR_PIN,     0u);

    for(;;) {
        /* Keep re-asserting the laser-off level while waiting for the
           watchdog reset, in case something else touches the pins. */
        out_level(HQPI_LASER_LO_PORT,  HQPI_LASER_LO_PIN,  HQPI_LASER_LO_OFF_LEVEL);
        out_level(HQPI_LASER_PWM_PORT, HQPI_LASER_PWM_PIN, HQPI_LASER_PWM_OFF_LEVEL);
    }
}

#ifdef OPENLASER_FAULT_HANDLERS
void NMI_Handler(void)        { openlaser_fault_safe(); }
void HardFault_Handler(void)  { openlaser_fault_safe(); }
void MemManage_Handler(void)  { openlaser_fault_safe(); }
void BusFault_Handler(void)   { openlaser_fault_safe(); }
void UsageFault_Handler(void) { openlaser_fault_safe(); }
#endif
