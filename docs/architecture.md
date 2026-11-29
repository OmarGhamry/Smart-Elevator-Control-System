# System Architecture

## Scope and Prototype Boundary

The current implementation is a **three-floor Arduino Uno R3 simulation in Proteus**. A physical prototype is a later stage and must be revalidated against real component datasheets and measured mechanical loads. There is no automatic door mechanism.

## Validated Hardware Interfaces

| Function | Interface |
|---|---|
| Hall/cabin buttons | PCF8574 at I2C address 0x20 |
| Floor detection | Three IR sensors, one per floor; output HIGH on detection |
| Motor | L298 H-bridge module; IN1/IN2 set direction, ENA receives PWM through the emergency AND gate |
| Emergency | NC switch on A0; HIGH normally, LOW when pressed |
| Manual reset | NO button on D7 using INPUT_PULLUP |
| Display | 16x2 I2C LCD at address 0x27 |
| Audio | Speaker on A1, driven with tone()/noTone() |

The LCD and PCF8574 share the Arduino Uno I2C bus (SDA=A4, SCL=A5). See [../hardware/wiring-and-pinout.md](../hardware/wiring-and-pinout.md) for the complete pin map.

## Firmware Modules

| Module | Responsibility |
|---|---|
| InputManager | Read PCF8574 buttons and emergency/reset inputs; debounce new press events |
| RequestManager | Maintain separate internal and external request arrays |
| PositionManager | Read three floor sensors, identify arrivals, and flag unknown position |
| SchedulingManager | Choose a target using direction-based LOOK-style scheduling |
| MotorController | Set motor direction, PWM, and stop |
| SafetyManager | Latch emergency, clear pending requests, and inhibit motor commands until guarded reset |
| DisplayManager | Display confirmed floor and state on the LCD |
| AudioManager | Play arrival and alert patterns on the speaker |
| ElevatorController | Coordinate modules and state transitions |

## State Model

- `POSITION_UNKNOWN`: cabin position has not been verified.
- `IDLE`: cabin is at a known floor and has no active movement.
- `MOVING_UP`: cabin is travelling upward.
- `MOVING_DOWN`: cabin is travelling downward.
- `EMERGENCY`: emergency has been latched; releasing the NC switch must not resume motion.

At startup, exactly one active floor sensor is required to establish a known position. If no sensor or multiple sensors are active, the position remains unknown and the motor is inhibited. A request cannot initiate movement until a floor sensor confirms the cabin position.

## Request Model and Scheduling

Requests are stored separately for the cabin and hall-call inputs:

```cpp
bool internalRequests[3] = {false};
bool externalRequests[3] = {false};
```

The scheduler follows a LOOK-like policy: continue serving eligible requests in the current direction; reverse only when there are no remaining requests ahead. When idle, it selects the closest pending floor (ties go to the lower floor). A request for the floor the cabin is already on is served without movement.

The scheduler selects destinations only; it does not directly write motor GPIO pins. Requests remain pending until served or explicitly cleared by the emergency recovery rule.

## Non-blocking Runtime

The firmware uses a cooperative, non-blocking loop based on `millis()` for button scanning, emergency monitoring, position sensing, display refresh, and audio timing while the cabin is moving.

## Safety Boundary

The Proteus emergency path gates the L298 enable signal in hardware and reports the NC switch state to A0. Firmware also latches the emergency state and clears pending requests when emergency is first activated. Releasing the switch does not clear the latch; manual reset is accepted only after the switch is released and the cabin position is confirmed.

This educational simulation is **not a certified elevator safety system**. A physical build requires independently engineered braking, travel-limit protection, secure mechanical retention, correctly rated power electronics, and a reviewed emergency circuit.

## Implementation Structure

1. Pin definitions and shared state.
2. Input Manager and button debouncing.
3. Position Manager.
4. Request Manager.
5. Motor Controller.
6. Scheduling Manager.
7. Safety Manager and guarded recovery behavior.
8. Display and audio managers.
9. Main controller integration and scenario testing.
