# System Overview

## Purpose

Build a three-floor smart elevator model for the Computer Organization course. The project demonstrates request input and storage, direction-based scheduling, floor sensing, bidirectional motor control, LCD status output, audio alerts, and emergency handling.

## Current Validated Proteus Simulation

- Three floors.
- Arduino Uno R3 controller.
- Three IR obstacle-sensor models, one per floor; active-HIGH detection.
- Six request buttons: three external hall calls and three internal cabin destinations.
- PCF8574 I2C expander at address 0x20.
- L298 H-bridge Proteus module and reversible DC motor.
- 16x2 I2C LCD at address 0x27.
- Speaker on A1 for audible alerts.
- Normally-closed emergency button on A0; HIGH normally and LOW when pressed.
- Hardware AND gate forces motor enable low when emergency is pressed.
- NO manual reset button on D7 using INPUT_PULLUP.
- No automatic door mechanism.

## Current Pin Map

| Pin | Function |
|---|---|
| A0 | Emergency signal |
| A1 | Speaker |
| A4/A5 | Shared I2C SDA/SCL for PCF8574 and LCD |
| D5/D6 | L298 motor direction inputs |
| D7 | Manual reset button |
| D9 | L298 ENA through emergency AND gate |
| D10/D11/D12 | Floor 1/Floor 2/Floor 3 IR sensors |

See [../hardware/wiring-and-pinout.md](../hardware/wiring-and-pinout.md) for full wiring details.

## Request Button Mapping

- PCF8574 P0-P2: external calls for Floors 1-3.
- PCF8574 P4-P6: internal destinations for Floors 1-3.
- P3 and P7 are unused.
- Buttons are active LOW.

## Operating Cycle

1. Initialize the motor output in the stopped state and initialize the I/O devices.
2. Start in `POSITION_UNKNOWN` until exactly one floor sensor establishes position.
3. Scan the six active buttons and capture debounced press events.
4. Store internal and external requests independently.
5. Monitor the emergency input continuously and latch emergency when activated.
6. When position is known and no emergency is active, ask the scheduler for the next destination.
7. Drive the motor in the selected direction.
8. Stop when the target-floor sensor confirms arrival.
9. Update the current floor, LCD, and request state.
10. Continue servicing requests until none remain, then stay in `IDLE`.

## Audio and Display Behavior

- LCD row 1 shows the confirmed floor, or `Floor: --` when unknown.
- LCD row 2 shows `POSITION UNKNOWN`, `IDLE`, `MOVING UP`, `MOVING DOWN`, or `EMERGENCY`.
- Arrival notification: 1500 Hz for 150 ms.
- Emergency alert: repeating 1000 Hz pattern (120 ms ON / 120 ms OFF).
- Position-unknown alert: repeating 600 Hz pattern (300 ms ON / 700 ms OFF).

## Limitations and Next Validation

Proteus tests validate the configured simulation models and firmware logic, not real sensor range/timing, motor inertia, mechanical alignment, load capacity, braking, current limits, or physical safety. The physical prototype must be tested separately with secure mechanical retention and independent travel-limit protection. It must never be operated as a passenger elevator.
