/*
  hqpi_reset.S - HQPI V1.4 reset handler: make the outputs safe FIRST

  Part of OpenLaser. GPLv3-or-later (see LICENSE).

  Overrides the framework's weak Reset_Handler (startup_gd32f30x_hd.S). The
  original runs the .data copy and .bss zero-fill at the 8 MHz reset clock
  BEFORE SystemInit(), which is where openlaser_early_init() used to be
  called: the laser LO pin (PA1) floated for that whole time (~2-3 ms with
  this firmware's RAM size), longer than the laser PSU's <= 1 ms response.

  This version calls openlaser_early_init() as its very first action, so the
  float after a reset (watchdog recovery, brown-out, power-up) shrinks to the
  few microseconds the core needs to fetch the first instructions. The rest
  is identical to the framework's handler. SystemInit() still calls
  openlaser_early_init() again (idempotent, harmless).

  Requirements on openlaser_early_init(), which runs before RAM is set up:
    - no global/static variables (.data/.bss are not initialised yet);
    - no FPU instructions (the FPU is enabled later, in SystemInit()).
  Both are checked in the compiled image (docs/safety.md).
*/

  .syntax unified
  .cpu cortex-m4
  .thumb

  .section .text.Reset_Handler
  .global  Reset_Handler
  .type    Reset_Handler, %function
Reset_Handler:
  bl    openlaser_early_init       /* outputs safe before anything else */

/* Copy the data segment initializers from flash to SRAM */
  movs  r1, #0
  b     LoopCopyDataInit
CopyDataInit:
  ldr   r3, =_sidata
  ldr   r3, [r3, r1]
  str   r3, [r0, r1]
  adds  r1, r1, #4
LoopCopyDataInit:
  ldr   r0, =_sdata
  ldr   r3, =_edata
  adds  r2, r0, r1
  cmp   r2, r3
  bcc   CopyDataInit
  ldr   r2, =_sbss
  b     LoopFillZerobss
/* Zero fill the bss segment. */
FillZerobss:
  movs  r3, #0
  str   r3, [r2]
  adds  r2, r2, #4
LoopFillZerobss:
  ldr   r3, =_ebss
  cmp   r2, r3
  bcc   FillZerobss
/* Clock system initialization (calls openlaser_early_init() again). */
  bl    SystemInit
/* Static constructors (C++) */
  bl    __libc_init_array
/* Application entry point */
  bl    main
  bx    lr
  .size Reset_Handler, .-Reset_Handler
