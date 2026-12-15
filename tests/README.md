# Proteus and Hardware Test Notes

This folder contains standalone diagnostic sketches and staged test procedures for the three-floor elevator controller.

## Current Firmware Interface

The test sketches should match the current pin map in [`../hardware/wiring-and-pinout.md`](../hardware/wiring-and-pinout.md).

| Component | Pin(s) | Expected behavior |
|---|---|---|
| L298 IN1 / IN2 / ENA | D5 / D6 / D9 | Motor direction and PWM |
| Floor sensors 0 / 1 / 2 | D10 / D11 / D12 | Active LOW |
| Cabin buttons 0 / 1 / 2 | D4 / D3 / D2 | Active LOW |
| Hall buttons 0 / 1 / 2 | D8 / A2 / A3 | Active LOW |
| Emergency NO switch | A0 | LOW released, HIGH pressed; external 10kΩ pull-down |
| Reset NO button | D7 | INPUT_PULLUP; pressed LOW |
| Seven-segment decoder A / B | A4 / A5 | SN74LS47N BCD inputs |
| Buzzer / speaker | A1 | Tone output |
| Emergency indicator | D0 | LED output; also Serial RX |

Floor indices in firmware are 0, 1, and 2.

## Standalone Tests

Upload one diagnostic sketch at a time.

| Test | Sketch / procedure | Purpose |
|---|---|---|
| Motor driver | [motor_driver_test.ino](motor_driver_test/motor_driver_test.ino) | Check L298 direction, PWM, and stop behavior |
| IR sensors | [ir_sensors_test.ino](ir_sensors_test/ir_sensors_test.ino) | Check all three active-LOW floor sensors |
| Request buttons | [buttons_test.ino](buttons_test/buttons_test.ino) | Check the six direct request buttons |
| Emergency / reset | [emergency_test.ino](emergency_test/emergency_test.ino) | Check emergency and reset input logic |
| Power and wiring | [Power / Wiring Checklist](power_wiring_check/README.md) | Check supply, ground, and wiring before power-on |
| Integration | [Staged Hardware Integration](integration_test/README.md) | Combine components gradually after individual tests pass |

The previous I2C LCD test is not part of the current firmware configuration. The current display is a seven-segment unit driven by the SN74LS47N; test its wiring and BCD values 0–3 before full integration.

## Proteus Verification

Proteus tests should cover:
- Startup when a floor sensor is active.
- Startup with no floor sensor active and the LOCATING behavior.
- Requests to floors above and below the current floor.
- Multiple pending requests and direction changes.
- Intermediate floor detection and settling offset.
- Dwell behavior after serving a request.
- Emergency latch, release, and manual reset.
- Travel timeout and fault indication.

Record actual results in the integration test log. Do not claim physical hardware validation from Proteus results.

## Physical Test Safety

- Secure the cabin and provide a mechanical catch before motor tests.
- Use an external motor supply suitable for the motor and driver.
- Confirm a common ground/reference where required.
- Keep people clear of moving parts and never stand beneath a suspended cabin.
- Verify an independent hardware emergency power cut-off and travel-limit protection before full movement tests.
- The emergency diagnostic sketch is not a safety-rated stop circuit.

The project is an educational prototype and must never be used to carry passengers.
