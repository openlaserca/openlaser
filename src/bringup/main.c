/*
  bringup/main.c - OpenLaser minimal bring-up image for GD32F303CCT6

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Purpose: prove the toolchain, startup code, linker script and clock tree
  on the real MCU *without touching any I/O pin*.

  What it does:
    - SystemInit() (startup code) configures 120 MHz from an 8 MHz HXTAL.
    - Collects MCU identification and clock readings into `ol_bringup`,
      a RAM structure readable over SWD (see docs/flashing.md).
    - Runs a 1 kHz SysTick uptime counter.
    - Runs the independent watchdog (FWDGT, ~1 s), frozen while the core
      is halted by the debugger.

  What it deliberately does NOT do:
    - It does not enable any GPIO port clock or configure any pin. Every pin
      stays in its reset state (floating input), exactly as with an erased
      chip. No motor, laser, or other output can be driven by this image.
    - No USB yet (Milestone 3).
*/

#include <stdint.h>
#include "gd32f30x.h"
#include "openlaser_version.h"

#define OL_BRINGUP_MAGIC 0x4F4C4252UL /* "OLBR" */

/* GD32F30x device signature addresses (GD32F30x User Manual, "Device electronic signature"). */
#define SIG_FLASH_SIZE_KB  (*(volatile const uint16_t *)0x1FFFF7E0UL)
#define SIG_SRAM_SIZE_KB   (*(volatile const uint16_t *)0x1FFFF7E2UL)
#define SIG_UID            ((volatile const uint32_t *)0x1FFFF7E8UL)
#define DBG_ID_REG         (*(volatile const uint32_t *)0xE0042000UL)

typedef struct {
    uint32_t magic;            /* OL_BRINGUP_MAGIC once init is complete */
    char     version[24];      /* OpenLaser version string */
    uint32_t dbg_id;           /* DBG_ID (device/revision id) */
    uint16_t flash_kb;         /* from device signature */
    uint16_t sram_kb;          /* from device signature */
    uint32_t uid[3];           /* 96-bit unique id */
    uint32_t sysclk_hz;        /* CK_SYS  */
    uint32_t ahb_hz;           /* CK_AHB  */
    uint32_t apb1_hz;          /* CK_APB1 */
    uint32_t apb2_hz;          /* CK_APB2 */
    uint32_t reset_flags;      /* RCU_RSTSCK snapshot (watchdog/pin/power-on reset cause) */
    volatile uint32_t uptime_ms;
    volatile uint32_t loop_count;
} ol_bringup_t;

/* Kept (not optimised away) so it can be read with a debugger: `p ol_bringup`. */
volatile ol_bringup_t ol_bringup __attribute__((used));

void SysTick_Handler(void)
{
    ol_bringup.uptime_ms++;
}

static void copy_str(volatile char *dst, const char *src, uint32_t max)
{
    uint32_t i = 0;
    for(; i + 1 < max && src[i]; i++)
        dst[i] = src[i];
    dst[i] = '\0';
}

static void watchdog_start(void)
{
    /* Freeze FWDGT while the core is halted so SWD debugging is possible. */
    dbg_periph_enable(DBG_FWDGT_HOLD);

    /* IRC40K / 64 = 625 Hz -> reload 625 = ~1 s (IRC40K tolerance is wide). */
    fwdgt_write_enable();
    fwdgt_config(625U, FWDGT_PSC_DIV64);
    fwdgt_enable();
}

int main(void)
{
    ol_bringup.magic = 0;
    ol_bringup.reset_flags = RCU_RSTSCK;
    rcu_all_reset_flag_clear();

    copy_str(ol_bringup.version, OPENLASER_VERSION, sizeof(ol_bringup.version));
    ol_bringup.dbg_id   = DBG_ID_REG;
    ol_bringup.flash_kb = SIG_FLASH_SIZE_KB;
    ol_bringup.sram_kb  = SIG_SRAM_SIZE_KB;
    ol_bringup.uid[0]   = SIG_UID[0];
    ol_bringup.uid[1]   = SIG_UID[1];
    ol_bringup.uid[2]   = SIG_UID[2];

    SystemCoreClockUpdate();
    ol_bringup.sysclk_hz = rcu_clock_freq_get(CK_SYS);
    ol_bringup.ahb_hz    = rcu_clock_freq_get(CK_AHB);
    ol_bringup.apb1_hz   = rcu_clock_freq_get(CK_APB1);
    ol_bringup.apb2_hz   = rcu_clock_freq_get(CK_APB2);

    SysTick_Config(SystemCoreClock / 1000U);
    watchdog_start();

    ol_bringup.magic = OL_BRINGUP_MAGIC;

    for(;;) {
        fwdgt_counter_reload();
        ol_bringup.loop_count++;
        __WFI(); /* wakes every 1 ms on SysTick */
    }
}
