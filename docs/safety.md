# Safety

Laser safety comes first. Software alone is **never** sufficient emergency
protection.

## Bench rules (all milestones until laser validation)

1. The laser PSU's fire/enable input is **electrically disconnected** while
   OpenLaser development firmware runs. Use a logic analyzer or scope on the
   output pins instead.
2. Disconnect the motors until step/dir timing has been verified on a logic
   analyzer.
3. Never run `unlock`, `mass_erase`, option-byte writes or
   read-protection changes. Never try to recover the Cloudray firmware.
4. Every flash operation needs explicit owner approval. Upload is disabled
   in `platformio.ini`.

## Firmware requirements and current status

| Requirement | Status |
|---|---|
| Laser OFF at power-up / during MCU init | `bringup`: no GPIO is touched. grblHAL: depends on the board map polarity and the external pull resistors (TODO hw). |
| Reset disables laser | Hardware-dependent: GPIOs float during reset. External pulls must hold OFF (TODO hw). |
| Watchdog reset → laser off | `bringup`: FWDGT about 1 s. grblHAL driver: **no watchdog yet** (defect D4). |
| Communication loss | grblHAL finishes the buffered motion and then idles. M3/M4 power only applies during motion in laser mode (`$32=1`). Still TODO: a USB-disconnect → feed-hold/reset policy. |
| Invalid G-code never fires the laser | Handled by the grblHAL parser (error → line rejected). To be tested. |
| Fault → safe state | **D1 fixed:** limit interrupts on EXTI 5–15 used to hang the MCU in `Default_Handler` with outputs frozen. Still TODO: a HardFault handler that forces laser pins OFF before resetting. |
| Laser off during homing / config / diagnostics | grblHAL disables the spindle/laser during homing and `$` settings writes. To be verified on the scope. |
