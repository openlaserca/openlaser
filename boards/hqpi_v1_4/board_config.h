/*
  board_config.h - Cloudray HQPI V1.4 board-level configuration for OpenLaser

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  STATUS: UNVERIFIED. Every value below that describes hardware is a TODO
  until confirmed against the physical V1.4 PCB. See docs/hardware.md and
  docs/pinout.md for the verification checklist.
*/

#ifndef OPENLASER_HQPI_V1_4_BOARD_CONFIG_H
#define OPENLASER_HQPI_V1_4_BOARD_CONFIG_H

#define BOARD_NAME "Cloudray HQPI V1.4"

// Set to 1 only after every pin in board_map.h has been verified on a real
// V1.4 board and recorded in docs/pinout.md with evidence (continuity /
// scope trace). Until then the HQPI build refuses to compile.
#define HQPI_V1_4_PINMAP_VERIFIED 0

// ---------------------------------------------------------------------------
// MCU / clock
// ---------------------------------------------------------------------------
// VERIFIED (by user report, re-confirm from chip marking): GD32F303CCT6, LQFP48.
//
// TODO(hw): crystal frequency. The GD32 SPL SystemInit() assumes an 8 MHz
// HXTAL (HXTAL_VALUE) and configures 120 MHz via PLL. If the board has no
// crystal, or a different one, SystemInit() spins forever in a while(1) loop
// on HXTAL timeout (no outputs are driven, so this is safe but non-functional).
// Read the marking on the crystal can next to the MCU (pins 5/6, PD0/PD1).

// ---------------------------------------------------------------------------
// Axes
// ---------------------------------------------------------------------------
// The HQPI is a 2-axis (X/Y) controller. grblHAL core requires N_AXIS >= 3,
// so Z must be mapped to *something*. TODO(hw): find an unused, unconnected
// MCU pin for Z step/dir, or confirm the board brings out a Z/rotary header.

// ---------------------------------------------------------------------------
// Laser
// ---------------------------------------------------------------------------
// TODO(hw): identify the laser PWM (IN) and laser enable / TTL (L or TH) nets,
// which MCU pins drive them, through what buffer (optocoupler? transistor?)
// and the idle polarity. The laser PSU must see "OFF" while the MCU is in
// reset (pins floating) - confirm the external pull resistors on these nets.

#endif
