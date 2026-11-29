# Proteus Wiring and Pin Map

This document records the current three-floor Arduino Uno simulation wiring. It is not a substitute for datasheets or a safety review before building the physical prototype.

## Arduino Uno Pin Map

| Arduino pin | Signal / component | Notes |
|---|---|---|
| A0 | Emergency signal | NO push button; LOW normally, HIGH when pressed; 10kΩ pull-down to GND |
| A1 | Speaker | Use tone()/noTone() |
| A4 | I2C SDA | Shared by PCF8574 and LCD |
| A5 | I2C SCL | Shared by PCF8574 and LCD |
| D5 | L298 IN1 | Motor direction |
| D6 | L298 IN2 | Motor direction |
| D7 | Manual Reset button | NO push button to GND; INPUT_PULLUP |
| D9 | L298 ENA through AND gate | PWM enable; simulation value 150 |
| D10 | IR sensor — Floor 1 | Detection active HIGH |
| D11 | IR sensor — Floor 2 | Detection active HIGH |
| D12 | IR sensor — Floor 3 | Detection active HIGH |

D2-D4, D8, A2, and D13 are not used by the current firmware configuration. Avoid using D0/D1 for application I/O while the Virtual Terminal is used for Serial debugging.

## I2C Devices

The Arduino Uno I2C bus is shared on A4 (SDA) and A5 (SCL).

| Device | I2C address | Connections |
|---|---|---|
| PCF8574 | `0x20` | SDA=A4, SCL=A5 |
| 16x2 I2C LCD | `0x27` | SDA=A4, SCL=A5 |

Both devices must share GND with the Arduino and use a suitable supply voltage. Confirm the actual address of each module if replacing the Proteus models.

## PCF8574 Request Buttons

- Address: `0x20` (A0, A1, A2 tied to GND in the current simulation).
- SDA -> Arduino A4; SCL -> Arduino A5.
- Each active button connects its port pin to GND.
- Inputs are active LOW; write `0xFF` before reading the quasi-bidirectional inputs.

| Port | Button |
|---|---|
| P0 | External call — Floor 1 |
| P1 | External call — Floor 2 |
| P2 | External call — Floor 3 |
| P3 | Unused |
| P4 | Internal destination — Floor 1 |
| P5 | Internal destination — Floor 2 |
| P6 | Internal destination — Floor 3 |
| P7 | Unused |

The firmware ignores P3 and P7 because the current prototype has three floors.

## 16x2 I2C LCD

- Model used in Proteus: `I2CLCD16X2GREENADVTEP` (TheEngineeringProjects library).
- Library: `LiquidCrystal_I2C.h`.
- I2C address: `0x27`.
- SDA -> A4; SCL -> A5; VCC -> +5V; GND -> common GND.
- The LCD displays the confirmed floor on the first row and the current state on the second row.

## Motor Driver

- L298 module: logic supply, motor supply, and common GND connected according to the selected Proteus model.
- IN1 -> D5; IN2 -> D6; ENA -> output of the emergency AND gate.
- D9 PWM -> one AND-gate input; output of the emergency NOT gate -> the other input.
- OUT1/OUT2 -> motor terminals.
- The two small terminals beneath OUT2 on the specific TheEngineeringProjects Proteus module were connected to GND to make that simulation model operate. This is specific to that library model; do not generalize it to a physical L298 module without checking its pinout.

PWM 150 is a simulation starting point, not a calibrated physical speed.

## Emergency Circuit

- Emergency NO push button is connected between +5V and the emergency signal node.
- The emergency signal node is connected directly to Arduino A0, a 10kΩ pull-down resistor to GND, and the input of a NOT gate.
- The NOT-gate output is connected to one AND-gate input.
- Arduino D9 PWM is connected to the other AND-gate input.
- AND-gate output -> L298 ENA.

Normal state: the NO button is released, A0 reads LOW, the pull-down holds the signal LOW, and the NOT gate outputs HIGH to permit PWM through the AND gate. Pressed state: +5V drives A0 HIGH, the NOT gate outputs LOW, and the AND gate forces ENA LOW. Firmware also latches emergency; releasing the button must not automatically resume motion. The D7 reset button remains a separate NO button to GND using INPUT_PULLUP.

**Do not alter this tested emergency circuit or its firmware behavior as part of unrelated wiring changes.** This is an educational simulation circuit, not a certified safety circuit.

## IR Floor Sensors

- Three sensors, one per floor.
- VCC -> +5V; GND -> GND.
- OUT -> D10, D11, D12 for Floors 1, 2, and 3.
- Sensor output is active HIGH in the current Proteus model.
- The model showed a delayed LOW transition when detection was removed; do not assume this represents real sensor timing.

## Speaker and Serial Debugging

- Speaker positive/first terminal -> A1; other terminal -> GND in the tested setup.
- Use `tone(A1, frequency)` and `noTone(A1)`.
- Optional Virtual Terminal: Arduino TX/D1 -> terminal RXD, 9600 baud.

## Physical Prototype Warning

The Proteus L298 model, simulated IR timing, PWM value, and emergency gate do not establish physical safety. Validate the exact driver and motor ratings, supply/current limits, braking, mechanical retention, travel limits, sensor placement, and emergency design independently before physical operation.
