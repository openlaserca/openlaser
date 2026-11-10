/*

  driver.h - driver code for STM32F3xx ARM processors

  Part of grblHAL

  Copyright (c) 2021-2025 Terje Io

  grblHAL is free software: you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation, either version 3 of the License, or
  (at your option) any later version.

  grblHAL is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE. See the
  GNU General Public License for more details.

  You should have received a copy of the GNU General Public License
  along with grblHAL. If not, see <http://www.gnu.org/licenses/>.

*/

//
// NOTE: do NOT change configuration here - edit my_machine.h instead!
//

#ifndef __DRIVER_H__
#define __DRIVER_H__

#include <stdbool.h>
#include <stdint.h>

#ifndef OVERRIDE_MY_MACHINE
#include "my_machine.h"
#endif

#include "main.h"
#include "hal.h"
#include "grbl.h"
#include "nuts_bolts.h"
#include "driver_opts.h"

#define DIGITAL_IN(gpio_periph, pin) !!(GPIO_ISTAT(gpio_periph)&(pin))
#define DIGITAL_OUT(gpio_periph, pin, on) { if(on) GPIO_BOP(gpio_periph) = (uint32_t)pin; else GPIO_BC(gpio_periph) = (uint32_t)pin; }

#define timer(p) timerN(p)
#define timerN(p) TIMER ## p
#define timerINT(p) timeri(p)
#define timeri(p) TIMER ## p ## _IRQn
#define timerHANDLER(p) timerh(p)
#define timerh(p) TIMER ## p ## _IRQHandler

// Define GPIO output mode options

#define GPIO_SHIFT0   0
#define GPIO_SHIFT1   1
#define GPIO_SHIFT2   2
#define GPIO_SHIFT3   3
#define GPIO_SHIFT4   4
#define GPIO_SHIFT5   5
#define GPIO_SHIFT6   6
#define GPIO_SHIFT7   7
#define GPIO_SHIFT8   8
#define GPIO_SHIFT9   9
#define GPIO_SHIFT10 10
#define GPIO_SHIFT11 11
#define GPIO_SHIFT12 12
#define GPIO_SHIFT13 13
#define GPIO_MAP     14

// Define timer allocations.

#define STEPPER_TIMER_N             1
#define STEPPER_TIMER               timer(STEPPER_TIMER_N)
#define STEPPER_TIMER_IRQn          timerINT(STEPPER_TIMER_N)
#define STEPPER_TIMER_IRQHandler    timerHANDLER(STEPPER_TIMER_N)
#define RCU_STEPPER_TIMER           RCU_TIMER1

#define SPINDLE_PWM_TIMER_N         0
#define SPINDLE_PWM_TIMER           timer(SPINDLE_PWM_TIMER_N)
#define RCU_SPINDLE_PWM_TIMER       RCU_TIMER0

#ifndef CONTROL_ENABLE
#define CONTROL_ENABLE (CONTROL_HALT|CONTROL_FEED_HOLD|CONTROL_CYCLE_START)
#endif

// OpenLaser: board maps live in <repo>/boards/<board>/ (added to the include path
// by platformio.ini). Exactly one BOARD_* symbol selects the map.
#if defined(BOARD_HQPI_V1_4)
#include "hqpi_v1_4/board_map.h"
#elif defined(BOARD_GENERIC_COMPILE_TEST)
#include "generic/generic_map.h"
#else
#error "OpenLaser: no board selected. Build a specific PlatformIO environment (see docs/flashing.md)."
#endif

// Adjust these values to get more accurate step pulse timings when required, e.g if using high step rates.
// The default values are calibrated for 5 microsecond pulses.
// NOTE: step output mode, number of axes and compiler optimization setting may all affect these values.

// Minimum pulse off time.
#ifndef STEP_PULSE_TOFF_MIN
#define STEP_PULSE_TOFF_MIN 2.5f
#endif
// Time from main stepper interrupt to pulse output, must be less than STEP_PULSE_TOFF.
// Adjust for correct pulse off time after configuring and running at a step rate > max possible.
#ifndef STEP_PULSE_TON_LATENCY
#define STEP_PULSE_TON_LATENCY 2.3f
#endif
// Time from step out to step reset.
// Adjust for correct step pulse time
#ifndef STEP_PULSE_TOFF_LATENCY
#define STEP_PULSE_TOFF_LATENCY 1.4f
#endif

// End configuration

#if EEPROM_ENABLE == 0
#define FLASH_ENABLE 1
#else
#define FLASH_ENABLE 0
#endif

#if EEPROM_ENABLE|| KEYPAD_ENABLE
//    #define I2C_PORT 1 // GPIOB, SCL_PIN = 8, SDA_PIN = 9
    #define I2C_PORT 2 // GPIOA, SCL_PIN = 9, SDA_PIN = 10
#endif

// End configuration

#include "driver_opts2.h"

#if SDCARD_ENABLE && !defined(SD_CS_PORT)
#error SD card plugin not supported!
#endif

typedef struct {
    pin_function_t id;
    pin_cap_t cap;
    pin_mode_t mode;
    uint8_t pin;
    uint32_t bit;
    GPIO_TypeDef *port;
//    uint32_t port;
    pin_group_t group;
    uint8_t user_port;
    volatile bool active;
    ioport_interrupt_callback_ptr interrupt_callback;
    const char *description;
} input_signal_t;

typedef struct {
    pin_function_t id;
    pin_mode_t mode;
    uint8_t pin;
    GPIO_TypeDef *port;
//    uint32_t port;
    pin_group_t group;
    const char *description;
} output_signal_t;

typedef struct {
    uint8_t n_pins;
    union {
        input_signal_t *inputs;
        output_signal_t *outputs;
    } pins;
} pin_group_pins_t;

#ifdef HAS_BOARD_INIT
void board_init (void);
#endif

// OpenLaser: host serial baud rate, overridable per board (board_config.h).
// grblHAL's stream.h fixes BAUD_RATE at 115200 without an #ifndef guard.
#ifndef DRIVER_SERIAL_BAUD
#define DRIVER_SERIAL_BAUD BAUD_RATE
#endif

bool driver_init (void);
void gpio_irq_enable (const input_signal_t *input, pin_irq_mode_t irq_mode);
void ioports_init(pin_group_pins_t *aux_inputs, pin_group_pins_t *aux_outputs);
void ioports_event (input_signal_t *input);

#endif // __DRIVER_H__
