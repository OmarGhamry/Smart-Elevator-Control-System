# Project Requirements

These requirements describe the current three-floor Computer Organization prototype. Physical dimensions and component ratings remain subject to measurement and validation.

## Confirmed Project Scope

- One elevator cabin travels between **three floors**.
- The current simulation controller is an Arduino Uno R3 in Proteus.
- The physical model uses a lightweight cardboard structure and a single cabin block.
- The cabin is moved by one reversible DC motor through an H-bridge.
- The system has three external hall-call buttons and three internal destination buttons.
- Three floor sensors provide floor-position feedback.
- A 16x2 I2C LCD displays the floor and operating state.
- **Door opening, closing, and door obstruction detection are out of scope.**

## Functional Requirements

- **FR-01 — Request input:** Accept external hall calls and internal cabin destinations for Floors 1–3.
- **FR-02 — Request storage:** Retain multiple pending requests and keep internal/external requests distinct.
- **FR-03 — Floor tracking:** Determine the current floor from the three floor-position sensors.
- **FR-04 — Position validity:** Keep position unknown when startup does not identify exactly one active floor sensor; inhibit movement until position is confirmed.
- **FR-05 — Destination selection:** Select the next destination using direction-based LOOK-style scheduling.
- **FR-06 — Bidirectional movement:** Command upward/downward motor movement through an H-bridge.
- **FR-07 — Arrival and stopping:** Stop at the requested floor when its sensor confirms arrival.
- **FR-08 — Status display:** Show current floor and state (POSITION UNKNOWN, IDLE, MOVING UP, MOVING DOWN, EMERGENCY).
- **FR-09 — Request completion:** Clear a floor request after the destination is reached and confirmed.
- **FR-10 — Idle behavior:** Remain stopped when there are no pending requests.
- **FR-11 — Audio feedback:** Provide arrival and fault/emergency alert tones.

## Safety Requirements

- **SR-01 — Emergency stop:** Emergency activation must stop motion through the hardware motor-enable gate and firmware latch.
- **SR-02 — Request cancellation:** Clear all pending internal and external requests when emergency is first latched.
- **SR-03 — Manual recovery:** Releasing the emergency switch alone must not resume motion. A deliberate reset is accepted only when the switch is released and cabin position is confirmed.
- **SR-04 — Travel limits:** The physical prototype requires independent upper and lower travel-limit protection.
- **SR-05 — Sensor validation:** Invalid or unknown position must not be treated as a valid floor arrival or permit movement.
- **SR-06 — Mechanical retention:** Secure the cabin mechanically; do not rely on motor holding torque alone to prevent a fall.

## Non-Functional Requirements

- **NFR-01 — Modularity:** Separate request handling, scheduling, sensing, motor actuation, safety, display, and audio responsibilities.
- **NFR-02 — Testability:** Test modules independently and run repeatable integration scenarios.
- **NFR-03 — Responsiveness:** Read buttons and safety inputs while the cabin is moving; avoid long blocking delays.
- **NFR-04 — Reliability:** Invalid or conflicting sensor inputs must not cause uncontrolled movement.
- **NFR-05 — Maintainability:** Document pin assignments, interfaces, wiring, and state transitions.

## Explicitly Out of Scope

- Automatic door opening/closing and door obstruction logic.
- Multiple elevator cabins.
- Passenger operation or use as a real elevator.

## Physical Prototype Items Still Requiring Validation

- Exact floor spacing and total structure height.
- Cabin dimensions, empty mass, and safe test payload.
- Lift mechanism, motor, H-bridge, and power supply ratings.
- Floor sensor mounting and independent travel-limit arrangement.
- Mechanical retention, braking, and emergency-stop design.
- Physical behavior after power interruption or sensor failure.

The Proteus implementation is an educational simulation, not a certified elevator controller.
