const uint8_t NUM_FLOORS = 3;

// Pin definitions
const uint8_t EMG_BTN   = A0;                      // Active HIGH (external 10k pulldown)
const uint8_t RESET_BTN = 7;                       // Active LOW (internal pullup)
const uint8_t LED_EMG   = 0;
const uint8_t IR_PIN[NUM_FLOORS]   = {10, 11, 12}; // Active LOW floor sensors
const uint8_t MOTOR_IN1 = 5;
const uint8_t MOTOR_IN2 = 6;
const uint8_t MOTOR_ENA = 9;                       // PWM speed control
const uint8_t CAB_PIN[NUM_FLOORS]  = {4, 3, 2};  // Cabin buttons
const uint8_t HALL_PIN[NUM_FLOORS] = {A2, A3, 8};    // Hall call buttons
const uint8_t BUZZER_PIN = A1;
const uint8_t SEG_A = A4;                          // 74LS47 input A (pin 7)
const uint8_t SEG_B = A5;                          // 74LS47 input B (pin 1)

const uint16_t BEEP_FREQ_ARRIVE = 1500;
const uint16_t BEEP_FREQ_EMG    = 1000;

#ifndef MOTOR_SPEED_PERCENT
#define MOTOR_SPEED_PERCENT 70
#endif
const uint8_t MOTOR_PWM = (MOTOR_SPEED_PERCENT >= 100) ? 255
                        : (uint8_t)((uint16_t)MOTOR_SPEED_PERCENT * 255 / 100);

const uint8_t  IR_ACTIVE       = LOW;
const uint16_t EMG_DEBOUNCE_MS = 50;
const uint16_t BTN_DEBOUNCE_MS = 30;
const uint16_t IR_STABLE_MS    = 30;   // IR reading must stay stable this long
const uint16_t STOP_WAIT_MS    = 2000;
const uint16_t BEEP_MS         = 300;

// Extra travel after the IR detects a floor (tune on the real model)
const uint16_t OFFSET_UP_MS    = 50;
const uint16_t OFFSET_DOWN_MS  = 200;

// Travel timeout protection: faults if no floor sensor triggers within 2x FLOOR_TRAVEL_MS
#ifndef FLOOR_TRAVEL_MS
#define FLOOR_TRAVEL_MS 5000UL
#endif

// HOMING: returning to floor 0 after emergency reset
// LOCATING: moving down at startup until any floor sensor is triggered
// SETTLING: floor detected, still moving for the offset time before stopping
enum State : uint8_t { IDLE, MOVING_UP, MOVING_DOWN, DWELL, HOMING, LOCATING, SETTLING };
State state = IDLE;
State afterSettle = DWELL;
unsigned long settleStart = 0;
int8_t dir = 1;
int8_t currentFloor = 0;
bool faultFlag = false;
unsigned long travelStart = 0;
unsigned long dwellStart = 0;

bool emergencyFlag = false;
bool homing = false;
uint8_t requestMask = 0;
uint8_t arrivedMask = 0;
int8_t  isrFloor    = -1;

// IR filter state
bool irCand[NUM_FLOORS];          // latest raw reading (true = sensor sees the flag)
bool irStable[NUM_FLOORS];        // filtered reading
unsigned long irSince[NUM_FLOORS];

enum Status : uint8_t { ST_IDLE, ST_UP, ST_DOWN, ST_STOP, ST_EMG, ST_HOME, ST_FAULT, ST_LOCATE };
const char* const STATUS_TEXT[] = {
  "Idle            ",
  "Moving UP       ",
  "Moving DOWN     ",
  "Stopped         ",
  "EMERGENCY!      ",
  "Returning to 0  ",
  "Motor FAULT!    ",
  "Locating...     "
};

int8_t shownFloor  = -2;
int8_t shownStatus = -1;

// Sends the floor number to the 74LS47. Unknown floor (-1) is shown as 3.
void showFloor(int8_t floor) {
  uint8_t v = (floor >= 0) ? floor : 3;
  digitalWrite(SEG_A, v & 1);
  digitalWrite(SEG_B, (v >> 1) & 1);
}

void updateDisplay() {
  Status s;
  if (emergencyFlag)             s = faultFlag ? ST_FAULT : ST_EMG;
  else if (state == HOMING)      s = ST_HOME;
  else if (state == LOCATING)    s = ST_LOCATE;
  else if (state == MOVING_UP   || (state == SETTLING && dir > 0)) s = ST_UP;
  else if (state == MOVING_DOWN || (state == SETTLING && dir < 0)) s = ST_DOWN;
  else if (state == DWELL)       s = ST_STOP;
  else                           s = ST_IDLE;

  bool changed = false;

  if (currentFloor != shownFloor) {
    showFloor(currentFloor);
    shownFloor = currentFloor;
    changed = true;
  }
  if ((int8_t)s != shownStatus) {
    shownStatus = s;
    changed = true;
  }

  if (changed) {
    Serial.print(F("Floor: "));
    if (currentFloor >= 0) Serial.print(currentFloor);
    else                   Serial.print('?');
    Serial.print(F(" | Status: "));
    Serial.println(STATUS_TEXT[s]);
  }
}

// Stable-state debouncer: returns true only when raw stays unchanged for ms
static bool debounceRead(bool raw, bool &cand, bool &stable, unsigned long &since,
                         uint16_t ms, unsigned long t) {
  if (raw != cand) { cand = raw; since = t; }
  if (cand != stable && (t - since) >= ms) { stable = cand; return true; }
  return false;
}

// Latches emergency on stable rising edge; resets on falling edge only if emergency button is released
void processEmergency() {
  static bool emgCand = (digitalRead(EMG_BTN) == HIGH);
  static bool emgStable = emgCand;
  static bool rstCand = (digitalRead(RESET_BTN) == HIGH);
  static bool rstStable = rstCand;
  static unsigned long emgSince = 0;
  static unsigned long rstSince = 0;

  unsigned long t = millis();

  if (debounceRead(digitalRead(EMG_BTN) == HIGH, emgCand, emgStable, emgSince, EMG_DEBOUNCE_MS, t)) {
    if (emgStable && !emergencyFlag) {
      faultFlag = false;
      emergencyFlag = true;
      Serial.println(F(">> EMERGENCY TRIGGERED"));
    }
  }

  if (debounceRead(digitalRead(RESET_BTN) == HIGH, rstCand, rstStable, rstSince, BTN_DEBOUNCE_MS, t)) {
    if (!rstStable && emergencyFlag && !emgStable) {
      emergencyFlag = false;
      Serial.println(F(">> EMERGENCY RESET"));
    }
  }
}

void addRequest(uint8_t i) {
  if (!emergencyFlag && !homing) {
    if (!(requestMask & (1 << i))) {
      requestMask |= (1 << i);
      Serial.print(F("Request added: Floor "));
      Serial.println(i);
    }
  }
}

void processButtons() {
  static bool cabCand[NUM_FLOORS]    = {true, true, true};
  static bool cabStable[NUM_FLOORS]  = {true, true, true};
  static bool hallCand[NUM_FLOORS]   = {true, true, true};
  static bool hallStable[NUM_FLOORS] = {true, true, true};
  static unsigned long cabSince[NUM_FLOORS]  = {0, 0, 0};
  static unsigned long hallSince[NUM_FLOORS] = {0, 0, 0};

  unsigned long t = millis();
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    if (debounceRead(digitalRead(CAB_PIN[i]) == HIGH, cabCand[i], cabStable[i], cabSince[i], BTN_DEBOUNCE_MS, t)) {
      if (!cabStable[i]) addRequest(i);
    }
    if (debounceRead(digitalRead(HALL_PIN[i]) == HIGH, hallCand[i], hallStable[i], hallSince[i], BTN_DEBOUNCE_MS, t)) {
      if (!hallStable[i]) addRequest(i);
    }
  }
}

// Initial IR reading at startup
void initIr() {
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    irCand[i] = irStable[i] = (digitalRead(IR_PIN[i]) == IR_ACTIVE);
    irSince[i] = millis();
  }
}

// Filters the floor IR sensors and rejects jumps of more than one floor
void processIr() {
  unsigned long t = millis();
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    bool raw = (digitalRead(IR_PIN[i]) == IR_ACTIVE);
    if (raw != irCand[i]) { irCand[i] = raw; irSince[i] = t; }

    if (irCand[i] == irStable[i] || t - irSince[i] < IR_STABLE_MS) continue;

    if (irCand[i] && currentFloor >= 0 && abs((int)i - currentFloor) > 1) continue;

    irStable[i] = irCand[i];
    if (irStable[i]) {
      arrivedMask |= (1 << i);
      isrFloor = i;
    }
  }
}

uint8_t getMask() { return requestMask; }

uint8_t takeArrived() {
  uint8_t a = arrivedMask;
  arrivedMask = 0;
  return a;
}

void clearRequest(int8_t floor) { requestMask &= ~(1 << floor); }

bool hasRequestsAbove(int8_t floor, uint8_t mask) { return (mask >> (floor + 1)) != 0; }
bool hasRequestsBelow(int8_t floor, uint8_t mask) { return (mask & ((1 << floor) - 1)) != 0; }

void motorUp()   { analogWrite(MOTOR_ENA, MOTOR_PWM); digitalWrite(MOTOR_IN1, HIGH); digitalWrite(MOTOR_IN2, LOW);  }
void motorDown() { analogWrite(MOTOR_ENA, MOTOR_PWM); digitalWrite(MOTOR_IN1, LOW);  digitalWrite(MOTOR_IN2, HIGH); }
void motorStop() { digitalWrite(MOTOR_IN1, LOW);  digitalWrite(MOTOR_IN2, LOW);  analogWrite(MOTOR_ENA, 0); }

int8_t readFloorSensor() {
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    if (irStable[i]) return i;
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

bool travelTimedOut() {
  return (unsigned long)(millis() - travelStart) > 2UL * FLOOR_TRAVEL_MS;
}

void enterFault() {
  motorStop();
  homing = false;
  faultFlag = true;
  emergencyFlag = true;
  Serial.println(F(">> FAULT: Travel timeout!"));
}

// Keep moving for the offset time, then go to the next state
void startSettle(State next) {
  afterSettle = next;
  settleStart = millis();
  state = SETTLING;
}

unsigned long beepUntil = 0;

void beep(uint16_t ms) { beepUntil = millis() + ms; }

void updateBuzzer() {
  static uint16_t curFreq = 0;
  uint16_t want;
  if (emergencyFlag) want = ((millis() / 300) & 1) ? BEEP_FREQ_EMG : 0;
  else               want = ((long)(millis() - beepUntil) < 0) ? BEEP_FREQ_ARRIVE : 0;

  if (want != curFreq) {
    if (want) tone(BUZZER_PIN, want);
    else      noTone(BUZZER_PIN);
    curFreq = want;
  }
}

void setup() {
  Serial.begin(9600);
  Serial.println(F("=== Elevator Controller Started ==="));

  pinMode(EMG_BTN, INPUT);
  pinMode(RESET_BTN, INPUT_PULLUP);
  pinMode(LED_EMG, OUTPUT);
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_ENA, OUTPUT);
  pinMode(BUZZER_PIN, OUTPUT);
  noTone(BUZZER_PIN);
  pinMode(SEG_A, OUTPUT);
  pinMode(SEG_B, OUTPUT);
  for (uint8_t i = 0; i < NUM_FLOORS; i++) {
    pinMode(IR_PIN[i], INPUT_PULLUP);
    pinMode(CAB_PIN[i], INPUT_PULLUP);
    pinMode(HALL_PIN[i], INPUT_PULLUP);
  }

  motorStop();
  digitalWrite(LED_EMG, LOW);

  // If cabin is between floors at startup, move down until any floor sensor triggers
  initIr();
  int8_t f = readFloorSensor();
  currentFloor = f;
  dir = -1;
  if (f >= 0) {
    state = IDLE;
  } else {
    homing = true;
    travelStart = millis();
    state = LOCATING;
  }

  updateDisplay();
}

void loop() {
  processEmergency();
  processButtons();
  processIr();
  updateBuzzer();

  // Update current floor and reset travel timeout on sensor activity
  int8_t f = readFloorSensor();
  uint8_t arrived = takeArrived();
  if (f >= 0) {
    currentFloor = f;
  } else if (isrFloor >= 0) {
    currentFloor = isrFloor;
  }
  isrFloor = -1;
  if (arrived) travelStart = millis();

  // Emergency / Fault handling
  static bool wasEmergency = false;
  if (emergencyFlag) {
    wasEmergency = true;
    motorStop();
    digitalWrite(LED_EMG, faultFlag ? ((millis() >> 8) & 1) : HIGH);
    updateDisplay();
    return;
  }
  digitalWrite(LED_EMG, LOW);

  // On emergency reset, clear pending requests and return to floor 0
  if (wasEmergency) {
    wasEmergency = false;
    faultFlag = false;
    requestMask = 0;
    dir = -1;
    if (f == 0) {
      homing = false;
      state = IDLE;
    } else {
      homing = true;
      travelStart = millis();
      state = HOMING;
    }
  }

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
      if (state != IDLE) travelStart = millis();
      break;

    case MOVING_UP:
      motorUp();
      if ((hit = hitFloor(f, arrived, mask)) >= 0) {
        currentFloor = hit;
        clearRequest(hit);
        startSettle(DWELL);
      } else if (!hasRequestsAbove(currentFloor, mask)) {
        motorStop();
        state = IDLE;
      } else if (travelTimedOut()) {
        enterFault();
      }
      break;

    case MOVING_DOWN:
      motorDown();
      if ((hit = hitFloor(f, arrived, mask)) >= 0) {
        currentFloor = hit;
        clearRequest(hit);
        startSettle(DWELL);
      } else if (!hasRequestsBelow(currentFloor, mask)) {
        motorStop();
        state = IDLE;
      } else if (travelTimedOut()) {
        enterFault();
      }
      break;

    case HOMING:
      if (f == 0 || (arrived & 1)) {
        currentFloor = 0;
        startSettle(DWELL);
      } else if (travelTimedOut()) {
        enterFault();
      } else {
        motorDown();
      }
      break;

    case LOCATING:
      if (f >= 0 || arrived) {
        startSettle(IDLE);
      } else if (travelTimedOut()) {
        enterFault();
      } else {
        motorDown();
      }
      break;

    case SETTLING:
      if (millis() - settleStart >= (dir > 0 ? OFFSET_UP_MS : OFFSET_DOWN_MS)) {
        motorStop();
        if (homing) { requestMask = 0; homing = false; }
        if (afterSettle == DWELL) {
          beep(BEEP_MS);
          dwellStart = millis();
        }
        state = afterSettle;
      } else if (dir > 0) {
        motorUp();
      } else {
        motorDown();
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

