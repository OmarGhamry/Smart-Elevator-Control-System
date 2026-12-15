# Team Work Plan

This project is planned for a seven-member team. The team roster is intentionally maintained separately so members can fill in their own roles and personal details.

See [Team 7 Roster](team-7.md) to enter each member's role, name, university ID, and email.

## Shared Responsibilities

- Agree on the floor numbering and the physical mapping of firmware indices 0, 1, and 2.
- Coordinate mechanical design, motor mounting, cabin mass, lift mechanism, and retention.
- Confirm motor-driver, power-supply, sensor, and Arduino electrical interfaces before wiring.
- Keep the pin map synchronized between firmware, hardware wiring, and standalone test sketches.
- Test each module independently before integration.
- Record test evidence and unresolved issues; do not mark physical validation complete based only on Proteus results.
- Review safety and mechanical retention before any movement test.

## Suggested Milestones

### M1 — Requirements and Interface Freeze
- Confirm project scope and three-floor numbering.
- Agree on cabin dimensions, floor spacing, and sensor positions.
- Confirm the button mapping, display wiring, and pin allocation.
- Agree on module interfaces and test responsibilities.

### M2 — Mechanical and Electrical Proof of Concept
- Build a secured lift test rig.
- Measure cabin mass and estimate the required motor torque.
- Verify motor, H-bridge, and power-supply compatibility.
- Test each floor sensor, request button, display, and emergency input independently.
- Confirm the mechanical retention and independent travel-limit approach.

### M3 — Independent Module Completion
- Complete and test the assigned modules.
- Publish wiring, pin assignments, and test evidence.
- Resolve interface mismatches before integration.

### M4 — Integration
- Integrate request input, floor sensing, scheduling, motor control, display, and emergency handling.
- Run controlled tests with the cabin secured and a mechanical catch installed.
- Fix integration issues before full-height operation.

### M5 — Verification and Demonstration
- Test all three floor positions, requests in both directions, multiple pending requests, idle behavior, emergency reset, and travel timeout.
- Record expected versus actual behavior.
- Prepare diagrams, explanation, and demonstration.
- Promote only reviewed and tested milestones to the stable branch.

## GitHub Workflow

- `main` is the stable branch.
- `develop` is the shared integration branch.
- Contributors create task branches from `develop`.
- Pull Requests from task branches target `develop`, not `main`.
- The repository owner promotes stable work from `develop` to `main`.

## Decisions to Record

- Physical labels corresponding to firmware floor indices 0, 1, and 2.
- Cabin dimensions, empty mass, and target payload.
- Lift mechanism, motor, driver, and power supply.
- Sensor model, mounting, and independent travel-limit arrangement.
- Seven-segment display and SN74LS47N wiring.
- Emergency-stop hardware design and reset procedure.
- Test ownership and milestone dates.
