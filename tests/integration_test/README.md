# Staged Hardware Integration Test

Run these only after the individual component tests pass. Upload the normal project firmware only after recording the individual results.

## Stage 1 - Inputs and display (motor supply disconnected)

- [ ] Power the Arduino and LCD.
- [ ] Confirm the LCD displays the detected floor or POSITION UNKNOWN.
- [ ] Test each of the three floor sensors and confirm only the physically aligned sensor is detected.
- [ ] Test all six request buttons and confirm the correct floor/request type appears in Serial Monitor.
- [ ] Test emergency input and reset behavior without enabling motor power.

## Stage 2 - Motor driver (mechanism secured)

- [ ] Run the standalone motor test at PWM 100.
- [ ] Confirm the physical UP direction; record it.
- [ ] Confirm the physical DOWN direction; record it.
- [ ] Send STOP and confirm the motor output is disabled.
- [ ] Stop if the motor direction, supply, driver or wiring is uncertain.

## Stage 3 - Full firmware (only after Stages 1 and 2 pass)

- [ ] Start with the cabin physically aligned to a floor sensor.
- [ ] Request an adjacent floor first.
- [ ] Confirm the correct direction and sensor detection.
- [ ] Confirm the motor stops at the requested floor.
- [ ] Repeat in the opposite direction.
- [ ] Test an intermediate stop only after single-floor travel works reliably.
- [ ] Test emergency behavior with the cabin secured and a safe, independently verified power-cut method available.

## Results log

| Date | Stage / Test | PASS / FAIL | Observation / issue |
|---|---|---|---|
| | | | |
| | | | |
| | | | |

Do not proceed to the next stage while a safety-critical or unexplained failure remains. Never test with a person or body part beneath a suspended cabin.
