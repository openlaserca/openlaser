/*
  openlaser_plugins.c - OpenLaser additions to grblHAL on the HQPI V1.4

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  grblHAL calls my_plugin_init() once at startup (overriding the core's weak
  no-op). Everything OpenLaser adds is started from here.
*/

#include "driver.h"
#include "grbl/hal.h"
#include "grbl/report.h"
#include "grbl/task.h"
#include "hqpi_motor_current.h"

void hqpi_status_led_init (void);
void hqpi_watchdog_init (void);

/* ---- LO polarity guard ------------------------------------------------------
   The HQPI's LO output drives the MYJG PSU "L" input, which is ACTIVE LOW
   (verified). grblHAL's "spindle enable invert" ($16 bit 0) must therefore
   always be set, or an idle machine holds LO LOW = laser enabled. This was
   observed on the bench (2026-11-10) when the core's factory default ($16=0)
   was in effect. Polarity is a hardware fact, not a preference: if the
   setting is ever cleared (settings reset, $16=0, $RST), force it back.

   The guard wraps the DRIVER's settings handler (hal.settings_changed), so the
   bit is corrected BEFORE the driver applies settings to the pins: LO never
   sees the wrong polarity. (A first version hooked grbl.on_settings_changed,
   which runs after the driver: the setting was restored but PA1 stayed LOW,
   bench test 2026-11-10.) my_plugin_init runs at the end of driver_init, after
   the driver has set hal.settings_changed. */
static settings_changed_ptr driver_settings_changed;

static void lo_polarity_warning (void *data)
{
    (void)data;
    report_message("OpenLaser: $16 bit 0 (laser enable invert) is required on this board "
                   "(LO is active low) and has been forced back on.", Message_Warning);
}

static void lo_polarity_guard (settings_t *s, settings_changed_flags_t changed)
{
    bool forced = false;

    if(!s->pwm_spindle.invert.on) {
        s->pwm_spindle.invert.on = On;
        forced = true;
    }

    driver_settings_changed(s, changed);

    if(forced) {
        settings_write_global();
        task_add_immediate(lo_polarity_warning, NULL);
    }
}

#if !HQPI_LASER_PULLS_FITTED && !defined(OPENLASER_BENCH_BUILD)
static on_report_options_ptr on_report_options_lo;

static void lo_resistor_report (bool newopt)
{
    on_report_options_lo(newopt);
    if(!newopt)
        hal.stream.write("[OPENLASER:LO pull-up (10k PA1-3V3) not fitted - see docs/safety.md]" ASCII_EOL);
}
#endif

#ifdef OPENLASER_BENCH_BUILD
static on_report_options_ptr on_report_options;

static void bench_warning (void *data)
{
    (void)data;
    report_message("OpenLaser BENCH BUILD: laser outputs are not protected during reset. "
                   "Never connect a laser PSU to this board with this firmware.", Message_Warning);
}

static void bench_report (bool newopt)
{
    on_report_options(newopt);
    if(!newopt)
        hal.stream.write("[OPENLASER:BENCH BUILD - never connect a laser PSU]" ASCII_EOL);
}
#endif

void my_plugin_init (void)
{
    hqpi_watchdog_init();                             // first: protects everything after it

    driver_settings_changed = hal.settings_changed;   // set by driver_init before us
    hal.settings_changed = lo_polarity_guard;

    hqpi_status_led_init();
    hqpi_motor_current_init();

#if !HQPI_LASER_PULLS_FITTED && !defined(OPENLASER_BENCH_BUILD)
    on_report_options_lo = grbl.on_report_options;
    grbl.on_report_options = lo_resistor_report;
#endif

#ifdef OPENLASER_BENCH_BUILD
    on_report_options = grbl.on_report_options;
    grbl.on_report_options = bench_report;
    task_run_on_startup(bench_warning, NULL);
#endif
}
