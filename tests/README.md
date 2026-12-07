# Proteus Integration Tests

This file records the end-to-end scenarios run on the current three-floor firmware in Proteus. Results below are based on the observed simulation behavior.

## Completed System Scenarios

| ID | Scenario | Expected behavior | Observed result |
|---|---|---|---|
| T01 | Startup at Floor 1 with its sensor active | LCD shows Floor 1 and IDLE; motor remains stopped | PASS |
| T02 | Single request from Floor 1 to Floor 3 | Move UP, pass Floor 2, stop at Floor 3, return to IDLE, play arrival beep | PASS |
| T03 | Add a Floor 3 request while travelling from Floor 3 toward Floor 1 | Complete the Floor 1 request first, then travel back to Floor 3 | PASS |
| T04 | Leave the elevator idle, then request Floor 2 | Remain stopped while idle; accept and complete the new request | PASS |
| T05 | Queue Floor 1 and Floor 3 requests while at Floor 2 | Serve Floor 1 first, then Floor 3 | PASS |
| T06 | From Floor 3, queue an internal Floor 2 request and an external Floor 1 request | Continue DOWN and serve Floor 2 before Floor 1 | PASS |
| T07 | Activate emergency while idle and during movement | Motor stops immediately through the hardware gate; LCD shows EMERGENCY; pending requests are cleared; releasing the NO button does not resume motion; manual reset is required; normal floor requests work again after reset | PASS |
| T08 | Restart with all floor sensors inactive, then request Floor 3 | Show POSITION UNKNOWN and keep motor stopped; request must not cause movement until a floor sensor confirms position | PASS |

### T08 Recovery Observation

During T08, the Floor 3 request did not start movement while all sensors were inactive. When the Floor 1 sensor was subsequently activated, the controller recognized Floor 1 and changed to `MOVING UP` to serve the pending Floor 3 request.

## Previously Verified Individual Behaviors

- Motor direction and PWM operation.
- PCF8574 request inputs and active-LOW button behavior.
- Three floor sensor inputs and active-HIGH detection.
- LCD initialization and floor/state updates.
- Arrival beep and repeating emergency/position-unknown alert patterns.
- Emergency NO push button input (A0 LOW when released, HIGH when pressed), NOT + AND hardware enable gate, software latch, pending-request clearing, and guarded manual reset.
- Emergency activation while idle and during movement; motor cutoff, no automatic restart after release, and successful movement after manual reset.

## Not Yet Validated on Physical Hardware

- Actual motor speed, torque, current, and thermal behavior under load.
- Sensor range, mounting alignment, and response time.
- Mechanical stability, guide rails, lift line/drum, braking, and retention.
- Independent upper/lower travel limits.
- Power interruption and restart behavior on the physical build.
- Physical emergency-stop design and all electrical safety requirements.

## Test Safety

Proteus PASS results do not certify the physical prototype. Before physical movement tests, secure the shaft and cabin, provide a mechanical catch/support, keep hands clear of the suspended load, and validate power and driver ratings. Never test with a person or body part beneath a suspended cabin.


---

## Standalone Physical Hardware Tests

The following sketches are independent of `src/main.ino`. Upload only the sketch for the component currently being tested.

| Test | Sketch | Purpose |
|---|---|---|
| Motor driver | [motor_driver_test.ino](motor_driver_test/motor_driver_test.ino) | Manually test L298N direction, enable, stop, and PWM using Serial Monitor commands |
| Floor IR sensors | [ir_sensors_test.ino](ir_sensors_test/ir_sensors_test.ino) | Read all three floor sensors and report active sensors |
| Buttons | [buttons_test.ino](buttons_test/buttons_test.ino) | Verify the six external/internal request buttons |
| LCD | [lcd_test.ino](lcd_test/lcd_test.ino) | Verify the 16x2 I2C LCD at address 0x27 |
| Emergency / Reset | [emergency_test.ino](emergency_test/emergency_test.ino) | Verify emergency and reset input wiring and the D13 indicator latch |
| Power / wiring | [Power and Wiring Check](power_wiring_check/README.md) | Pre-power checklist for supplies, common ground, pins and safe setup |
| Integration | [Staged Hardware Integration Test](integration_test/README.md) | Combine components gradually after individual tests pass |

### Pin Reference

| Component | Arduino pin(s) | Expected input behavior |
|---|---|---|
| L298N IN1 / IN2 / ENA | D5 / D6 / D9 | Motor outputs |
| Floor 1 / 2 / 3 sensors | D10 / D11 / D12 | Active LOW |
| External buttons 1 / 2 / 3 | D2 / D3 / D4 | INPUT_PULLUP; pressed LOW |
| Internal buttons 1 / 2 / 3 | D8 / A2 / A3 | INPUT_PULLUP; pressed LOW |
| LCD SDA / SCL | A4 / A5 | I2C, address 0x27 |
| Emergency NO switch | A0 | LOW released, HIGH pressed |
| Reset NO button | D7 | INPUT_PULLUP; pressed LOW |
| Emergency indicator LED | D13 | HIGH while latched |

### Before Physical Testing

- Disconnect the motor mechanism or securely support the cabin and load before testing motor direction.
- Start motor tests at PWM 100 and use short manual commands.
- Confirm the motor supply voltage/current ratings and driver wiring; Arduino GND and driver GND must share a common reference.
- Never power the motor from an Arduino GPIO pin or the Arduino 5V pin.
- Keep hands clear of moving parts and never stand beneath a suspended cabin.
- The emergency sketch is an input/latch diagnostic only. It is not a safety-rated emergency stop and does not cut motor power.
- Record each test as PASS / FAIL and note the observed behavior before moving to the next test.

These sketches use the pin assignments and input polarities currently defined in `src/main.ino`. If the physical wiring changes, update the test sketch and pin reference together.
