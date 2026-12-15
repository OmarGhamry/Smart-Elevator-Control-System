# Smart Elevator Control System

An educational **Computer Organization** project implementing a three-floor elevator model using an Arduino Uno R3. The firmware controls floor requests, IR floor detection, a reversible DC motor, a seven-segment display, audio feedback, and emergency handling.

![Three-floor elevator concept animation](assets/elevator-concept-animation.svg)

<sub>Illustrative concept animation — not a live simulation or a safety-certified elevator design.</sub>

## Current System

| Item | Current configuration |
|---|---|
| Floors | 3 (firmware indices 0, 1, 2) |
| Controller | Arduino Uno R3 |
| Motor driver | L298 / L298N H-bridge |
| Motor control | IN1/D5, IN2/D6, ENA/D9 PWM |
| Default motor speed | 70% PWM |
| Floor detection | 3 IR sensors, active LOW |
| Request inputs | 3 cabin buttons + 3 hall-call buttons, directly connected to Arduino |
| Display | Common-anode 7-segment display + SN74LS47N |
| Display inputs | A4/A5 provide BCD A/B; decoder C/D held LOW |
| Audio | Buzzer/speaker on A1 using `tone()` / `noTone()` |
| Emergency | NO button on A0, active HIGH, external 10kΩ pull-down |
| Reset | NO button on D7, active LOW with `INPUT_PULLUP` |
| Doors | Automatic doors are out of scope |

**Floor numbering:** The sketch uses zero-based indices 0, 1, and 2. The seven-segment display shows those indices; value 3 represents an unknown floor position. Map the indices to the physical floor labels used on the model.

## Main Features

- Read and debounce six direct request buttons.
- Store pending floor requests using a bit mask.
- Use direction-based LOOK-style scheduling.
- Detect the cabin position using three active-LOW IR sensors.
- Locate a floor at startup by moving downward if no floor sensor is initially active.
- Control the motor through an L298 H-bridge with PWM speed control.
- Display the current floor index through an SN74LS47N decoder.
- Print floor and controller status to the Serial Monitor.
- Play an arrival tone and repeating emergency tone.
- Latch emergency input and require a deliberate reset.
- Detect travel timeout and stop the motor on a fault.

## Firmware

The current Arduino sketch is [`src/main.ino`](src/main.ino).

Important default settings in the sketch:

- `NUM_FLOORS = 3`
- `MOTOR_SPEED_PERCENT = 70`
- `BTN_DEBOUNCE_MS = 30`
- `EMG_DEBOUNCE_MS = 50`
- `IR_STABLE_MS = 30`
- `STOP_WAIT_MS = 2000`
- `FLOOR_TRAVEL_MS = 5000` (fault timeout is twice this value)
- `OFFSET_UP_MS = 50`
- `OFFSET_DOWN_MS = 200`

## Repository Structure

```text
assets/     Project illustrations and SVG animation
docs/       Requirements, architecture, system overview, and team information
hardware/  Component list and wiring / pin reference
src/       Arduino firmware
tests/     Standalone component tests and integration notes
```

## Documentation

- [System architecture](docs/architecture.md)
- [Project requirements](docs/requirements.md)
- [System overview](docs/system-overview.md)
- [Hardware components](hardware/components-list.md)
- [Hardware wiring and pinout](hardware/wiring-and-pinout.md)
- [Team work plan](docs/team-work-plan.md)
- [Team 7 roster template](docs/team-7.md)
- [Proteus and hardware test notes](tests/README.md)

## Safety and Verification

Proteus simulation is useful for checking firmware logic but does not validate physical motor torque/current, braking, sensor range, mechanical stability, or real emergency-stop performance.

Before physical movement tests:
- Secure the cabin and provide a mechanical catch/retention.
- Verify the motor and driver ratings and use a suitable external motor supply.
- Provide independent upper/lower travel limits.
- Provide a separately engineered hardware emergency power cut-off.
- Test one subsystem at a time and keep people clear of moving parts.

This is an educational prototype, not a certified elevator. It must never carry passengers.

## Git Workflow

- `main` is the stable/release branch.
- `develop` is the team's integration branch.
- Contributors create task branches from `develop` and open Pull Requests into `develop`.
- Stable milestones are promoted to `main` by the repository owner.

See [`CONTRIBUTING.md`](CONTRIBUTING.md) and [`docs/github-setup.md`](docs/github-setup.md) for the contribution workflow.
