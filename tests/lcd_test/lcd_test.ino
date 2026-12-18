/*
  I2C LCD Test - Arduino Uno
  LCD: 16x2 I2C, expected address 0x27.
  Arduino Uno: SDA = A4, SCL = A5.

  Uses the same LiquidCrystal_I2C library/API as the main firmware.
*/

#include <Wire.h>
#include <LiquidCrystal_I2C.h>

LiquidCrystal_I2C lcd(0x27, 16, 2);

void setup() {
  Serial.begin(115200);
  Wire.begin();

  lcd.init();
  lcd.backlight();
  lcd.clear();

  lcd.setCursor(0, 0);
  lcd.print("Smart Elevator");
  lcd.setCursor(0, 1);
  lcd.print("LCD Test: PASS");

  Serial.println(F("LCD initialized at I2C address 0x27."));
  Serial.println(F("If the screen is blank, check power, GND, SDA, SCL, contrast, and address."));
}

void loop() {
  // Static display test.
}
