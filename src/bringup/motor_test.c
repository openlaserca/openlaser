/*
  bringup/motor_test.c - manual stepper bring-up commands for the HQPI V1.4

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  One subsystem at a time: VREF (PA5 DAC), driver reset/enable and slow,
  fixed-rate stepping, all under explicit serial commands. Never touches the
  laser pins (PA1/PA8).

  Safe by default:
    - after reset the drivers are held in reset, disabled, VREF DAC = 0 mV;
    - nothing moves or energises without a command;
    - "off" (or any key during a move) returns to the safe state;
    - the ~1 s watchdog still runs: a hang resets the MCU into the safe state.

  Commands (end with Enter):
    vref <mV>            DAC output on PA5, 0..3300 mV (NOT the REF voltage:
                         the REF network is still to be calibrated)
    drv on | drv off     release / assert the shared driver /RESET (PB11)
    en                   enable BOTH drivers (one shared /ENABLE, PC15); dis = disable
    move x|y <steps> <Hz>  signed steps (sign = direction), 1..4000 Hz, no ramp
    off                  dis + drv off + vref 0 (full safe state)
*/

#include <stdint.h>
#include <stdbool.h>
#include "gd32f30x.h"
#include "hqpi_pins.h"
#include "motor_test.h"

#define DAC_FULL_MV        3300U   /* VDDA = 3V3 rail (measured ~3.3 V) */
#define STEP_HZ_MAX        4000U
#define STEPS_MAX          200000L
#define STEP_PULSE_US      5U      /* HR4988 min 1 us high */
#define DIR_SETUP_US       5U      /* HR4988 min 200 ns */
#define ENABLE_SETTLE_MS   2U

static uint32_t vref_mv;
static bool drv_running;           /* /RESET released */
static bool drv_enabled;           /* shared /ENABLE (PC15) LOW */

/* ---- low-level pin helpers (atomic BOP/BC) ------------------------------ */

static inline void pin_set(uint32_t port, uint32_t pin, bool high)
{
    if(high) GPIO_BOP(port) = 1U << pin;
    else     GPIO_BC(port)  = 1U << pin;
}

static void delay_cycles(uint32_t cycles)
{
    uint32_t start = DWT->CYCCNT;
    while((uint32_t)(DWT->CYCCNT - start) < cycles) { }
}

#define US_TO_CYCLES(us) ((uint32_t)(us) * (SystemCoreClock / 1000000U))

/* ---- VREF DAC ------------------------------------------------------------ */

static void dac_set_mv(uint32_t mv)
{
    if(mv > DAC_FULL_MV) mv = DAC_FULL_MV;
    vref_mv = mv;
    uint16_t code = (uint16_t)((mv * 4095U + DAC_FULL_MV / 2U) / DAC_FULL_MV);
    dac_data_set(DAC1, DAC_ALIGN_12B_R, code);
}

bool motor_test_active(void)
{
    return drv_running;
}

uint32_t motor_test_dac_code(void)
{
    return DAC1_DO & 0xFFFU;
}

void motor_test_init(void)
{
    /* Cycle counter for step timing. */
    CoreDebug->DEMCR |= CoreDebug_DEMCR_TRCENA_Msk;
    DWT->CYCCNT = 0U;
    DWT->CTRL |= DWT_CTRL_CYCCNTENA_Msk;

    /* DAC1 -> PA5 at 0 mV. Early init drove PA5 LOW as an output; set the DAC
       to 0 and enable it first, then hand the pin to the analog function, so
       REF never sees anything but ~0 V on the MCU side. */
    rcu_periph_clock_enable(RCU_DAC);
    dac_trigger_disable(DAC1);
    dac_wave_mode_config(DAC1, DAC_WAVE_DISABLE);
    dac_output_buffer_enable(DAC1);
    dac_set_mv(0U);
    dac_enable(DAC1);
    gpio_init(HQPI_DRV_VREF_PORT, GPIO_MODE_AIN, GPIO_OSPEED_2MHZ, BIT(HQPI_DRV_VREF_PIN));

    motor_test_safe();
}

void motor_test_safe(void)
{
    pin_set(HQPI_DRV_EN_PORT, HQPI_DRV_EN_PIN, true);   /* /ENABLE high = off */
    drv_enabled = false;
    pin_set(HQPI_X_STEP_PORT, HQPI_X_STEP_PIN, false);
    pin_set(HQPI_Y_STEP_PORT, HQPI_Y_STEP_PIN, false);
    pin_set(HQPI_DRV_RESET_PORT, HQPI_DRV_RESET_PIN, false); /* hold in reset */
    drv_running = false;
    dac_set_mv(0U);
}

/* ---- reporting ------------------------------------------------------------ */

void motor_test_report(void (*puts_fn)(const char *), void (*putdec_fn)(uint32_t))
{
    puts_fn("Motor test: VREF DAC ");
    putdec_fn(vref_mv);
    puts_fn(" mV (code ");
    putdec_fn(motor_test_dac_code());
    puts_fn("), drivers ");
    puts_fn(drv_running ? "RUN" : "RESET");
    puts_fn(", X+Y ");
    puts_fn(drv_enabled ? "ENABLED" : "disabled");
    puts_fn("\n");
}

/* ---- tiny parser ------------------------------------------------------- */

static const char *skip_ws(const char *s)
{
    while(*s == ' ' || *s == '\t') s++;
    return s;
}

static bool word(const char **s, const char *w)
{
    const char *p = skip_ws(*s);
    while(*w) {
        char c = *p;
        if(c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if(c != *w) return false;
        p++; w++;
    }
    if(*p != '\0' && *p != ' ' && *p != '\t') return false;
    *s = p;
    return true;
}

static bool number(const char **s, long *out)
{
    const char *p = skip_ws(*s);
    bool neg = false;
    if(*p == '-' || *p == '+') { neg = (*p == '-'); p++; }
    if(*p < '0' || *p > '9') return false;
    long v = 0;
    while(*p >= '0' && *p <= '9') {
        v = v * 10 + (*p - '0');
        if(v > 100000000L) return false;
        p++;
    }
    if(*p != '\0' && *p != ' ' && *p != '\t') return false;
    *out = neg ? -v : v;
    *s = p;
    return true;
}

static bool at_end(const char *s)
{
    return *skip_ws(s) == '\0';
}

/* ---- stepping ------------------------------------------------------------ */

static const char *do_move(bool axis_x, long steps, long hz, uint32_t *done)
{
    *done = 0U;
    if(!drv_running) return "drivers are in reset: use 'drv on' first";
    if(!drv_enabled) return "drivers not enabled: use 'en'";
    if(hz < 1 || hz > (long)STEP_HZ_MAX) return "rate must be 1..4000 Hz";
    if(steps == 0 || steps > STEPS_MAX || steps < -STEPS_MAX) return "steps must be 1..200000 (signed)";

    uint32_t step_port = axis_x ? HQPI_X_STEP_PORT : HQPI_Y_STEP_PORT;
    uint32_t step_pin  = axis_x ? HQPI_X_STEP_PIN  : HQPI_Y_STEP_PIN;
    uint32_t dir_port  = axis_x ? HQPI_X_DIR_PORT  : HQPI_Y_DIR_PORT;
    uint32_t dir_pin   = axis_x ? HQPI_X_DIR_PIN   : HQPI_Y_DIR_PIN;

    pin_set(dir_port, dir_pin, steps < 0);
    delay_cycles(US_TO_CYCLES(DIR_SETUP_US));

    uint32_t n = (uint32_t)(steps < 0 ? -steps : steps);
    uint32_t period = SystemCoreClock / (uint32_t)hz;
    uint32_t pulse  = US_TO_CYCLES(STEP_PULSE_US);
    uint32_t t = DWT->CYCCNT;

    uint32_t lim_port = axis_x ? HQPI_X_LIMIT_PORT : HQPI_Y_LIMIT_PORT;
    uint32_t lim_pin  = axis_x ? HQPI_X_LIMIT_PIN  : HQPI_Y_LIMIT_PIN;

    for(uint32_t i = 0; i < n; i++) {
        pin_set(step_port, step_pin, true);
        delay_cycles(pulse);
        pin_set(step_port, step_pin, false);
        (*done)++;
        /* Wait for the next step; keep the watchdog fed and stay abortable
           (a 1 Hz move waits ~1 s here). */
        while((uint32_t)(DWT->CYCCNT - t) < period) {
            fwdgt_counter_reload();
            if(RESET != usart_flag_get(USART0, USART_FLAG_RBNE)) {
                (void)usart_data_receive(USART0);
                return "aborted by key";
            }
            /* Limit inputs idle HIGH (board pull-up); LOW = switch active. */
            if(!((GPIO_ISTAT(lim_port) >> lim_pin) & 1U))
                return "aborted: limit input LOW";
        }
        t += period;
    }
    return 0;
}

/* ---- command dispatcher -------------------------------------------------- */

const char *motor_test_command(const char *line, void (*puts_fn)(const char *), void (*putdec_fn)(uint32_t))
{
    const char *s = line;
    long a, b;

    if(word(&s, "vref")) {
        if(!number(&s, &a) || !at_end(s) || a < 0 || a > (long)DAC_FULL_MV)
            return "usage: vref <0..3300 mV>";
        dac_set_mv((uint32_t)a);
        return "";
    }
    if(word(&s, "drv")) {
        if(word(&s, "on") && at_end(s)) {
            pin_set(HQPI_DRV_RESET_PORT, HQPI_DRV_RESET_PIN, true);
            drv_running = true;
            return "";
        }
        if(word(&s, "off") && at_end(s)) {
            pin_set(HQPI_DRV_EN_PORT, HQPI_DRV_EN_PIN, true);
            drv_enabled = false;
            pin_set(HQPI_DRV_RESET_PORT, HQPI_DRV_RESET_PIN, false);
            drv_running = false;
            return "";
        }
        return "usage: drv on | drv off";
    }
    if(word(&s, "en")) {
        /* One shared /ENABLE: "en", "en x", "en y", "en xy" all enable both. */
        if(!at_end(s) && !word(&s, "x") && !word(&s, "y") && !word(&s, "xy"))
            return "usage: en  (enables both drivers: shared /ENABLE)";
        if(!at_end(s)) return "usage: en";
        pin_set(HQPI_DRV_EN_PORT, HQPI_DRV_EN_PIN, false);
        drv_enabled = true;
        delay_cycles(US_TO_CYCLES(ENABLE_SETTLE_MS * 1000U));
        return "";
    }
    if(word(&s, "dis") && at_end(s)) {
        pin_set(HQPI_DRV_EN_PORT, HQPI_DRV_EN_PIN, true);
        drv_enabled = false;
        return "";
    }
    if(word(&s, "off") && at_end(s)) {
        motor_test_safe();
        return "";
    }
    if(word(&s, "move")) {
        bool x;
        if(word(&s, "x")) x = true;
        else if(word(&s, "y")) x = false;
        else return "usage: move x|y <steps> <Hz>";
        if(!number(&s, &a) || !number(&s, &b) || !at_end(s))
            return "usage: move x|y <steps> <Hz>";
        uint32_t done;
        const char *err = do_move(x, a, b, &done);
        puts_fn("steps done ");
        putdec_fn(done);
        puts_fn("\n");
        return err ? err : "";
    }
    return "unknown command (vref, drv, en, dis, move, off, ?)";
}
