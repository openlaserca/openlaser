/*
  bringup/main.c - OpenLaser bring-up image for the Cloudray HQPI V1.4

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Purpose: prove clocking, the serial link and the safe-pin startup on the
  real board, then bring up the stepper drivers one step at a time under
  explicit serial commands (motor_test.c). No laser control at all.

  What it does:
    - SystemInit() (src/openlaser/system_gd32f30x_irc8m.c) first forces every
      output to its safe level (hqpi_early_init.c), then runs the core at
      120 MHz from the internal 8 MHz oscillator (the board has no crystal).
    - Opens USART0 (PA9 TX / PA10 RX -> CH341F -> USB) at 115200 8N1.
    - Prints a banner with version, chip ID, clocks, reset cause and the
      actual levels of the laser/motor pins. Type '?' to print it again.
    - Prints a heartbeat every 30 s, and runs a ~1 s independent watchdog.
    - Status LED (PB0): solid = ready and safe; blinking = drivers released
      from reset (a motor may be energised).
    - Motor-test commands (vref, drv, en, dis, move, off): see motor_test.c.
      Nothing moves or energises without a command.

  What it never does:
    - Change a laser pin after early init: LO stays HIGH (laser off), PWM LOW.
*/

#include <stdint.h>
#include "gd32f30x.h"
#include "openlaser_version.h"
#include "hqpi_pins.h"
#include "hqpi_status_led.h"
#include "motor_test.h"
#include "laser_test.h"

#define UART_BAUD 115200U

#define SIG_FLASH_SIZE_KB  (*(volatile const uint16_t *)0x1FFFF7E0UL)
#define SIG_SRAM_SIZE_KB   (*(volatile const uint16_t *)0x1FFFF7E2UL)
#define SIG_UID            ((volatile const uint32_t *)0x1FFFF7E8UL)
#define DBG_ID_REG         (*(volatile const uint32_t *)0xE0042000UL)

volatile uint32_t uptime_ms;           /* also used by laser_test.c */
static uint32_t reset_flags;

void SysTick_Handler(void)
{
    uptime_ms++;
}

/* ---- tiny polled UART output (no printf: keeps the image small) -------- */

static void uart_putc(char c)
{
    while(RESET == usart_flag_get(USART0, USART_FLAG_TBE)) {
        fwdgt_counter_reload();
    }
    usart_data_transmit(USART0, (uint8_t)c);
}

static void uart_puts(const char *s)
{
    while(*s) {
        if(*s == '\n')
            uart_putc('\r');
        uart_putc(*s++);
    }
}

static void uart_putdec(uint32_t v)
{
    char buf[11];
    int i = 0;
    do { buf[i++] = (char)('0' + v % 10U); v /= 10U; } while(v && i < 10);
    while(i) uart_putc(buf[--i]);
}

static void uart_puthex(uint32_t v)
{
    static const char hex[] = "0123456789ABCDEF";
    uart_puts("0x");
    for(int s = 28; s >= 0; s -= 4)
        uart_putc(hex[(v >> s) & 0xFU]);
}

static void uart_init(void)
{
    rcu_periph_clock_enable(RCU_GPIOA);
    rcu_periph_clock_enable(RCU_USART0);
    gpio_init(GPIOA, GPIO_MODE_AF_PP, GPIO_OSPEED_50MHZ, GPIO_PIN_9);
    /* Pull-up so RX idles high if the CH341 is unpowered (USB unplugged). */
    gpio_init(GPIOA, GPIO_MODE_IPU, GPIO_OSPEED_50MHZ, GPIO_PIN_10);

    usart_deinit(USART0);
    usart_baudrate_set(USART0, UART_BAUD);
    usart_word_length_set(USART0, USART_WL_8BIT);
    usart_stop_bit_set(USART0, USART_STB_1BIT);
    usart_parity_config(USART0, USART_PM_NONE);
    usart_receive_config(USART0, USART_RECEIVE_ENABLE);
    usart_transmit_config(USART0, USART_TRANSMIT_ENABLE);
    usart_enable(USART0);
}

/* ---- reporting ----------------------------------------------------------- */

static uint32_t pin_level(uint32_t port, uint32_t pin)
{
    return (GPIO_ISTAT(port) >> pin) & 1U;
}

static void report_pin(const char *name, uint32_t port, uint32_t pin, uint32_t safe, const char *meaning)
{
    uint32_t lvl = pin_level(port, pin);
    uart_puts("  ");
    uart_puts(name);
    uart_puts(lvl ? " HIGH" : " LOW ");
    uart_puts(lvl == safe ? "  ok   " : "  FAULT");
    uart_puts("  (");
    uart_puts(meaning);
    uart_puts(")\n");
}

static void print_info(void)
{
    uart_puts("\n=== OpenLaser bring-up " OPENLASER_VERSION " (HQPI V1.4) ===\n");
    uart_puts("MCU DBG_ID   "); uart_puthex(DBG_ID_REG); uart_puts("\n");
    uart_puts("Flash / SRAM "); uart_putdec(SIG_FLASH_SIZE_KB); uart_puts(" KB / ");
    uart_putdec(SIG_SRAM_SIZE_KB); uart_puts(" KB\n");
    uart_puts("UID          "); uart_puthex(SIG_UID[2]); uart_putc(' ');
    uart_puthex(SIG_UID[1]); uart_putc(' '); uart_puthex(SIG_UID[0]); uart_puts("\n");
    uart_puts("CK_SYS       "); uart_putdec(rcu_clock_freq_get(CK_SYS)); uart_puts(" Hz (IRC8M x PLL)\n");
    uart_puts("APB1 / APB2  "); uart_putdec(rcu_clock_freq_get(CK_APB1)); uart_puts(" / ");
    uart_putdec(rcu_clock_freq_get(CK_APB2)); uart_puts(" Hz\n");
    uart_puts("Reset flags  "); uart_puthex(reset_flags);
    if(reset_flags & RCU_RSTSCK_FWDGTRSTF) uart_puts(" WATCHDOG");
    if(reset_flags & RCU_RSTSCK_SWRSTF)    uart_puts(" SOFTWARE");
    if(reset_flags & RCU_RSTSCK_PORRSTF)   uart_puts(" POWER-ON");
    if(reset_flags & RCU_RSTSCK_EPRSTF)    uart_puts(" PIN");
    uart_puts("\nPin readback (ok/FAULT = against the power-up safe state):\n");
    report_pin("PA1  laser LO  ", HQPI_LASER_LO_PORT,  HQPI_LASER_LO_PIN,  HQPI_LASER_LO_OFF_LEVEL,  "HIGH = laser off");
    report_pin("PA8  laser PWM ", HQPI_LASER_PWM_PORT, HQPI_LASER_PWM_PIN, HQPI_LASER_PWM_OFF_LEVEL, "LOW = zero power");
    report_pin("PC15 drv /ENABL", HQPI_DRV_EN_PORT,    HQPI_DRV_EN_PIN,    1U, "HIGH = both disabled");
    report_pin("PB11 drv /RESET", HQPI_DRV_RESET_PORT, HQPI_DRV_RESET_PIN, 0U, "LOW = held in reset");
    uart_puts("Limit inputs (read only):\n");
    uart_puts("  PA4 LX "); uart_puts(pin_level(HQPI_X_LIMIT_PORT, HQPI_X_LIMIT_PIN) ? "HIGH (idle)\n" : "LOW (active)\n");
    uart_puts("  PA3 LY "); uart_puts(pin_level(HQPI_Y_LIMIT_PORT, HQPI_Y_LIMIT_PIN) ? "HIGH (idle)\n" : "LOW (active)\n");
    uart_puts("Status LED   PB0: solid = ready, blinking = drivers released\n");
    motor_test_report(uart_puts, uart_putdec);
    laser_test_report(uart_puts, uart_putdec);
    uart_puts("Commands: ? | vref <mV> | drv on|off | en | dis | move x|y <steps> <Hz> | off\n");
    uart_puts("Bench only (laser PSU unplugged): pwm <0..100> | lo test | hang\n\n");
}

static void watchdog_start(void)
{
    dbg_periph_enable(DBG_FWDGT_HOLD);      /* freeze while halted by the debugger */
    fwdgt_write_enable();
    fwdgt_config(625U, FWDGT_PSC_DIV64);    /* IRC40K/64 = 625 Hz -> ~1 s */
    fwdgt_enable();
}

int main(void)
{
    reset_flags = RCU_RSTSCK;
    rcu_all_reset_flag_clear();

    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000U);
    watchdog_start();

    /* Limit pins: plain inputs (external pull-ups already on the board). */
    rcu_periph_clock_enable(RCU_GPIOA);
    gpio_init(HQPI_X_LIMIT_PORT, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_2MHZ, BIT(HQPI_X_LIMIT_PIN));
    gpio_init(HQPI_Y_LIMIT_PORT, GPIO_MODE_IN_FLOATING, GPIO_OSPEED_2MHZ, BIT(HQPI_Y_LIMIT_PIN));

    motor_test_init();          /* DAC at 0 mV, drivers in reset + disabled */
    uart_init();
    print_info();

    char line[48];
    uint32_t len = 0U;
    uint32_t next_beat = 30000U;
    for(;;) {
        fwdgt_counter_reload();
        ol_led_update(motor_test_active() ? OL_LED_RUN : OL_LED_IDLE, uptime_ms);

        if(RESET != usart_flag_get(USART0, USART_FLAG_RBNE)) {
            char c = (char)usart_data_receive(USART0);
            if(c == '?' && len == 0U) {
                print_info();
            } else if(c == '\r' || c == '\n') {
                if(len) {
                    line[len] = '\0';
                    uart_puts("\n");
                    const char *res = laser_test_command(line, uart_puts);
                    if(!res)
                        res = motor_test_command(line, uart_puts, uart_putdec);
                    if(*res) { uart_puts("error: "); uart_puts(res); uart_puts("\n"); }
                    else uart_puts("ok\n");
                    motor_test_report(uart_puts, uart_putdec);
                    laser_test_report(uart_puts, uart_putdec);
                    len = 0U;
                }
            } else if(c == 0x08 || c == 0x7F) {
                if(len) { len--; uart_puts("\b \b"); }
            } else if(c >= ' ' && c < 0x7F && len < sizeof(line) - 1U) {
                line[len++] = c;
                uart_putc(c);
            }
        }

        if(len == 0U && (int32_t)(uptime_ms - next_beat) >= 0) {
            next_beat += 30000U;
            uart_puts("ok uptime_s=");
            uart_putdec(uptime_ms / 1000U);
            uart_puts("\n");
        }
    }
}
