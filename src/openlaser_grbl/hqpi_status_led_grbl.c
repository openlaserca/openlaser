/*
  hqpi_status_led_grbl.c - drive the HQPI status LED (PB0) from grblHAL's state

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Registered through grblHAL's my_plugin_init() hook (overrides the core's weak
  no-op). Chains grbl.on_execute_realtime / on_execute_delay, which the core
  calls continuously from its main loop and during delays. If the main loop
  stops, the LED freezes: that is intended ("frozen = hung").

  The LED follows the machine STATE (idle / run / hold / alarm). It does not
  read or touch any laser or motor pin, so it shows activity with everything
  disconnected. Patterns: src/openlaser/hqpi_status_led.h.
*/

#include "driver.h"
#include "grbl/hal.h"
#include "grbl/system.h"
#include "hqpi_status_led.h"

static on_execute_realtime_ptr prev_on_execute_realtime;
static on_execute_realtime_ptr prev_on_execute_delay;

static ol_led_mode_t led_mode_for(sys_state_t state)
{
    if(state & (STATE_ALARM | STATE_ESTOP))
        return OL_LED_ALARM;
    if(state & (STATE_HOLD | STATE_SAFETY_DOOR | STATE_TOOL_CHANGE))
        return OL_LED_HOLD;
    if(state & (STATE_CYCLE | STATE_JOG | STATE_HOMING))
        return OL_LED_RUN;
    return OL_LED_IDLE;
}

static void led_poll(sys_state_t state)
{
    ol_led_update(led_mode_for(state), hal.get_elapsed_ticks());
}

static void on_realtime(sys_state_t state)
{
    led_poll(state);
    if(prev_on_execute_realtime)
        prev_on_execute_realtime(state);
}

static void on_delay(sys_state_t state)
{
    led_poll(state);
    if(prev_on_execute_delay)
        prev_on_execute_delay(state);
}

void my_plugin_init(void)
{
    /* PB0 was already made a push-pull output (LED on) by early init. */
    prev_on_execute_realtime = grbl.on_execute_realtime;
    grbl.on_execute_realtime = on_realtime;

    prev_on_execute_delay = grbl.on_execute_delay;
    grbl.on_execute_delay = on_delay;
}
