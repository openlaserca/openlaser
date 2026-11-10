/*
  hqpi_watchdog.c - independent watchdog for the grblHAL build (HQPI V1.4)

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  FWDGT (independent watchdog, own IRC40K clock) with a ~1 s timeout
  (IRC40K / 64 = 625 Hz, reload 625; IRC40K tolerance makes it ~0.6-1.3 s).
  It is fed ONLY from grblHAL's foreground hooks (on_execute_realtime and
  on_execute_delay), which the core calls continuously from its main loop and
  while waiting. Interrupts (SysTick, stepper) do not feed it, so a hung main
  loop resets the MCU even while ISRs keep running. After the reset, early
  init forces laser off / drivers off before anything else runs.

  Once started the FWDGT cannot be stopped. It is frozen while the core is
  halted by a debugger (DBG_FWDGT_HOLD), so SWD flashing/debugging is safe.

  After a watchdog reset the firmware reports it once at startup.

  Bench builds add $OLTEST=HANG and $OLTEST=FAULT to prove both paths.
*/

#include <string.h>
#include "driver.h"
#include "grbl/hal.h"
#include "grbl/report.h"
#include "grbl/task.h"
#include "grbl/system.h"
#include "gd32f30x_fwdgt.h"    /* not pulled in by the driver's libopt */
#include "gd32f30x_dbg.h"

#define WDG_RELOAD  625U            /* 625 Hz ticks -> ~1 s */

static on_execute_realtime_ptr prev_realtime, prev_delay;
static bool was_watchdog_reset;

static void feed_rt (sys_state_t state)
{
    fwdgt_counter_reload();
    if(prev_realtime)
        prev_realtime(state);
}

static void feed_delay (sys_state_t state)
{
    fwdgt_counter_reload();
    if(prev_delay)
        prev_delay(state);
}

static void report_recovery (void *data)
{
    (void)data;
    if(was_watchdog_reset)
        report_message("OpenLaser: recovered from a WATCHDOG reset (firmware hang or crash). "
                       "Laser and drivers were forced off.", Message_Warning);
}

#ifdef OPENLASER_BENCH_BUILD
extern void openlaser_fault_safe (void);

static status_code_t ol_test (sys_state_t state, char *args)
{
    (void)state;
    if(args == NULL)
        return Status_InvalidStatement;

    if(!strcmp(args, "HANG")) {
        report_message("OpenLaser test: hanging the main loop; watchdog reset expected in ~1 s", Message_Warning);
        hal.delay_ms(50, NULL);         /* let the message drain (does not feed: no callback) */
        for(;;) { }                     /* ISRs keep running; nothing feeds the watchdog */
    }

    if(!strcmp(args, "FAULT")) {
        report_message("OpenLaser test: calling a NULL function pointer; HardFault expected", Message_Warning);
        hal.delay_ms(50, NULL);
        void (*volatile null_fn)(void) = 0;
        null_fn();                      /* -> HardFault -> openlaser_fault_safe -> watchdog */
    }

    return Status_InvalidStatement;
}

static const sys_command_t test_cmds[] = {
    { "OLTEST", ol_test, {}, { .str = "bench only: OLTEST=HANG or OLTEST=FAULT (watchdog / crash-handler test)" } }
};

static sys_commands_t test_cmd_list = {
    .n_commands = sizeof(test_cmds) / sizeof(sys_command_t),
    .commands = test_cmds
};
#endif

void hqpi_watchdog_init (void)
{
    was_watchdog_reset = (RCU_RSTSCK & RCU_RSTSCK_FWDGTRSTF) != 0;
    rcu_all_reset_flag_clear();

    dbg_periph_enable(DBG_FWDGT_HOLD);      /* freeze while halted by the debugger */
    fwdgt_write_enable();
    fwdgt_config(WDG_RELOAD, FWDGT_PSC_DIV64);
    fwdgt_enable();
    fwdgt_counter_reload();

    prev_realtime = grbl.on_execute_realtime;
    grbl.on_execute_realtime = feed_rt;
    prev_delay = grbl.on_execute_delay;
    grbl.on_execute_delay = feed_delay;

    task_run_on_startup(report_recovery, NULL);

#ifdef OPENLASER_BENCH_BUILD
    system_register_commands(&test_cmd_list);
#endif
}
