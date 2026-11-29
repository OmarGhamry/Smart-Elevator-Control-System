#include <Wire.h>

const uint8_t NUM_FLOORS = 3;
const uint8_t FLOOR_MASK = (1 << NUM_FLOORS) - 1;

// Pins
const uint8_t EMG_BTN   = 2;                        // INT0
const uint8_t LED_EMG   = 3;
const uint8_t IR_PIN[NUM_FLOORS]   = {4, 5, 6};     // PCINT2 (PD4..PD6)
const uint8_t MOTOR_IN1 = 8;
const uint8_t MOTOR_IN2 = 9;
const uint8_t MOTOR_ENA = 11;                       // PWM -> L298 ENA
const uint8_t CAB_PIN[NUM_FLOORS]  = {A0, A1, A2};  // PCINT1
const uint8_t HALL_PIN[NUM_FLOORS] = {10, 12, 13};  // PCINT0 (PB2, PB4, PB5)

// Motor speed (1..100%)
#ifndef MOTOR_SPEED_PERCENT
#define MOTOR_SPEED_PERCENT 70
#endif
const uint8_t MOTOR_PWM = (MOTOR_SPEED_PERCENT >= 100) ? 255
                        : (uint8_t)((uint16_t)MOTOR_SPEED_PERCENT * 255 / 100);

const uint8_t  IR_ACTIVE       = LOW;
const uint16_t EMG_DEBOUNCE_MS = 250;
const uint16_t BTN_DEBOUNCE_MS = 30;
const uint16_t IR_DEBOUNCE_MS  = 100;
const uint16_t STOP_WAIT_MS    = 2000;

enum State : uint8_t { IDLE, MOVING_UP, MOVING_DOWN, DWELL };
State state = IDLE;
int8_t dir = 1;
int8_t currentFloor = 0;
unsigned long dwellStart = 0;

volatile bool emergencyFlag = false;
volatile unsigned long lastEmgMs = 0;
volatile uint8_t requestMask = 0;
volatile uint8_t arrivedMask = 0;
volatile int8_t  isrFloor    = -1;

// HD44780 I2C LCD driver via PCF8574 (P0=RS, P1=RW, P2=EN, P3=BL, P4..P7=D4..D7)
uint8_t lcdAddr = 0x20;
const uint8_t LCD_RS = 0x01;
const uint8_t LCD_EN = 0x04;
const uint8_t LCD_BL = 0x08;

// Auto-detect PCF8574 (0x20..0x27) or PCF8574A (0x38..0x3F)
static bool lcdFindAddress() {
  for (uint8_t a = 0x20; a <= 0x3F; a++) {
    if (a > 0x27 && a < 0x38) continue;
    Wire.beginTransmission(a);
    if (Wire.endTransmission() == 0) { lcdAddr = a; return true; }
  }
  return false;
}

static void lcdWriteNibble(uint8_t nib, uint8_t rs) {
  uint8_t d = (uint8_t)(nib << 4) | rs | LCD_BL;
  Wire.beginTransmission(lcdAddr);
  Wire.write((uint8_t)(d | LCD_EN));
  Wire.write(d);
  Wire.endTransmission();
  delayMicroseconds(50);
}

static void lcdSend(uint8_t v, uint8_t rs) {
  lcdWriteNibble(v >> 4, rs);
  lcdWriteNibble(v & 0x0F, rs);
}

static void lcdCmd(uint8_t c) {
  lcdSend(c, 0);
  if (c <= 0x03) delay(2);
}

static void lcdSetCursor(uint8_t col, uint8_t row) {
  lcdCmd(0x80 | (uint8_t)(col + (row ? 0x40 : 0x00)));
}

static void lcdPrint(const char* s) {
  while (*s) lcdSend((uint8_t)*s++, LCD_RS);
}

static void lcdInit() {
  delay(50);
  lcdWriteNibble(0x03, 0); delay(5);
  lcdWriteNibble(0x03, 0); delay(1);
  lcdWriteNibble(0x03, 0); delay(1);
  lcdWriteNibble(0x02, 0); delay(1);
  lcdCmd(0x28);
  lcdCmd(0x0C);
  lcdCmd(0x01);
  lcdCmd(0x06);
}

enum Status : uint8_t { ST_IDLE, ST_UP, ST_DOWN, ST_STOP, ST_EMG };
const char* const STATUS_TEXT[] = {
  "Idle            ",
  "Moving UP       ",
  "Moving DOWN     ",
  "Stopped         ",
  "EMERGENCY!      "
};

int8_t shownFloor  = -1;
int8_t shownStatus = -1;

// Update LCD only on change (loop-only; never call from ISR)
void updateDisplay() {
  Status s;
  if (emergencyFlag)            s = ST_EMG;
  else if (state == MOVING_UP)  s = ST_UP;
  else if (state == MOVING_DOWN)s = ST_DOWN;
  else if (state == DWELL)      s = ST_STOP;
  else                          s = ST_IDLE;

  if (currentFloor != shownFloor) {
    lcdSetCursor(7, 0);
    lcdSend('0' + currentFloor, LCD_RS);
    shownFloor = currentFloor;
  }
  if ((int8_t)s != shownStatus) {
    lcdSetCursor(0, 1);
    lcdPrint(STATUS_TEXT[s]);
    shownStatus = s;
  }
}

void emergencyISR() {
  unsigned long now = millis();
  if (now - lastEmgMs < EMG_DEBOUNCE_MS) return;
  lastEmgMs = now;
  emergencyFlag = !emergencyFlag;
}

void processCabinButtons() {
  static uint8_t lastPins = FLOOR_MASK;
  static unsigned long lastTick[NUM_FLOORS] = {0, 0, 0};

  uint8_t nowPins = PINC & FLOOR_MASK;
  uint8_t changed = lastPins ^ nowPins;
  uint8_t fell    = lastPins & ~nowPins;
  lastPins = nowPins;

  unsigned long t = millis();
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    if (!(changed & (1 << i))) continue;
    if ((fell & (1 << i)) && (t - lastTick[i] >= BTN_DEBOUNCE_MS)) {
      if (!emergencyFlag) requestMask |= (1 << i);
    }
    lastTick[i] = t;
  }
}

void processHallButtons() {
  static uint8_t lastHall = FLOOR_MASK;
  static unsigned long lastTick[NUM_FLOORS] = {0, 0, 0};

  uint8_t pb = PINB;
  uint8_t nowHall = ((pb >> 2) & 1) | (((pb >> 4) & 1) << 1) | (((pb >> 5) & 1) << 2);
  uint8_t changed = lastHall ^ nowHall;
  uint8_t fell    = lastHall & ~nowHall;
  lastHall = nowHall;

  unsigned long t = millis();
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    if (!(changed & (1 << i))) continue;
    if ((fell & (1 << i)) && (t - lastTick[i] >= BTN_DEBOUNCE_MS)) {
      if (!emergencyFlag) requestMask |= (1 << i);
    }
    lastTick[i] = t;
  }
}

ISR(PCINT1_vect) { processCabinButtons(); }
ISR(PCINT0_vect) { processHallButtons();  }

void processIr() {
  static uint8_t lastIr = FLOOR_MASK;
  static unsigned long lastIrTick[NUM_FLOORS] = {0, 0, 0};

  uint8_t nowIr = (PIND >> 4) & FLOOR_MASK;
  uint8_t fell  = lastIr & ~nowIr;
  lastIr = nowIr;

  unsigned long t = millis();
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    if ((fell & (1 << i)) && (t - lastIrTick[i] >= IR_DEBOUNCE_MS)) {
      lastIrTick[i] = t;
      arrivedMask |= (1 << i);
      isrFloor = i;
    }
  }
}

ISR(PCINT2_vect) { processIr(); }

uint8_t getMask() {
  noInterrupts();
  uint8_t m = requestMask;
  interrupts();
  return m;
}

uint8_t takeArrived() {
  noInterrupts();
  uint8_t a = arrivedMask;
  arrivedMask = 0;
  interrupts();
  return a;
}

void clearRequest(int8_t floor) {
  noInterrupts();
  requestMask &= ~(1 << floor);
  interrupts();
}

bool hasRequestsAbove(int8_t floor, uint8_t mask) { return (mask >> (floor + 1)) != 0; }
bool hasRequestsBelow(int8_t floor, uint8_t mask) { return (mask & ((1 << floor) - 1)) != 0; }

void motorUp()   { analogWrite(MOTOR_ENA, MOTOR_PWM); digitalWrite(MOTOR_IN1, HIGH); digitalWrite(MOTOR_IN2, LOW);  }
void motorDown() { analogWrite(MOTOR_ENA, MOTOR_PWM); digitalWrite(MOTOR_IN1, LOW);  digitalWrite(MOTOR_IN2, HIGH); }
void motorStop() { digitalWrite(MOTOR_IN1, LOW); digitalWrite(MOTOR_IN2, LOW); }

int8_t readFloorSensor() {
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    if (digitalRead(IR_PIN[i]) == IR_ACTIVE) return i;
  }
  return -1;
}

int8_t hitFloor(int8_t f, uint8_t arrived, uint8_t mask) {
  uint8_t reached = arrived;
  if (f >= 0) reached |= (1 << f);
  reached &= mask;
  for (int8_t i = 0; i < NUM_FLOORS; i++) {
    if (reached & (1 << i)) return i;
  }
  return -1;
}

void setup() {
  pinMode(EMG_BTN, INPUT_PULLUP);
  pinMode(LED_EMG, OUTPUT);
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_ENA, OUTPUT);
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    pinMode(IR_PIN[i], INPUT_PULLUP);
    pinMode(CAB_PIN[i], INPUT_PULLUP);
    pinMode(HALL_PIN[i], INPUT_PULLUP);
  }

  motorStop();
  digitalWrite(LED_EMG, LOW);

  int8_t f = readFloorSensor();
  currentFloor = (f >= 0) ? f : 0;

  Wire.begin();
  lcdFindAddress();
  lcdInit();
  lcdSetCursor(0, 0);
  lcdPrint("Floor:          ");
  updateDisplay();

  attachInterrupt(digitalPinToInterrupt(EMG_BTN), emergencyISR, FALLING);

  PCMSK1 = FLOOR_MASK;
  PCIFR  = (1 << PCIF1);
  PCICR |= (1 << PCIE1);

  // Mask only hall button pins so motor pins (D8/D9/D11) do not trigger PCINT0
  PCMSK0 = (1 << PCINT2) | (1 << PCINT4) | (1 << PCINT5);
  PCIFR  = (1 << PCIF0);
  PCICR |= (1 << PCIE0);

  PCMSK2 = (uint8_t)(FLOOR_MASK << 4);
  PCIFR  = (1 << PCIF2);
  PCICR |= (1 << PCIE2);
}

void loop() {
  // Polling fallback for missed PCINTs in simulation
  noInterrupts();
  processCabinButtons();
  processHallButtons();
  processIr();
  interrupts();

  int8_t f = readFloorSensor();
  uint8_t arrived = takeArrived();
  if (f >= 0) {
    currentFloor = f;
  } else if (isrFloor >= 0) {
    currentFloor = isrFloor;
  }
  isrFloor = -1;

  if (emergencyFlag) {
    motorStop();
    digitalWrite(LED_EMG, HIGH);
    updateDisplay();
    return;
  }
  digitalWrite(LED_EMG, LOW);

  uint8_t mask = getMask();
  int8_t hit;

  // SCAN state machine
  switch (state) {
    case IDLE:
      if (mask & (1 << currentFloor)) {
        clearRequest(currentFloor);
        mask &= ~(1 << currentFloor);
      }
      if (dir > 0) {
        if      (hasRequestsAbove(currentFloor, mask)) { dir = +1; state = MOVING_UP;   }
        else if (hasRequestsBelow(currentFloor, mask)) { dir = -1; state = MOVING_DOWN; }
      } else {
        if      (hasRequestsBelow(currentFloor, mask)) { dir = -1; state = MOVING_DOWN; }
        else if (hasRequestsAbove(currentFloor, mask)) { dir = +1; state = MOVING_UP;   }
      }
      break;

    case MOVING_UP:
      motorUp();
      if ((hit = hitFloor(f, arrived, mask)) >= 0) {
        motorStop();
        clearRequest(hit);
        dwellStart = millis();
        state = DWELL;
      } else if (!hasRequestsAbove(currentFloor, mask)) {
        motorStop();
        state = IDLE;
      }
      break;

    case MOVING_DOWN:
      motorDown();
      if ((hit = hitFloor(f, arrived, mask)) >= 0) {
        motorStop();
        clearRequest(hit);
        dwellStart = millis();
        state = DWELL;
      } else if (!hasRequestsBelow(currentFloor, mask)) {
        motorStop();
        state = IDLE;
      }
      break;

    case DWELL:
      motorStop();
      clearRequest(currentFloor);
      if (millis() - dwellStart >= STOP_WAIT_MS) state = IDLE;
      break;
  }

  updateDisplay();
}