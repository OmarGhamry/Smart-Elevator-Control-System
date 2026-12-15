# System Overview

## Purpose

The Smart Elevator Control System is a three-floor educational model for the Computer Organization course. It demonstrates digital input handling, floor sensing, request storage, direction-based scheduling, motor control, display decoding, audio feedback, and emergency handling.

## Current Firmware Configuration

- Controller: Arduino Uno R3.
- Floors: three positions, represented in firmware by indices 0, 1, and 2.
- Motor driver: L298 H-bridge.
- Floor detection: three active-LOW IR sensors.
- Requests: three cabin buttons and three hall-call buttons, connected directly to Arduino pins.
- Display: common-anode seven-segment display through an SN74LS47N.
- Audio: buzzer/speaker output on A1.
- Emergency: normally-open button on A0, active HIGH, with an external 10kΩ pull-down.
- Reset: normally-open button on D7, active LOW with `INPUT_PULLUP`.
- No automatic door mechanism.

## Pin Summary

| Pin | Function |
|---|---|
| A0 | Emergency input |
| A1 | Buzzer / speaker |
| A2, A3, D8 | Hall-call buttons for floor indices 0, 1, 2 |
| A4, A5 | SN74LS47N BCD inputs A and B |
| D0 | Emergency indicator LED (also hardware Serial RX) |
| D2, D3, D4 | Cabin buttons for floor indices 2, 1, 0 |
| D5, D6 | L298 IN1 / IN2 |
| D7 | Reset button |
| D9 | L298 ENA PWM |
| D10, D11, D12 | IR sensors for floor indices 0, 1, 2 |

See [`../hardware/wiring-and-pinout.md`](../hardware/wiring-and-pinout.md) for the complete connection list.

## Display Encoding

The firmware writes two bits to the SN74LS47N:

- A4 → decoder input A (LSB).
- A5 → decoder input B.
- Decoder inputs C and D should be held LOW.
- Floor index 0 displays 0, index 1 displays 1, index 2 displays 2.
- Unknown floor is represented by 3.

The display shows the floor index only. Controller state text is printed to the Serial Monitor.

## Operating Cycle

1. Initialize the motor outputs in the stopped state and configure inputs/outputs.
2. Read the three floor sensors. If a floor is detected, start in IDLE; otherwise enter LOCATING and move downward until a floor is detected.
3. Debounce and scan the six request buttons.
4. Store requests in a three-bit request mask.
5. Monitor emergency and reset inputs.
6. Select a direction when a request is pending.
7. Drive the motor through the L298 H-bridge.
8. On floor detection, clear the served request and apply the configured settling offset.
9. Stop during the dwell interval, then continue with any remaining requests.
10. Stop and latch a fault if the travel timeout is exceeded.

## Timing and Feedback

- Request button debounce: 30 ms.
- Emergency debounce: 50 ms.
- IR stable interval: 30 ms.
- Dwell interval: 2000 ms.
- Settling offset: 50 ms upward and 200 ms downward.
- Default motor PWM: 70%.
- Arrival tone: 1500 Hz for 300 ms.
- Emergency tone: repeating 1000 Hz on/off pattern.

## Limitations and Physical Validation

The simulation does not prove real motor torque, current, braking, mechanical alignment, sensor range, or safe travel limits. Secure the cabin mechanically, validate the selected motor and driver ratings, and provide independent travel-limit and emergency power-inhibit hardware before physical movement tests. This model must never be used to carry passengers.
