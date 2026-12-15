# Hardware Components — Current Firmware

This list follows the pin assignments and interfaces in [`../src/main.ino`](../src/main.ino). Confirm exact part numbers, ratings, and wiring against the physical components before powering the prototype.

## Components

| Component | Qty | Purpose / notes |
|---|---:|---|
| Arduino Uno R3 | 1 | Main controller |
| L298 / L298N motor driver | 1 | H-bridge for reversible DC motor |
| Reversible DC motor | 1 | Moves the elevator cabin |
| IR floor sensors | 3 | One per floor; active LOW in firmware |
| Cabin request push buttons | 3 | Active-LOW inputs |
| Hall-call push buttons | 3 | Active-LOW inputs |
| Emergency NO push button | 1 | A0 active HIGH; external 10kΩ pull-down required |
| Reset NO push button | 1 | D7 active LOW with `INPUT_PULLUP` |
| Emergency indicator LED | 1 | D0 output; D0 is also Serial RX |
| SN74LS47N BCD-to-seven-segment decoder | 1 | Drives a common-anode seven-segment display |
| Common-anode seven-segment display | 1 | Shows floor index 0–2; value 3 indicates unknown |
| Current-limiting resistors | As required | One per segment, sized for the display and decoder |
| Buzzer / speaker | 1 | A1 tone output |
| External motor power supply | 1 | Must match motor and driver ratings |
| 10kΩ pull-down resistor | 1 | Emergency input A0 to GND |
| Wiring and common ground | As required | Correctly rated interconnections |

## Arduino Uno Pin Assignment

| Arduino pin | Component / signal | Notes |
|---|---|---|
| A0 | Emergency input | NO button to +5V; 10kΩ pull-down to GND |
| A1 | Buzzer / speaker | `tone()` / `noTone()` |
| A2 | Hall-call button, floor index 1 | Active LOW |
| A3 | Hall-call button, floor index 2 | Active LOW |
| A4 | SN74LS47N input A | BCD least-significant bit |
| A5 | SN74LS47N input B | BCD second bit |
| D0 | Emergency indicator LED | Conflicts with hardware Serial RX |
| D2 | Cabin button, floor index 2 | Active LOW |
| D3 | Cabin button, floor index 1 | Active LOW |
| D4 | Cabin button, floor index 0 | Active LOW |
| D5 | L298 IN1 | Motor direction |
| D6 | L298 IN2 | Motor direction |
| D7 | Reset button | NO to GND; `INPUT_PULLUP` |
| D8 | Hall-call button, floor index 0 | Active LOW |
| D9 | L298 ENA | PWM speed control |
| D10 | IR sensor, floor index 0 | Active LOW |
| D11 | IR sensor, floor index 1 | Active LOW |
| D12 | IR sensor, floor index 2 | Active LOW |

The firmware uses zero-based floor indices (0, 1, 2). Map these indices to the physical labels used on the model.

## SN74LS47N and Seven-Segment Display

- Use a common-anode seven-segment display.
- Connect the decoder outputs to the corresponding segment pins through current-limiting resistors.
- Connect the display common-anode pin(s) to the appropriate positive supply as required by the component datasheet.
- Arduino A4 → SN74LS47N A input (pin 7).
- Arduino A5 → SN74LS47N B input (pin 1).
- Hold SN74LS47N C input (pin 2) and D input (pin 6) LOW; the sketch only writes the two least-significant BCD bits and displays values 0–3.
- Connect decoder control pins LT, RBI, and BI/RBO to their inactive logic levels according to the SN74LS47N datasheet.
- Do not connect A4/A5 to I2C devices while they are used as display outputs.

Check the exact SN74LS47N package pinout and display datasheet before wiring. Do not rely on a Proteus symbol's visual pin placement.

## Motor Driver and Power

- L298 IN1 → D5; IN2 → D6; ENA → D9.
- Remove the ENA jumper if using D9 for PWM on a typical L298N breakout.
- Supply the motor from a suitable external motor supply; never power the motor from an Arduino GPIO pin.
- Connect Arduino GND and driver logic/power reference GND as required by the driver module.
- Confirm the driver logic supply, motor supply, current rating, heatsinking, and motor stall current before operation.
- Secure the cabin and provide a mechanical catch before testing direction or speed.

## Emergency and Reset Inputs

- Emergency NO button connects A0 to +5V when pressed.
- A 10kΩ pull-down connects A0 to GND so the input remains LOW when released.
- Reset NO button connects D7 to GND when pressed; firmware uses `INPUT_PULLUP`.
- The firmware input/latch is not a safety-rated motor power cut-off. A physical prototype requires an independently engineered emergency stop that removes motor drive power.

## Important Pin Caveat

D0 is assigned to the emergency indicator LED, but D0 is also the Arduino Uno hardware Serial RX pin. This can interfere with Serial communication and sketch uploading. Disconnect the LED circuit during upload if necessary, and consider moving the LED to a free pin only after updating the firmware and wiring together.

## Physical Prototype Warning

Validate sensor output polarity, motor/driver compatibility, power supply, current limits, mechanical retention, braking, independent upper/lower travel limits, and emergency power isolation before physical tests. This educational prototype is not a certified elevator and must never carry passengers.
