# Probing Guide 2: Laser Outputs (LO and PWM)

Image: [laser_area.jpg](laser_area.jpg). It shows numbered probe points 1–23
(8 and 13 are the small transistors) and the LO, PWM and EX3 connector pins.

These two signals matter most for safety. We need to know **which MCU pins
drive them** and **what level they sit at while the MCU is in reset or
erased**, so the firmware never relies on assumptions about the laser's
idle state.

## Setup

- **Board unpowered,** laser PSU and every other cable unplugged.
- Use the meter in **resistance mode.**
- Probe the connector pins from the **back of the board.** The solder
  joints are large there, and each hole has its label printed beside it
  (24V · GND · NC · LO, and PWM · GND · NC).

## Step A: Idle and reset-state resistance (most important)

Record each value. "OL" (open) is a valid answer.

| From | To GND | To 5V (5V pin on the LX/LY connector) | To 24V (power connector) |
|---|---|---|---|
| LO | | | |
| PWM | | | |
| EX3 | | | |

These readings show whether the board itself holds each line in a defined
state when nothing drives it, for example a pull-up to 5 V or a transistor
that is off by default.

## Step B: First part on each line

Put one probe on the **LO** pin. With the other, touch both ends of parts
1–23 and **every leg** of transistors 8 and 13. Note every reading under
about 1 kΩ. Repeat for **PWM**.

Example notes: "LO → 13 right leg 0 Ω", "PWM → 3 top 0 Ω".

## Step C: Transistor legs

For each of transistors 8 and 13, measure every leg to GND and record it
as, for example, "13: top-left 0 Ω (GND)".

## Step D: Find the MCU pins

Start from the part on the far side of each transistor's input, usually a
resistor connected to a transistor leg that isn't GND and isn't the
connector.

1. Put one probe on the other end of that resistor.
2. Drag the other probe slowly along the MCU pin feet, one side at a time,
   using [mcu_pins.jpg](mcu_pins.jpg) for numbering.
3. Note the pin number that reads about 0 Ω.

**Try MCU pin 29 (PA8) first.** It is the timer output the current driver
uses for laser PWM, so it would be convenient if PWM lands there. Other
PWM-capable candidates are pins 10–13 and 16–19.

When you've found each MCU pin, also measure **that MCU pin to GND and to
3V3 (pin 24).** A pull-down there means the output is off while the MCU is
in reset.

## Results template

```
A: LO   GND=__  5V=__  24V=__
   PWM  GND=__  5V=__  24V=__
   EX3  GND=__  5V=__  24V=__
B: LO  -> part __ (__ end / leg) = __ ohm
   PWM -> part __ (__ end / leg) = __ ohm
C: Q8 legs to GND: __      Q13 legs to GND: __
D: LO  driven from MCU pin __ ; that pin to GND=__ 3V3=__
   PWM driven from MCU pin __ ; that pin to GND=__ 3V3=__
```
