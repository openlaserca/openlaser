/*
  bringup/laser_test.h - guarded laser-signal bench tests (see laser_test.c)

  Part of OpenLaser. GPLv3-or-later (see LICENSE).
*/

#ifndef OPENLASER_BRINGUP_LASER_TEST_H
#define OPENLASER_BRINGUP_LASER_TEST_H

#include <stdint.h>

void laser_test_safe(void);
void laser_test_report(void (*puts_fn)(const char *), void (*putdec_fn)(uint32_t));
/* Returns 0 if the line is not a laser-test command (or is "off", which the
   motor test also handles); "" on success; otherwise an error message. */
const char *laser_test_command(const char *line, void (*puts_fn)(const char *));

#endif
