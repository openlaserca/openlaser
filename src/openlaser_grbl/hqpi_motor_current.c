/*
  hqpi_motor_current.c - HR4988 motor current from grblHAL $140 (X) / $141 (Y)

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Hardware (docs/pinout.md, calibrated powered 2026-11-10):
    - REF (pin 17) of BOTH HR4988s is driven by PA5 = DAC1_OUT, and REF
      follows the DAC directly (DAC 0 / 1000 / 3300 mV -> REF 5 mV / 1.0 V / 3.3 V).
    - Current limit I = REF / (8 x Rsense). Rsense from part markings:
      "X" connector driver "R470" = 0.47 ohm (max ~880 mA at REF 3.3 V),
      "Y" connector driver "R360" = 0.36 ohm (max ~1150 mA).
      With HQPI_SWAP_XY the X AXIS runs on the "Y" driver (and vice versa).

  One shared REF means the two axes cannot be set independently. The firmware
  uses the LOWER of the two requested REF voltages, so no motor ever runs
  above the current set for it, and reports what each axis really gets
  ($I: [OPENLASER:...]).
*/

#include <string.h>
#include "driver.h"
#include "grbl/hal.h"
#include "grbl/settings.h"
#include "grbl/report.h"
#include "grbl/nvs_buffer.h"
#include "gd32f30x_dac.h"     /* not pulled in by the driver's libopt */
#include "hqpi_pins.h"
#include "hqpi_motor_current.h"

/* Sense resistor of the driver each AXIS runs on (HQPI_SWAP_XY, board_config.h). */
#if HQPI_SWAP_XY
#define RSENSE_X_MOHM        360U     /* X axis on the "Y" connector driver (R360) */
#define RSENSE_Y_MOHM        470U     /* Y axis on the "X" connector driver (R470) */
#define MC_LIMITS_TEXT       "X max 1145, Y max 877 (axes swapped: X motor on the board's Y connector)"
#else
#define RSENSE_X_MOHM        470U
#define RSENSE_Y_MOHM        360U
#define MC_LIMITS_TEXT       "X max 877, Y max 1145"
#endif
#define REF_MAX_MV           3300U
#define MAX_X_MA             ((REF_MAX_MV * 1000U) / (8U * RSENSE_X_MOHM))   /* 877, or 1145 swapped */
#define MAX_Y_MA             ((REF_MAX_MV * 1000U) / (8U * RSENSE_Y_MOHM))   /* 1145, or 877 swapped */

#ifndef OPENLASER_DEFAULT_CURRENT_MA
#define OPENLASER_DEFAULT_CURRENT_MA 500U   /* safe for any NEMA17 incl. the 0.5-0.6 A bench motor */
#endif

typedef struct {
    uint16_t ma[2];          /* X, Y requested current */
} motor_current_settings_t;

static motor_current_settings_t mc;
static nvs_address_t nvs_address;
static uint32_t ref_mv;
static on_report_options_ptr on_report_options;

static uint32_t axis_max_ma (uint_fast8_t axis)
{
    return axis == X_AXIS ? MAX_X_MA : MAX_Y_MA;
}

static uint32_t ma_to_ref_mv (uint32_t ma, uint32_t rsense_mohm)
{
    return (ma * 8U * rsense_mohm + 500U) / 1000U;
}

static uint32_t ref_to_ma (uint32_t mv, uint32_t rsense_mohm)
{
    return (mv * 1000U) / (8U * rsense_mohm);
}

/* Program the DAC: REF = lower of the two axes' requested REF voltages. */
static void apply_current (void)
{
    uint32_t rx = ma_to_ref_mv(mc.ma[X_AXIS], RSENSE_X_MOHM);
    uint32_t ry = ma_to_ref_mv(mc.ma[Y_AXIS], RSENSE_Y_MOHM);

    ref_mv = rx < ry ? rx : ry;
    if(ref_mv > REF_MAX_MV)
        ref_mv = REF_MAX_MV;

    dac_data_set(DAC1, DAC_ALIGN_12B_R, (uint16_t)((ref_mv * 4095U + REF_MAX_MV / 2U) / REF_MAX_MV));
}

static void dac_init (void)
{
    /* Early init drove PA5 LOW (0 V). Enable the DAC at 0 first, then hand the
       pin to the analog function, so REF never sees more than requested. */
    rcu_periph_clock_enable(RCU_DAC);
    dac_trigger_disable(DAC1);
    dac_wave_mode_config(DAC1, DAC_WAVE_DISABLE);
    dac_output_buffer_enable(DAC1);
    dac_data_set(DAC1, DAC_ALIGN_12B_R, 0U);
    dac_enable(DAC1);
    gpio_init(HQPI_DRV_VREF_PORT, GPIO_MODE_AIN, GPIO_OSPEED_2MHZ, BIT(HQPI_DRV_VREF_PIN));
}

/* ---- settings ------------------------------------------------------------- */

static status_code_t set_current (setting_id_t id, uint_fast16_t value)
{
    uint_fast8_t axis = (uint_fast8_t)(id - Setting_AxisStepperCurrent);

    if(axis > Y_AXIS)
        return Status_SettingDisabled;
    if(value > axis_max_ma(axis))
        return Status_SettingValueOutOfRange;

    mc.ma[axis] = (uint16_t)value;
    apply_current();

    return Status_OK;
}

static uint32_t get_current (setting_id_t id)
{
    uint_fast8_t axis = (uint_fast8_t)(id - Setting_AxisStepperCurrent);

    return axis <= Y_AXIS ? mc.ma[axis] : 0U;
}

static bool is_xy (const setting_detail_t *setting, uint_fast16_t offset)
{
    (void)setting;
    return offset <= Y_AXIS;     /* no Z driver on the HQPI */
}

static const setting_detail_t mc_settings[] = {
    { Setting_AxisStepperCurrent, Group_Axis0, "-axis motor current", "mA", Format_Integer, "###0", "0", "1145",
      Setting_NonCoreFn, set_current, get_current, is_xy, { .subgroups = On, .increment = 1 } }
};

static const setting_descr_t mc_descriptions[] = {
    { Setting_AxisStepperCurrent, "Motor current limit in mA. " MC_LIMITS_TEXT " (board sense resistors). "
                                  "Both drivers share one REF: the lower of the two settings decides, see $I." }
};

static void mc_save (void)
{
    hal.nvs.memcpy_to_nvs(nvs_address, (uint8_t *)&mc, sizeof(mc), true);
}

static void mc_restore (void)
{
    mc.ma[X_AXIS] = OPENLASER_DEFAULT_CURRENT_MA;
    mc.ma[Y_AXIS] = OPENLASER_DEFAULT_CURRENT_MA;
    mc_save();
}

static void mc_load (void)
{
    if(hal.nvs.memcpy_from_nvs((uint8_t *)&mc, nvs_address, sizeof(mc), true) != NVS_TransferResult_OK ||
        mc.ma[X_AXIS] > MAX_X_MA || mc.ma[Y_AXIS] > MAX_Y_MA)
        mc_restore();

    apply_current();
}

static void on_report (bool newopt)
{
    on_report_options(newopt);

    if(!newopt) {
        char buf[100];
        strcpy(buf, "[OPENLASER:REF=");
        strcat(buf, uitoa(ref_mv));
        strcat(buf, "mV X=");
        strcat(buf, uitoa(ref_to_ma(ref_mv, RSENSE_X_MOHM)));
        strcat(buf, "mA Y=");
        strcat(buf, uitoa(ref_to_ma(ref_mv, RSENSE_Y_MOHM)));
        strcat(buf, "mA (shared REF)]" ASCII_EOL);
        hal.stream.write(buf);
#if HQPI_SWAP_XY
        hal.stream.write("[OPENLASER:XY SWAPPED - X motor on the board's Y connector, Y motor on X]" ASCII_EOL);
#endif
        report_plugin("OpenLaser HQPI motor current", "0.1");
    }
}

void hqpi_motor_current_init (void)
{
    static setting_details_t details = {
        .settings = mc_settings,
        .n_settings = sizeof(mc_settings) / sizeof(setting_detail_t),
        .descriptions = mc_descriptions,
        .n_descriptions = sizeof(mc_descriptions) / sizeof(setting_descr_t),
        .save = mc_save,
        .load = mc_load,
        .restore = mc_restore
    };

    dac_init();

    if((nvs_address = nvs_alloc(sizeof(motor_current_settings_t)))) {
        on_report_options = grbl.on_report_options;
        grbl.on_report_options = on_report;
        settings_register(&details);
    }
}
