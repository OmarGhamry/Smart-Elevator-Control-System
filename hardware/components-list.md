# Hardware Components — Current Proteus Prototype

This list describes the three-floor simulation currently integrated and tested in Proteus. It is not a final bill of materials for the physical prototype.

## Components

| Component | Qty | Role / configuration |
|---|---:|---|
| Arduino Uno R3 | 1 | Main simulation controller |
| L298 module (TheEngineeringProjects model) | 1 | H-bridge motor driver |
| Reversible DC motor | 1 | Cabin movement |
| IR obstacle sensor (Proteus model) | 3 | One sensor per floor; output active HIGH |
| PCF8574 | 1 | Request-button input expander; I2C address 0x20 |
| External request push buttons | 3 | Hall calls for Floors 1–3 |
| Internal request push buttons | 3 | Cabin destinations for Floors 1–3 |
| 16x2 I2C LCD | 1 | Floor and state display; I2C address 0x27 |
| Emergency NO push button | 1 | Active-high emergency input on A0; connected to +5V when pressed |
| Manual reset NO push button | 1 | Reset input on D7, INPUT_PULLUP |
| NOT gate | 1 | Inverts the active-HIGH emergency signal to an active-LOW motor-inhibit signal |
| AND gate | 1 | Hardware motor-enable gate for emergency stop |
| Speaker | 1 | Audible alerts on A1 |
| Pull-down resistor | 1 | 10kΩ between A0 emergency signal node and GND |
| Wiring / common ground | As required | Signal and power interconnection |

## Arduino Uno Pin Assignment

| Arduino pin | Connected component | Notes |
|---|---|---|
| A0 | Emergency signal | NO switch; LOW normal, HIGH emergency; 10kΩ pull-down to GND |
| A1 | Speaker | tone()/noTone() output |
| A4 | I2C SDA | PCF8574 + LCD |
| A5 | I2C SCL | PCF8574 + LCD |
| D5 | L298 IN1 | Motor direction |
| D6 | L298 IN2 | Motor direction |
| D7 | Reset button | NO to GND; INPUT_PULLUP |
| D9 | L298 ENA via AND gate | PWM enable |
| D10 | Floor 1 IR sensor | Active HIGH |
| D11 | Floor 2 IR sensor | Active HIGH |
| D12 | Floor 3 IR sensor | Active HIGH |

## PCF8574 Button Mapping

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

Buttons are active LOW: each active input is connected to GND when pressed. The firmware writes 0xFF before reading the PCF8574 inputs.

## I2C Addresses

- PCF8574: `0x20`.
- 16x2 LCD: `0x27`.
- Both share SDA=A4 and SCL=A5 on the Arduino Uno.

## Power and Physical-Hardware Notes

- Confirm logic and motor supply ratings against the exact selected driver and motor before building.
- Use a common reference ground where required by the driver.
- The Proteus L298 library model has model-specific terminals; do not assume every hidden/extra pin maps identically to a commercial L298N breakout.
- The physical circuit requires suitable current limiting, decoupling, wire sizing, mechanical retention, braking, and independent safety design.
- Motor model, rated/stall current, motor supply, mechanical load, travel-limit protection, and final physical safety design remain to be validated.

The current simulation must not be treated as a certified elevator controller or operated as a passenger elevator.
