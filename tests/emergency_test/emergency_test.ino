/*
  Emergency / Reset Input Test - Arduino Uno
  Pins match the current firmware:
    Emergency NO switch = A0 (LOW normal, HIGH pressed)
    Reset NO button     = D7 (INPUT_PULLUP, LOW pressed)
    Emergency LED       = D13

  This sketch tests the input wiring and a simple software latch only.
  It does NOT replace the physical emergency-stop circuit or motor power cutoff.
*/

#include <Arduino.h>

constexpr uint8_t EMERGENCY_PIN = A0;
constexpr uint8_t RESET_PIN = 7;
constexpr uint8_t EMERGENCY_LED_PIN = 13;

bool emergencyLatched = false;
bool previousEmergencyPressed = false;
bool previousResetPressed = false;

void setup() {
  Serial.begin(115200);

  pinMode(EMERGENCY_PIN, INPUT);
  pinMode(RESET_PIN, INPUT_PULLUP);
  pinMode(EMERGENCY_LED_PIN, OUTPUT);

  emergencyLatched = (digitalRead(EMERGENCY_PIN) == HIGH);
  digitalWrite(EMERGENCY_LED_PIN, emergencyLatched);

  Serial.println(F("\nEmergency / Reset Input Test"));
  Serial.println(F("Emergency: LOW = released, HIGH = pressed."));
  Serial.println(F("Reset: LOW = pressed."));
  Serial.println(F("This test does not control or cut motor power."));
}

void loop() {
  const bool emergencyPressed = (digitalRead(EMERGENCY_PIN) == HIGH);
  const bool resetPressed = (digitalRead(RESET_PIN) == LOW);

  if (emergencyPressed != previousEmergencyPressed) {
    previousEmergencyPressed = emergencyPressed;
    Serial.println(emergencyPressed ? F("Emergency input: PRESSED") : F("Emergency input: RELEASED"));

    if (emergencyPressed) {
      emergencyLatched = true;
      Serial.println(F("Emergency latch: ACTIVE"));
    }
  }

  if (resetPressed && !previousResetPressed) {
    Serial.println(F("Reset button: PRESSED"));

    if (!emergencyPressed && emergencyLatched) {
      emergencyLatched = false;
      Serial.println(F("Emergency latch: CLEARED"));
    } else if (emergencyPressed) {
      Serial.println(F("Reset ignored: release emergency input first."));
    } else {
      Serial.println(F("No active emergency to reset."));
    }
  }

  previousResetPressed = resetPressed;
  digitalWrite(EMERGENCY_LED_PIN, emergencyLatched);
}
