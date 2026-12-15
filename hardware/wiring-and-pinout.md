# Hardware Wiring and Pinout

This document reflects the current firmware in [`../src/main.ino`](../src/main.ino). It describes the Arduino signal mapping; always verify the exact module and IC pinouts against their datasheets before wiring.

## Arduino Uno Pin Map

| Arduino pin | Connection | Firmware configuration |
|---|---|---|
| A0 | Emergency NO button signal | `INPUT`, active HIGH, external 10kΩ pull-down to GND |
| A1 | Buzzer / speaker | Tone output |
| A2 | Hall-call button, floor index 1 | `INPUT_PULLUP`, active LOW |
| A3 | Hall-call button, floor index 2 | `INPUT_PULLUP`, active LOW |
| A4 | SN74LS47N A input (pin 7) | Digital output, BCD bit 0 |
| A5 | SN74LS47N B input (pin 1) | Digital output, BCD bit 1 |
| D0 | Emergency indicator LED | Output; also hardware Serial RX |
| D2 | Cabin button, floor index 2 | `INPUT_PULLUP`, active LOW |
| D3 | Cabin button, floor index 1 | `INPUT_PULLUP`, active LOW |
| D4 | Cabin button, floor index 0 | `INPUT_PULLUP`, active LOW |
| D5 | L298 IN1 | Motor direction |
| D6 | L298 IN2 | Motor direction |
| D7 | Reset NO button | `INPUT_PULLUP`, pressed LOW |
| D8 | Hall-call button, floor index 0 | `INPUT_PULLUP`, active LOW |
| D9 | L298 ENA | PWM enable |
| D10 | IR sensor, floor index 0 | `INPUT_PULLUP`, active LOW |
| D11 | IR sensor, floor index 1 | `INPUT_PULLUP`, active LOW |
| D12 | IR sensor, floor index 2 | `INPUT_PULLUP`, active LOW |

Firmware floor indices are 0, 1, and 2. Confirm which physical floor label corresponds to each index before mounting the sensors and buttons.

## Request Buttons

All six request buttons use `INPUT_PULLUP`; each normally-open button connects its Arduino input pin to GND when pressed.

| Request type | Floor index 0 | Floor index 1 | Floor index 2 |
|---|---|---|---|
| Cabin button | D4 | D3 | D2 |
| Hall-call button | D8 | A2 | A3 |

Do not connect these inputs to +5V when pressed; the firmware expects active LOW.

## IR Floor Sensors

- Sensor outputs connect to D10, D11, and D12 for floor indices 0, 1, and 2.
- The firmware configures each input as `INPUT_PULLUP`.
- Detection is active LOW (`IR_ACTIVE = LOW`).
- Provide a common GND and the correct sensor supply voltage.
- Align each sensor with its floor marker and test one sensor at a time before full integration.

## SN74LS47N and Seven-Segment Display

The current sketch drives only two BCD bits:

| Arduino | SN74LS47N input | IC pin |
|---|---|---:|
| A4 | A (least-significant bit) | 7 |
| A5 | B | 1 |
| GND / LOW | C | 2 |
| GND / LOW | D | 6 |

- Use a common-anode seven-segment display.
- Connect outputs a–g from the decoder to the matching display segments through current-limiting resistors.
- Connect the display common anode(s) and decoder supply pins according to the datasheets.
- Set LT, RBI, and BI/RBO to their inactive levels as specified by the SN74LS47N datasheet.
- The sketch displays 0, 1, and 2 for the three floor indices. It sends value 3 when the current floor is unknown.
- A4/A5 are not available for I2C while being used as digital BCD outputs.

## L298 Motor Driver

| Arduino | L298 signal |
|---|---|
| D5 | IN1 |
| D6 | IN2 |
| D9 | ENA (PWM) |

- Connect the motor to the driver's output terminals.
- Use an external motor supply matched to the motor and driver.
- Remove the ENA jumper on a typical L298N breakout when D9 controls PWM.
- Connect grounds as required so the Arduino and driver share a valid logic reference.
- Confirm actual motor direction with the cabin safely secured; if UP and DOWN are reversed, correct the direction mapping in firmware and tests together.
- Never connect the motor directly to an Arduino pin or use the Arduino 5V pin as the motor supply.

## Emergency and Reset

**Emergency input:**
- Connect one side of the normally-open emergency button to +5V.
- Connect the other side to A0.
- Add a 10kΩ pull-down resistor from A0 to GND.
- Released = LOW; pressed = HIGH.
- Do not leave A0 floating.

**Reset input:**
- Connect a normally-open reset button between D7 and GND.
- Firmware uses `INPUT_PULLUP`; released = HIGH, pressed = LOW.

The firmware emergency latch is not a certified safety circuit and does not replace an independent hardware motor power cut-off. A physical build requires a separately engineered emergency-stop path and independent travel-limit protection.

## Buzzer and Serial

- Buzzer/speaker signal → A1; return → GND, using a component appropriate for the output circuit.
- The sketch uses `tone()` and `noTone()`.
- Serial Monitor baud rate: 9600.
- D0 is also assigned as the emergency indicator LED, but D0 is the Uno's hardware Serial RX pin. This may cause upload or serial-input conflicts; disconnect the LED connection during upload if needed.

## Physical Test Checklist

- [ ] Verify all grounds and supply voltages before connecting the motor.
- [ ] Confirm each request button reads active LOW.
- [ ] Confirm each IR sensor reads active LOW only at its intended floor marker.
- [ ] Confirm the seven-segment display shows 0, 1, and 2 correctly.
- [ ] Confirm motor direction at low-risk conditions with the cabin mechanically secured.
- [ ] Verify emergency input idle level and pressed level before enabling motor power.
- [ ] Provide mechanical retention and independent travel limits before full movement tests.

Proteus results do not certify physical safety. Never test with a person or body part beneath a suspended cabin.
