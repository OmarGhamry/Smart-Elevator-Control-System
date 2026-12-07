/*
  Elevator Buttons Test - Arduino Uno
  Pin order matches the current firmware:
    External Floor 1 = D2
    External Floor 2 = D3
    External Floor 3 = D4
    Internal Floor 1 = D8
    Internal Floor 2 = A2
    Internal Floor 3 = A3

  Wiring assumption: normally-open buttons connect the input pin to GND.
  INPUT_PULLUP is enabled, so pressed = LOW.
*/

#include <Arduino.h>

constexpr uint8_t BUTTON_COUNT = 6;
const uint8_t BUTTON_PINS[BUTTON_COUNT] = {2, 3, 4, 8, A2, A3};
const char *BUTTON_NAMES[BUTTON_COUNT] = {
  "External Floor 1", "External Floor 2", "External Floor 3",
  "Internal Floor 1", "Internal Floor 2", "Internal Floor 3"
};

bool previousPressed[BUTTON_COUNT] = {false, false, false, false, false, false};

void setup() {
  Serial.begin(115200);

  for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
  }

  Serial.println(F("\nElevator Buttons Test"));
  Serial.println(F("Press each button; one message should appear per state change."));
}

void loop() {
  for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
    const bool pressed = (digitalRead(BUTTON_PINS[i]) == LOW);

    if (pressed != previousPressed[i]) {
      previousPressed[i] = pressed;
      Serial.print(BUTTON_NAMES[i]);
      Serial.println(pressed ? F(" : PRESSED") : F(" : RELEASED"));
    }
  }
}
