/*
  Motor Driver Test - Arduino Uno + L298N
  Pins match the current elevator firmware:
    IN1 = D5, IN2 = D6, ENA = D9

  Open Serial Monitor at 115200 baud and send:
    U = run in the provisional UP direction
    D = run in the provisional DOWN direction
    S = stop
    1 = low PWM (100)
    2 = default PWM (150)
    3 = higher PWM (200)

  IMPORTANT:
  - Test with the cabin/load mechanically supported and preferably disconnected.
  - Start with low PWM.
  - Confirm the real UP/DOWN mapping before connecting the lift mechanism.
  - L298N motor supply and Arduino GND must be connected appropriately.
*/

#include <Arduino.h>

constexpr uint8_t MOTOR_IN1_PIN = 5;
constexpr uint8_t MOTOR_IN2_PIN = 6;
constexpr uint8_t MOTOR_ENA_PIN = 9;

uint8_t motorPwm = 100;
constexpr unsigned long MOTOR_TEST_RUN_MS = 1000;
unsigned long motorStartedMs = 0;
bool motorRunning = false;

void stopMotor() {
  motorRunning = false;
  analogWrite(MOTOR_ENA_PIN, 0);
  digitalWrite(MOTOR_IN1_PIN, LOW);
  digitalWrite(MOTOR_IN2_PIN, LOW);
}

void runUp() {
  motorRunning = true;
  motorStartedMs = millis();
  digitalWrite(MOTOR_IN1_PIN, LOW);   // provisional UP = counterclockwise
  digitalWrite(MOTOR_IN2_PIN, HIGH);
  analogWrite(MOTOR_ENA_PIN, motorPwm);
}

void runDown() {
  motorRunning = true;
  motorStartedMs = millis();
  digitalWrite(MOTOR_IN1_PIN, HIGH);  // provisional DOWN = clockwise
  digitalWrite(MOTOR_IN2_PIN, LOW);
  analogWrite(MOTOR_ENA_PIN, motorPwm);
}

void setup() {
  pinMode(MOTOR_IN1_PIN, OUTPUT);
  pinMode(MOTOR_IN2_PIN, OUTPUT);
  pinMode(MOTOR_ENA_PIN, OUTPUT);
  stopMotor();

  Serial.begin(115200);
  Serial.println(F("\nL298N Motor Test"));
  Serial.println(F("Commands: U=UP, D=DOWN, S=STOP, 1/2/3=PWM 100/150/200"));
  Serial.println(F("Motor is stopped until a command is received."));
}

void loop() {
  if (motorRunning && millis() - motorStartedMs >= MOTOR_TEST_RUN_MS) {
    stopMotor();
    Serial.println(F("Automatic stop after 1 second."));
  }

  if (!Serial.available()) return;

  const char command = Serial.read();
  switch (command) {
    case 'U':
    case 'u':
      runUp();
      Serial.print(F("UP direction | PWM = "));
      Serial.println(motorPwm);
      break;

    case 'D':
    case 'd':
      runDown();
      Serial.print(F("DOWN direction | PWM = "));
      Serial.println(motorPwm);
      break;

    case 'S':
    case 's':
      stopMotor();
      Serial.println(F("STOP"));
      break;

    case '1':
      motorPwm = 100;
      Serial.println(F("PWM set to 100. Send U or D to run."));
      break;

    case '2':
      motorPwm = 150;
      Serial.println(F("PWM set to 150. Send U or D to run."));
      break;

    case '3':
      motorPwm = 200;
      Serial.println(F("PWM set to 200. Send U or D to run."));
      break;
  }
}
