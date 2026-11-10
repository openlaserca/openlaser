/*
  bringup/laser_test.c - guarded laser-SIGNAL tests for the HQPI V1.4 bring-up

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  For measuring the board's PWM and LO output pins with a meter while the
  laser PSU is UNPLUGGED (mains and board). These commands drive the laser
  control lines; they are only for the bench and must never be used with a
  laser PSU connected (docs/safety.md).

  Guards:
    - Power-up state: LO HIGH (laser off), PWM LOW (early init).
    - "pwm <0..100>": PWM on PA8 (TIMER0_CH0) at 20 kHz. 0 returns PA8 to a
      plain GPIO driven LOW. Refused while LO is on.
    - "lo test": LO LOW ("fire") for 3 s, then forced HIGH again.
      Refused unless PWM is 0. Any key ends it early.
    - "hang": stops feeding the watchdog with everything in the safe state;
      the MCU must reset within ~1 s and come back safe.
    - "off" (also handled by motor_test.c): PWM 0 and LO HIGH.
*/

#include <stdint.h>
#include <stdbool.h>
#include "gd32f30x.h"
#include "hqpi_pins.h"
#include "laser_test.h"
#include "motor_test.h"

#define PWM_HZ          20000U
#define LO_TEST_MS      3000U

static uint32_t pwm_pct;
static bool lo_on;

extern volatile uint32_t uptime_ms;

/* ---- pins ------------------------------------------------------------ */

static void lo_set_off(void)
{
    GPIO_BOP(HQPI_LASER_LO_PORT) = 1U << HQPI_LASER_LO_PIN;     /* HIGH = laser off */
    lo_on = false;
}

static void pwm_pin_gpio_low(void)
{
    GPIO_BC(HQPI_LASER_PWM_PORT) = 1U << HQPI_LASER_PWM_PIN;    /* level first */
    gpio_init(HQPI_LASER_PWM_PORT, GPIO_MODE_OUT_PP, GPIO_OSPEED_2MHZ, BIT(HQPI_LASER_PWM_PIN));
}

static void pwm_stop(void)
{
    pwm_pin_gpio_low();          /* take the pin off the timer first */
    timer_disable(TIMER0);
    pwm_pct = 0U;
}

static void pwm_start(uint32_t pct)
{
    uint32_t period = SystemCoreClock / PWM_HZ;   /* TIMER0 on APB2 = 120 MHz -> 6000 */

    rcu_periph_clock_enable(RCU_TIMER0);
    timer_deinit(TIMER0);

    timer_parameter_struct tp;
    timer_struct_para_init(&tp);
    tp.prescaler         = 0U;
    tp.alignedmode       = TIMER_COUNTER_EDGE;
    tp.counterdirection  = TIMER_COUNTER_UP;
    tp.clockdivision     = TIMER_CKDIV_DIV1;
    tp.period            = period - 1U;
    tp.repetitioncounter = 0U;
    timer_init(TIMER0, &tp);

    timer_oc_parameter_struct oc;
    timer_channel_output_struct_para_init(&oc);
    oc.outputstate  = TIMER_CCX_ENABLE;
    oc.outputnstate = TIMER_CCXN_DISABLE;
    oc.ocpolarity   = TIMER_OC_POLARITY_HIGH;
    oc.ocidlestate  = TIMER_OC_IDLE_STATE_LOW;
    timer_channel_output_config(TIMER0, TIMER_CH_0, &oc);
    timer_channel_output_mode_config(TIMER0, TIMER_CH_0, TIMER_OC_MODE_PWM0);
    timer_channel_output_shadow_config(TIMER0, TIMER_CH_0, TIMER_OC_SHADOW_ENABLE);
    timer_channel_output_pulse_value_config(TIMER0, TIMER_CH_0, (period * pct) / 100U);
    timer_auto_reload_shadow_enable(TIMER0);
    timer_primary_output_config(TIMER0, ENABLE);   /* advanced timer: POEN */
    timer_enable(TIMER0);

    /* Hand PA8 to the timer only once it is running with the right duty. */
    gpio_init(HQPI_LASER_PWM_PORT, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, BIT(HQPI_LASER_PWM_PIN));
    pwm_pct = pct;
}

/* ---- public -------------------------------------------------------------- */

void laser_test_safe(void)
{
    pwm_stop();
    lo_set_off();
}

void laser_test_report(void (*puts_fn)(const char *), void (*putdec_fn)(uint32_t))
{
    puts_fn("Laser test: LO ");
    puts_fn(lo_on ? "ON (LOW)" : "off (HIGH)");
    puts_fn(", PWM ");
    putdec_fn(pwm_pct);
    puts_fn(" % @ 20 kHz  [bench only: laser PSU must be unplugged]\n");
}

static bool eq_word(const char *s, const char *w)
{
    while(*s == ' ') s++;
    while(*w) {
        char c = *s;
        if(c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if(c != *w) return false;
        s++; w++;
    }
    while(*s == ' ') s++;
    return *s == '\0';
}

static bool starts_word(const char **ps, const char *w)
{
    const char *s = *ps;
    while(*s == ' ') s++;
    while(*w) {
        char c = *s;
        if(c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
        if(c != *w) return false;
        s++; w++;
    }
    if(*s != ' ' && *s != '\0') return false;
    *ps = s;
    return true;
}

const char *laser_test_command(const char *line, void (*puts_fn)(const char *))
{
    const char *s = line;

    if(eq_word(line, "off")) {          /* also handled by motor_test: no reply here */
        laser_test_safe();
        return 0;
    }

    if(starts_word(&s, "pwm")) {
        while(*s == ' ') s++;
        if(*s < '0' || *s > '9') return "usage: pwm <0..100>";
        uint32_t v = 0U;
        while(*s >= '0' && *s <= '9') { v = v * 10U + (uint32_t)(*s - '0'); if(v > 100U) break; s++; }
        while(*s == ' ') s++;
        if(*s != '\0' || v > 100U) return "usage: pwm <0..100>";
        if(lo_on) return "refused: LO is on";
        if(v == 0U) pwm_stop();
        else pwm_start(v);
        return "";
    }

    if(eq_word(line, "lo test")) {
        if(pwm_pct != 0U) return "refused: set 'pwm 0' first";
        puts_fn("LO LOW (\"fire\") for 3 s - bench only, laser PSU must be unplugged. Any key ends it.\n");
        GPIO_BC(HQPI_LASER_LO_PORT) = 1U << HQPI_LASER_LO_PIN;
        lo_on = true;
        uint32_t t0 = uptime_ms;
        while((uint32_t)(uptime_ms - t0) < LO_TEST_MS) {
            fwdgt_counter_reload();
            if(RESET != usart_flag_get(USART0, USART_FLAG_RBNE)) {
                (void)usart_data_receive(USART0);
                break;
            }
        }
        lo_set_off();
        puts_fn("LO back HIGH (off)\n");
        return "";
    }

    if(eq_word(line, "hang")) {
        laser_test_safe();
        motor_test_safe();
        puts_fn("Hanging without feeding the watchdog: expect a reset within ~1 s.\n");
        while(usart_flag_get(USART0, USART_FLAG_TC) == RESET) { }
        __disable_irq();
        for(;;) { }
    }

    return 0;   /* not a laser-test command */
}
