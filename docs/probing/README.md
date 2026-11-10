# Probing Guide 1: MCU, CH341, USB, SWD

Images: [mcu_pins.jpg](mcu_pins.jpg) (every MCU pin numbered and named) and
[ch341_area.jpg](ch341_area.jpg) (numbered probe points 1–16).

## Setup

- **Board unpowered:** no 24 V, no USB, nothing plugged into any connector.
- Use the meter in **resistance mode** (200 Ω range), not just continuity
  beep. Many meters only beep below about 30–50 Ω, so a path through a
  100 Ω series resistor would be missed.
- Use needle-tip probes. MCU pin pitch is 0.5 mm. Touch the **pin foot
  where it meets the pad**, and don't bridge two pins.
- **Reference GND:** any connector pin labelled GND, for example the GND
  pin next to EX1.

How to read the results:

| Reading | Meaning |
|---|---|
| ~0 Ω | Same net |
| ~100 Ω / 1 kΩ / … | Connected through that resistor |
| Hundreds of kΩ, MΩ, or a slowly drifting value | Not connected; you're seeing other chips' leakage |

## Step 0: Orientation check (do this first)

This checks that the pin numbering in `mcu_pins.jpg` is right.

1. Put the black probe on GND.
2. Touch MCU pins **8, 23, 35, 47**. Each should read **~0 Ω**.
3. Touch pins **9, 24, 36, 48**. These should **not** read ~0 Ω to GND.
4. Measure between 24 and 36, and between 36 and 48. Each pair should read
   **~0 Ω** (all the 3.3 V pins are one net).

If GND turns up on other pin numbers, **stop and tell me**. That would mean
the pin-1 corner is wrong, and every other result would be mis-numbered.

## Step 1: Which MCU pins talk to the CH341 (UART)

For each MCU pin below, keep one probe on the pin. With the other probe,
touch **both ends** of parts 1–16 in `ch341_area.jpg`, then the CH341's own
pins.

| Order | MCU pin | Name | Why |
|---|---|---|---|
| 1st | 30 | PA9 | USART0 TX (most common choice) |
| 1st | 31 | PA10 | USART0 RX |
| if 30/31 give nothing | 12, 13 | PA2, PA3 | USART1 |
| if still nothing | 21, 22 | PB10, PB11 | USART2 |

Expected result: two MCU pins each read **~0 Ω to one end** of a numbered
part, and that part's **value to the other end**. Record it as, for
example, "pin 30 → part 9, left end 0 Ω, right end 100 Ω".

For the CH341 side, the side of the chip and the pin count from a corner is
enough, for example "CH341 left side, 3rd pin from the top". I couldn't
get WCH's datasheet to load, so I won't name the CH341 pins myself.

## Step 2: Native USB pins (expected unused)

MCU pins **32 (PA11)** and **33 (PA12)**: measure each against:

- both ends of both 47 Ω resistors (the pink boxes);
- the USB-B socket's data pins, which are the small pads beside the socket
  on the back of the board.

Expected: **no connection**. If either connects, tell me: it would mean
the native USB pins are wired too.

## Step 3: Crystal pins (expected unused)

Measure MCU pins **5 (PD0)** and **6 (PD1)** against GND and against 3.3 V
(pin 24). Expected: either open, or tied straight to GND or 3.3 V.

## Step 4: 4-pin header (likely SWD)

The header is the row of 4 holes under the MCU. **Pin 1 is the square pad**,
on the right as seen in photo 0001. Measure each header pin against:

| Header pin | Check against | Expect if SWD |
|---|---|---|
| 1–4 | GND | one ~0 Ω |
| 1–4 | MCU pin 24 (3V3) | one ~0 Ω |
| 1–4 | MCU pin 34 (PA13 SWDIO) | one ~0 Ω |
| 1–4 | MCU pin 37 (PA14 SWCLK) | one ~0 Ω |
| 1–4 | MCU pin 30 / 31 (UART) | in case the header is a serial port instead |

## Step 5: Reset and boot strapping

- **Pin 44 (BOOT0):** measure resistance to GND. Expect about 10 kΩ
  (a pull-down, so the MCU boots from flash).
- **Pin 7 (NRST):** does it connect to one side of the Reset button? Also
  check whether it reaches a header pin.

## Results template (copy and fill in)

```
Step 0: GND on 8/23/35/47: __ __ __ __   3V3 24-36 / 36-48: __ __
Step 1: UART pins: MCU __ -> part __ (end __ = __ ohm), CH341 pin __
                   MCU __ -> part __ (end __ = __ ohm), CH341 pin __
Step 2: PA11/PA12 connected?  __ / __
Step 3: pin 5: __   pin 6: __
Step 4: header pin1=__ pin2=__ pin3=__ pin4=__
Step 5: BOOT0 to GND = __ ohm;  NRST -> reset button? __
```

- `sense_resistors.jpg`: upright crop of photo 2904 showing the X/Y connector labels and each driver's sense resistors (X: R470 = 0.47 Ω, Y: R360 = 0.36 Ω).
- `x_connector_r470.jpg`: owner photo IMG_2912 (2026-11-10, metadata stripped): test motor plugged into the X connector; the X driver's two sense resistors read R470, the Y driver's R360.
