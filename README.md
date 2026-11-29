# Smart Elevator Control System

An academic **Computer Organization** project that implements and simulates a three-floor smart elevator using an Arduino Uno R3 and Proteus. The validated simulation is the basis for a later physical prototype.

## Current Proteus Prototype

| Item | Current configuration |
|---|---|
| Floors | 3 |
| Controller | Arduino Uno R3 |
| Motor | Reversible DC motor |
| Motor driver | L298 Proteus module (TheEngineeringProjects model) |
| Motor control | Direction pins + PWM; simulation PWM value 150 |
| Floor detection | 3 IR obstacle-sensor models, one per floor |
| Sensor logic | HIGH when the simulated sensor detects the cabin |
| Request inputs | 3 external hall buttons + 3 internal cabin buttons |
| Input expander | PCF8574 at I2C address 0x20 |
| Display | 16x2 I2C LCD at address 0x27 |
| Audio | Speaker on A1, driven with tone()/noTone() |
| Emergency | Normally-open push button on A0 (active HIGH), 10kΩ pull-down, NOT + AND hardware motor-enable gate |
| Doors | Out of scope; no automatic door mechanism |

The complete current mapping is in [hardware/wiring-and-pinout.md](hardware/wiring-and-pinout.md). Proteus results validate the configured simulation models and firmware logic only. Physical motor, sensor, power, braking, mechanical retention, and safety behavior require separate validation.

## Main Features

- Store internal cabin requests and external hall calls independently.
- Retain multiple pending requests.
- Use a direction-based LOOK-style scheduling policy.
- Track the cabin position using three floor sensors.
- Control upward/downward movement through an H-bridge.
- Show the confirmed floor and current state on the LCD.
- Play arrival, emergency, and position-unknown audio alerts.
- Latch emergency until the NO button is released and a deliberate reset is accepted with a confirmed cabin position.
- Clear all pending requests when emergency is first latched.
- Keep the motor stopped while the cabin position is unknown.

## Firmware Modules

| Module | Responsibility |
|---|---|
| Input Manager | Read PCF8574 buttons and emergency/reset inputs |
| Request Manager | Store and clear internal/external requests |
| Position Manager | Interpret the three floor sensors and track position validity |
| Scheduling Manager | Select the next requested floor using LOOK-style direction handling |
| Motor Controller | Control direction and PWM through the H-bridge |
| Safety Manager | Latch emergency, clear requests, and inhibit motor operation |
| Display Manager | Show floor and state on the 16x2 I2C LCD |
| Audio Manager | Generate arrival and fault/emergency alert patterns |
| Elevator Controller | Coordinate the state machine and modules |

## Controller States

- `POSITION_UNKNOWN` — cabin position has not been verified.
- `IDLE` — cabin is at a known floor and waiting for requests.
- `MOVING_UP` — travelling upward.
- `MOVING_DOWN` — travelling downward.
- `EMERGENCY` — emergency stop is latched; manual recovery is required.

## Repository Structure

```text
docs/       Scope, requirements, architecture, and team plan
hardware/   Proteus components and wiring/pin reference
src/        Arduino firmware
tests/      Integration test cases and verification notes
```

## Verification Status

- [x] Motor direction and PWM tested in Proteus.
- [x] Three floor sensors and six active request buttons mapped in firmware.
- [x] PCF8574 input handling and request storage integrated.
- [x] LOOK-style scheduling tested with multiple pending requests.
- [x] Movement tested in both directions, including intermediate-floor detection and target-floor stopping.
- [x] LCD floor/state display tested.
- [x] Arrival, emergency, and position-unknown audio behavior tested.
- [x] Emergency hardware stop, software latch, request clearing, and guarded manual reset tested.
- [x] Full-system Proteus scenarios completed: startup/position detection, single request, requests added during movement, idle/new request, multiple pending requests, internal plus external requests, emergency cancellation, and unknown-position safety.
- [ ] Physical prototype validation and independent safety review.

See [tests/README.md](tests/README.md) for the recorded integration scenarios and [hardware/wiring-and-pinout.md](hardware/wiring-and-pinout.md) for the current wiring.

## Team Git Workflow

- `main` is the stable/release branch. Only the repository owner, `@OmarGhamry`, may push to or merge into it.
- `develop` is the team's integration branch and the target for team Pull Requests.
- Contributors create task branches from `develop`, such as `feature/floor-detection` or `fix/sensor-debounce`.
- Open Pull Requests from task branches into `develop`; never target `main` with a team PR.
- Stable milestones are promoted from `develop` to `main` by the owner.

See [CONTRIBUTING.md](CONTRIBUTING.md), [docs/github-setup.md](docs/github-setup.md), and [docs/team-work-plan.md](docs/team-work-plan.md).

## Academic Context

Developed as a team project for the Computer Organization course.
