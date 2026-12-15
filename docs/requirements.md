# Project Requirements

These requirements describe the current three-floor Arduino Uno elevator model and its firmware. Proteus simulation and physical hardware behavior require separate validation.

## Project Scope

- One cabin moves between three floor positions.
- Arduino Uno R3 runs the controller firmware in `src/main.ino`.
- One reversible DC motor is controlled through an L298 H-bridge.
- Three floor IR sensors provide position feedback.
- Three cabin buttons and three hall-call buttons request floors.
- A common-anode seven-segment display is driven through an SN74LS47N BCD decoder.
- A buzzer/speaker provides arrival and emergency audio feedback.
- Automatic door operation is out of scope.

## Functional Requirements

- **FR-01 — Floor requests:** Accept requests from three cabin buttons and three hall-call buttons.
- **FR-02 — Request storage:** Retain pending requests for all three floor indices.
- **FR-03 — Floor sensing:** Read one active-LOW IR sensor per floor.
- **FR-04 — Floor tracking:** Update the current floor when a stable floor-sensor detection is received.
- **FR-05 — Startup locating:** If no floor sensor is active at startup, move downward until a floor sensor is detected or the travel timeout occurs.
- **FR-06 — Scheduling:** Select movement direction using a direction-based LOOK-style request policy.
- **FR-07 — Motor control:** Drive upward/downward through the L298 direction inputs and PWM enable.
- **FR-08 — Floor arrival:** Clear the request for a detected destination and apply the configured settling offset.
- **FR-09 — Dwell:** Remain stopped at a served floor for the configured dwell interval.
- **FR-10 — Floor display:** Show the current zero-based floor index on the seven-segment display; show 3 when the position is unknown.
- **FR-11 — Status output:** Print floor and controller status messages to the Serial Monitor.
- **FR-12 — Audio feedback:** Play an arrival tone and a repeating emergency tone.
- **FR-13 — Emergency handling:** Latch emergency when the A0 input is stably HIGH; require the emergency button to be released before reset is accepted.
- **FR-14 — Recovery:** After emergency reset, clear pending requests and return the cabin to floor index 0.
- **FR-15 — Travel timeout:** Stop the motor and latch a fault if floor detection does not occur within the configured timeout.

## Electrical Interface Requirements

- Emergency input A0 is active HIGH and must have an external 10kΩ pull-down to GND.
- Reset input D7 uses `INPUT_PULLUP`; the normally-open reset button connects D7 to GND when pressed.
- Floor sensors D10–D12 are active LOW and use `INPUT_PULLUP`.
- Request buttons use `INPUT_PULLUP` and are active LOW.
- L298 IN1/IN2 connect to D5/D6; ENA connects to PWM pin D9.
- SN74LS47N receives BCD A/B from A4/A5; hold C/D LOW for the 0–3 range.
- Use a common-anode seven-segment display with current-limiting resistors.
- Buzzer output is A1.
- D0 is assigned as the emergency indicator LED in the current sketch; D0 is also the Arduino hardware Serial RX pin and may interfere with serial communication or uploading.

## Safety Requirements

- **SR-01:** Emergency activation must stop the motor through a separately engineered hardware power-inhibit path; software indication alone is insufficient.
- **SR-02:** The emergency input must have a defined electrical idle level and must not float.
- **SR-03:** The cabin must have mechanical retention and a safe means of preventing a fall during testing.
- **SR-04:** Independent upper and lower travel limits are required for a physical build.
- **SR-05:** Motor, driver, wiring, and supply ratings must be checked against measured load and stall current.
- **SR-06:** Do not test with a person or body part beneath a suspended cabin.

## Non-Functional Requirements

- **NFR-01 — Responsiveness:** Use non-blocking timing for normal input, sensing, movement, and audio handling.
- **NFR-02 — Testability:** Validate sensors, buttons, motor driver, display, and emergency input independently before integration.
- **NFR-03 — Maintainability:** Keep the pin map and firmware constants documented and synchronized.
- **NFR-04 — Clarity:** Keep the implementation suitable for an educational Computer Organization project.

## Out of Scope

- Automatic door opening/closing and door obstruction detection.
- Multiple cabins.
- Passenger use or certification as a real elevator.

The current model is an educational prototype, not a certified elevator controller.
