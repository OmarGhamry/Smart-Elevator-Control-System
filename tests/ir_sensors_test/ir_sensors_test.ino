/*
  Floor IR Sensor Test - Arduino Uno
  Sensor pins match the current elevator firmware:
    Floor 1 = D10, Floor 2 = D11, Floor 3 = D12

  Current firmware treats LOW as detected (active LOW).
  Open Serial Monitor at 115200 baud.
  Place an object in front of each sensor and check the readings.
*/

#include <Arduino.h>

constexpr uint8_t FLOOR_COUNT = 3;
const uint8_t SENSOR_PINS[FLOOR_COUNT] = {10, 11, 12};

bool previousDetected[FLOOR_COUNT] = {false, false, false};
unsigned long lastPrintMs = 0;

void setup() {
  Serial.begin(115200);

  for (uint8_t i = 0; i < FLOOR_COUNT; i++) {
    pinMode(SENSOR_PINS[i], INPUT);  // IR module has its own output circuitry
  }

  Serial.println(F("\nFloor IR Sensor Test"));
  Serial.println(F("Detection is expected when the sensor output is LOW."));
}

void loop() {
  bool anyChange = false;
  uint8_t activeCount = 0;

  for (uint8_t i = 0; i < FLOOR_COUNT; i++) {
    const bool detected = (digitalRead(SENSOR_PINS[i]) == LOW);
    if (detected) activeCount++;

    if (detected != previousDetected[i]) {
      previousDetected[i] = detected;
      anyChange = true;
    }
  }

  if (anyChange || millis() - lastPrintMs >= 1000) {
    lastPrintMs = millis();

    for (uint8_t i = 0; i < FLOOR_COUNT; i++) {
      Serial.print(F("Floor "));
      Serial.print(i + 1);
      Serial.print(F(": "));
      Serial.println(previousDetected[i] ? F("DETECTED (LOW)") : F("NOT DETECTED (HIGH)"));
    }

    Serial.print(F("Active sensors: "));
    Serial.println(activeCount);
    if (activeCount > 1) Serial.println(F("WARNING: multiple sensors are active."));
    Serial.println(F("------------------------------"));
  }
}
