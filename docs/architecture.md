# System Architecture

## Scope

The current firmware is an Arduino Uno R3 controller for a three-floor elevator model. The code is maintained in [`../src/main.ino`](../src/main.ino). Proteus simulation and the physical prototype must be validated separately. Automatic doors are outside the project scope.

## Hardware Interfaces Used by the Firmware

| Function | Arduino interface | Behavior |
|---|---|---|
| Emergency push button | A0 | Normally-open button, active HIGH; requires external 10kΩ pull-down |
| Reset push button | D7 | Active LOW with `INPUT_PULLUP` |
| Emergency indicator LED | D0 | Output; note D0 is also the hardware Serial RX pin |
| Floor sensors | D10, D11, D12 | Three sensors, active LOW with `INPUT_PULLUP` |
| Cabin request buttons | D4, D3, D2 | Three active-LOW buttons |
| Hall request buttons | A2, A3, D8 | Three active-LOW buttons |
| Motor direction | D5, D6 | L298 IN1 and IN2 |
| Motor enable / speed | D9 | L298 ENA, PWM |
| Buzzer / speaker | A1 | `tone()` / `noTone()` |
| 7-segment BCD inputs A/B | A4, A5 | SN74LS47N inputs A and B |

The firmware does not use I2C. A4 and A5 are configured as digital outputs for the two BCD bits. The SN74LS47N C and D inputs must be held LOW to display values 0–3. Use a common-anode seven-segment display and suitable current-limiting resistors.

See [`../hardware/wiring-and-pinout.md`](../hardware/wiring-and-pinout.md) for the complete wiring reference.

## Firmware Structure

The project is implemented in one Arduino sketch and uses small functions to separate responsibilities:

| Area | Main functions / data | Responsibility |
|---|---|---|
| Inputs | `processButtons()`, `processEmergency()`, `debounceRead()` | Read and debounce six request buttons, emergency, and reset |
| Requests | `addRequest()`, `clearRequest()`, `requestMask` | Store pending floor requests in a bit mask |
| Position | `initIr()`, `processIr()`, `readFloorSensor()` | Filter the three active-LOW IR sensors and track the current floor |
| Scheduling | `hasRequestsAbove()`, `hasRequestsBelow()` | Choose travel direction based on pending requests |
| Motor | `motorUp()`, `motorDown()`, `motorStop()` | Control the L298 direction and PWM pins |
| Safety | `processEmergency()`, `enterFault()`, `travelTimedOut()` | Latch emergency and stop on travel timeout |
| Display | `showFloor()`, `updateDisplay()` | Send the floor value to the SN74LS47N and print status to Serial |
| Audio | `beep()`, `updateBuzzer()` | Generate arrival and emergency tones |
| Main controller | `setup()`, `loop()` | Coordinate sensing, requests, state transitions, and outputs |

## State Model

The `State` enum in the firmware contains:

- `IDLE` — cabin is at a detected floor and waiting for requests.
- `MOVING_UP` / `MOVING_DOWN` — travelling in the selected direction.
- `DWELL` — stopped at a served floor for the configured wait interval.
- `HOMING` — returning downward to floor index 0 after emergency reset.
- `LOCATING` — moving downward at startup until a floor sensor is detected.
- `SETTLING` — completing the configured movement offset after a floor sensor is detected.

The firmware uses zero-based floor indices: `0`, `1`, and `2`. The seven-segment display shows the same index. An unknown floor is represented by the display value `3`.

## Request Handling and Scheduling

The three cabin buttons and three hall buttons map to the same three floor indices. A bit in `requestMask` represents a pending request for that floor. The controller follows a direction-based LOOK-style policy: it continues toward requests in the current direction and reverses when there are no more requests ahead.

When the cabin reaches a requested floor, that floor's request bit is cleared. The controller applies a short direction-dependent settling offset, then enters the dwell interval before continuing.

## Timing and Fault Handling

The main loop is non-blocking and uses `millis()` for debounce, movement timing, dwell timing, settling, and buzzer timing.

Current compile-time/default values in `main.ino` include:

- Motor speed: 70% PWM by default.
- Button debounce: 30 ms.
- Emergency debounce: 50 ms.
- IR stable interval: 30 ms.
- Dwell interval: 2000 ms.
- Floor-detection settling offset: 50 ms upward / 200 ms downward.
- Travel timeout: twice `FLOOR_TRAVEL_MS` (default 5000 ms).

A travel timeout stops the motor and latches the fault/emergency indication.

## Safety Boundary

The firmware emergency input is a software input and must be wired with the specified external pull-down. It is not a certified emergency-stop system and must not be treated as the only means of stopping a physical lift. A physical prototype requires an independently designed motor power cut-off, mechanical retention/braking, travel-limit protection, and a reviewed power system. Test with the cabin secured and never operate it as a passenger elevator.
