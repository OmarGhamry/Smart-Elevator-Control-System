constexpr uint8_t IN1 = 5, IN2 = 6, ENA = 9;

void setup() {
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(ENA, OUTPUT);
  Serial.begin(115200);
  Serial.println(F("Motor test started"));
}

void loop() {
  // Same mapping as the main sketch: IN1=HIGH, IN2=LOW is "DOWN".
  Serial.println(F("Motor: DOWN  (IN1=HIGH, IN2=LOW, PWM=255)"));
  digitalWrite(IN1, HIGH); digitalWrite(IN2, LOW);  analogWrite(ENA, 255); delay(2000);

  Serial.println(F("Motor: STOPPED"));
  analogWrite(ENA, 0); delay(1000);

  Serial.println(F("Motor: UP    (IN1=LOW, IN2=HIGH, PWM=255)"));
  digitalWrite(IN1, LOW);  digitalWrite(IN2, HIGH); analogWrite(ENA, 255); delay(2000);

  Serial.println(F("Motor: STOPPED"));
  analogWrite(ENA, 0); delay(1000);
}
