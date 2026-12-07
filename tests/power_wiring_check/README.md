# Power and Wiring Check

Complete this checklist before uploading a motor test or moving the cabin.

## Arduino and common ground

- [ ] Arduino powers up normally over USB.
- [ ] L298N logic supply is connected according to the module documentation.
- [ ] Motor supply is a separate, correctly rated supply for the motor.
- [ ] Arduino GND and L298N GND are connected together.
- [ ] No motor terminal is connected directly to an Arduino GPIO or 5V pin.
- [ ] No loose wires or short circuits are visible.

## L298N

- [ ] IN1 is connected to Arduino D5.
- [ ] IN2 is connected to Arduino D6.
- [ ] ENA is connected to Arduino D9.
- [ ] Remove the ENA jumper if D9 is controlling ENA with PWM.
- [ ] Motor is connected to the correct L298N output pair.
- [ ] Motor supply voltage and current are within the motor-driver module ratings.

## Sensors, buttons, LCD and indicators

- [ ] Floor sensors are connected to D10, D11 and D12.
- [ ] Floor sensor outputs are confirmed active LOW.
- [ ] Request buttons are connected to D2, D3, D4, D8, A2 and A3; each NO button connects its input to GND when pressed.
- [ ] LCD SDA is connected to A4 and SCL to A5.
- [ ] LCD supply and GND are correct; expected I2C address is 0x27.
- [ ] Emergency input A0 has the required external biasing used by the circuit; do not leave it floating.
- [ ] Reset button is connected to D7 and GND.
- [ ] Emergency LED is connected to D13 with a suitable current-limiting resistor.

## Safe first power-up

1. Keep the motor supply disconnected.
2. Power the Arduino and run the sensor, button and LCD tests.
3. Turn off power before changing wiring.
4. Secure/support the cabin and remove people/hands from the mechanism.
5. Connect the motor supply and run the motor test at low PWM for a brief interval.
6. Stop immediately if the driver, motor, wiring or supply heats unusually, smells, sparks or behaves unexpectedly.

**Important:** This checklist is not a substitute for checking the exact L298N board, motor, battery/power supply ratings, and the physical emergency-stop design.
