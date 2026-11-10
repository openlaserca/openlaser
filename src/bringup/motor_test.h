/*
  bringup/motor_test.h - manual stepper bring-up commands (see motor_test.c)

  Part of OpenLaser. GPLv3-or-later (see LICENSE).
*/

#ifndef OPENLASER_BRINGUP_MOTOR_TEST_H
#define OPENLASER_BRINGUP_MOTOR_TEST_H

#include <stdint.h>
#include <stdbool.h>

void motor_test_init(void);
void motor_test_safe(void);
uint32_t motor_test_dac_code(void);
bool motor_test_active(void);   /* drivers released from reset */
void motor_test_report(void (*puts_fn)(const char *), void (*putdec_fn)(uint32_t));
/* Returns "" on success, otherwise an error message (never NULL). */
const char *motor_test_command(const char *line, void (*puts_fn)(const char *), void (*putdec_fn)(uint32_t));

#endif
