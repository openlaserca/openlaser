# Probing Guide 3: Limit Inputs (LX/LY) and HR4988 Driver Pins

Images:
- [drivers_pins.jpg](drivers_pins.jpg): all 28 pins of both HR4988 chips, numbered and named.
- [mcu_pins.jpg](mcu_pins.jpg): MCU pin numbers (orientation verified).

Driver pin numbers come from the **Heroic HR4988 datasheet, V1.2 (2020),
QFN28 pin table**. Pin 1 is the top-left corner on both chips: a silkscreen
blob plus a dot on the package.

**Setup:** board unpowered, everything unplugged, meter in **resistance
mode**.

## Part 1: Limit inputs LX and LY

Probe the connector from the **back of the board**, where each hole is
labelled (5V · GND · LX · LY · GND).

**1a. Pull-ups.** Measure LX and LY each against:

| | to GND | to 3V3 (MCU pin 24) | to 5V (connector 5V pin) |
|---|---|---|---|
| LX | | | |
| LY | | | |

A reading of about 1–10 kΩ to 3V3 or 5V is a pull-up. That's normal for
endstops and tells us the switch polarity.

**1b. MCU pin.** One probe on LX, then drag the other slowly along the MCU
pin feet, one side at a time. There may be a series resistor (often
1–10 kΩ), so watch for any **low steady reading**, not just ~0 Ω. Note the
MCU pin number and the reading. Repeat for LY.

EX1–EX3 aren't used on this machine. Same method later when convenient.

## Part 2: HR4988 drivers

QFN pins are tiny. Touch the **small solder fillet at the chip's edge**
with a needle probe, not the chip body.

**2a. Orientation check (do first, per chip).**

| Driver pin | Measure to | Expect |
|---|---|---|
| 3 and 18 (GND) | GND | ~0 Ω |
| 22 and 28 (VBB) | 24V pin on the power connector | ~0 Ω |

If these don't match, **stop**: the pin-1 corner would be wrong.

**2b. Which motor is which.** Measure pins **1, 21, 24, 26** (motor outputs)
to the motor connector pins (B− · B+ · A+ · A−). Note which connector (X or Y)
and which label each reaches. This confirms the left chip drives Y and the
right chip drives X.

**2c. Control lines to the MCU.** For each driver, put one probe on the pin
and drag the other along the MCU pin feet:

| Driver pin | Signal | Expect |
|---|---|---|
| 16 | STEP | an MCU pin (one per driver) |
| 19 | DIR | an MCU pin (one per driver) |
| 2 | /ENABLE (active low) | an MCU pin, possibly **shared** by both drivers: check left pin 2 ↔ right pin 2 |

**2d. Strapping pins.** Measure each to GND and to driver pin 15 (VDD):

| Driver pin | Signal | How to read it |
|---|---|---|
| 9, 10, 11 | MS1, MS2, MS3 (microstep select) | ~0 Ω to VDD or GND = strapped. The chip has **internal pull-downs** (datasheet: MS1 100 kΩ, MS2 50 kΩ, MS3 100 kΩ), so a 50–100 kΩ reading to GND just means "not strapped". If neither, sweep the MCU pins. |
| 12, 14 | /RESET, /SLEEP | Often tied together and to VDD. Check 12 ↔ 14, then to VDD, then the MCU pins. |
| 15 | VDD (logic supply) | ~0 Ω to 3V3 (MCU pin 24) or to 5V? |

Microstep setting from the datasheet (MS1 MS2 MS3): L L L = full step,
H L L = 1/2, L H L = 1/4, H H L = 1/8, H H H = 1/16. Steps/mm in the firmware
depend on this.

## Results template

```
1a: LX  GND=__ 3V3=__ 5V=__     LY  GND=__ 3V3=__ 5V=__
1b: LX -> MCU pin __ (__ ohm)    LY -> MCU pin __ (__ ohm)

Left driver:   2a GND ok? __  VBB ok? __
               2b pin1->__  pin21->__  pin24->__  pin26->__  (connector X/Y)
               2c STEP->MCU __   DIR->MCU __   /EN->MCU __
               2d MS1=__ MS2=__ MS3=__  /RST=__ /SLP=__  VDD=3V3/5V
Right driver:  (same)
/ENABLE shared between drivers? __
```
