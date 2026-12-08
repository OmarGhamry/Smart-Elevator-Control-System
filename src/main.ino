/*
  Smart Elevator Control System
  Arduino Uno R3 / Proteus simulation.
*/
#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// ---------------------------- Configuration ----------------------------
constexpr uint8_t FLOOR_COUNT = 3, BUTTON_COUNT = 6;
constexpr unsigned long BUTTON_SCAN_INTERVAL_MS = 20, BUTTON_DEBOUNCE_MS = 40,
                        POSITION_SCAN_INTERVAL_MS = 5, SENSOR_DEBOUNCE_MS = 10,
                        RESET_DEBOUNCE_MS = 40,
                        INTERMEDIATE_FLOOR_STOP_MS = 2000,
                        MAX_FLOOR_TO_FLOOR_TRAVEL_MS = 5000,
                        SCHEDULING_INTERVAL_MS = 100;

// ------------------------------- Pins ---------------------------------
constexpr uint8_t EMERGENCY_PIN = A0;      // NO switch: LOW = normal, HIGH = pressed
constexpr uint8_t EMERGENCY_LED_PIN = 13;  // Red LED: ON while emergency is latched
constexpr uint8_t RESET_PIN = 7;           // NO push button: LOW while pressed
constexpr uint8_t SPEAKER_PIN = A1;
constexpr uint8_t MOTOR_IN1_PIN = 5, MOTOR_IN2_PIN = 6, MOTOR_ENA_PIN = 9;
constexpr uint8_t DEFAULT_MOTOR_PWM = 255;
constexpr uint8_t FLOOR_SENSOR_ACTIVE_LEVEL = LOW;
const uint8_t FLOOR_SENSOR_PINS[FLOOR_COUNT] = {10, 11, 12};
// Order: external floors 1-3, then internal floors 1-3 (direct NO buttons).
const uint8_t BUTTON_PINS[BUTTON_COUNT] = {2, 3, 4, 8, A2, A3};

LiquidCrystal_I2C lcd(0x27, 16, 2);

// ------------------------------- State --------------------------------
enum class ElevatorState : uint8_t { POSITION_UNKNOWN, IDLE, MOVING_UP, MOVING_DOWN, EMERGENCY, SENSOR_ERROR, LOCATING };
enum class Direction : int8_t { DOWN = -1, STOPPED = 0, UP = 1 };
enum class MotorRotation : uint8_t { STOPPED, CLOCKWISE, COUNTERCLOCKWISE };

// Must be defined before the first function: the Arduino IDE auto-generates
// prototypes there, and blinkTone()/stopBeeper() take this type.
struct Beeper { bool init = false, active = false; unsigned long changedMs = 0; };

// PROVISIONAL mapping for Proteus: confirm on the real pulley before hardware use.
constexpr MotorRotation UP_MOTOR_ROTATION = MotorRotation::COUNTERCLOCKWISE;
constexpr MotorRotation DOWN_MOTOR_ROTATION = MotorRotation::CLOCKWISE;

// Floors are numbered 1..3. Zero means the position is unknown.
uint8_t currentFloor = 0, targetFloor = 0;
Direction currentDirection = Direction::STOPPED;
ElevatorState elevatorState = ElevatorState::POSITION_UNKNOWN;
bool positionKnown = false, emergencyLatched = false, sensorFaultLatched = false;
bool floorStopDelayActive = false, currentFloorJustServed = false, travelWatchActive = false;
unsigned long floorStopDelayStartedMs = 0, travelSegmentStartedMs = 0;

bool internalRequests[FLOOR_COUNT] = {false};
bool externalRequests[FLOOR_COUNT] = {false};

bool buttonStableHigh[BUTTON_COUNT] = {true, true, true, true, true, true};
bool buttonCandidateHigh[BUTTON_COUNT] = {true, true, true, true, true, true};
unsigned long buttonStateChangeMs[BUTTON_COUNT] = {0};

bool floorSensorStates[FLOOR_COUNT] = {false};
bool candidateFloorSensorStates[FLOOR_COUNT] = {false};
unsigned long floorSensorChangeMs[FLOOR_COUNT] = {0};

unsigned long lastButtonScanMs = 0, lastPositionScanMs = 0, lastSchedulingUpdateMs = 0;

bool resetButtonStableHigh = true, resetButtonCandidateHigh = true;
unsigned long resetButtonChangeMs = 0;

// ----------------------------- Helpers --------------------------------
// Generic debounce: returns true on the loop where the stable value changes.
bool debounce(bool raw, bool &candidate, bool &stable, unsigned long &changedMs,
              unsigned long debounceMs, unsigned long now) {
  if (raw != candidate) {
    candidate = raw;
    changedMs = now;
  }
  if (candidate != stable && now - changedMs >= debounceMs) {
    stable = candidate;
    return true;
  }
  return false;
}

bool isPositionValid() { return positionKnown && currentFloor >= 1 && currentFloor <= FLOOR_COUNT; }

bool isFloorRequested(uint8_t floor) {  // floor is 1..FLOOR_COUNT
  return floor >= 1 && floor <= FLOOR_COUNT && (internalRequests[floor - 1] || externalRequests[floor - 1]);
}

bool hasRequests() {
  for (uint8_t f = 1; f <= FLOOR_COUNT; f++)
    if (isFloorRequested(f)) return true;
  return false;
}

void clearFloorRequests(uint8_t floorIndex) {
  if (floorIndex >= FLOOR_COUNT) return;
  const bool hadRequest = internalRequests[floorIndex] || externalRequests[floorIndex];
  internalRequests[floorIndex] = externalRequests[floorIndex] = false;
  if (hadRequest) {
    Serial.print(F("Requests cleared at Floor "));
    Serial.println(floorIndex + 1);
  }
}

// Clears all requests, target, direction and stop/served flags.
void cancelAllMovement() {
  memset(internalRequests, 0, sizeof(internalRequests));
  memset(externalRequests, 0, sizeof(externalRequests));
  targetFloor = 0;
  currentDirection = Direction::STOPPED;
  floorStopDelayActive = false;
  currentFloorJustServed = false;
}

uint8_t countActiveSensors(uint8_t &activeFloor) {
  uint8_t count = 0;
  activeFloor = 0;
  for (uint8_t i = 0; i < FLOOR_COUNT; i++)
    if (floorSensorStates[i]) {
      count++;
      activeFloor = i + 1;
    }
  return count;
}

// ------------------------------ Audio ---------------------------------
constexpr unsigned int ARRIVAL_BEEP_HZ = 1500, EMERGENCY_BEEP_HZ = 1000, POSITION_UNKNOWN_BEEP_HZ = 600;
constexpr unsigned long ARRIVAL_BEEP_DURATION_MS = 150;
constexpr unsigned long EMERGENCY_BEEP_ON_MS = 120, EMERGENCY_BEEP_OFF_MS = 120;
constexpr unsigned long POSITION_UNKNOWN_BEEP_ON_MS = 300, POSITION_UNKNOWN_BEEP_OFF_MS = 700;

Beeper emergencyBeep, unknownBeep;
bool arrivalBeepPending = false, arrivalBeepActive = false;
unsigned long arrivalBeepStartedMs = 0;

void blinkTone(Beeper &b, unsigned long now, unsigned int hz, unsigned long onMs, unsigned long offMs) {
  if (!b.init) {
    b.init = b.active = true;
    b.changedMs = now;
    tone(SPEAKER_PIN, hz);
  } else if (now - b.changedMs >= (b.active ? onMs : offMs)) {
    b.active = !b.active;
    b.changedMs = now;
    if (b.active) tone(SPEAKER_PIN, hz);
    else noTone(SPEAKER_PIN);
  }
}

void stopBeeper(Beeper &b) {
  if (b.init) noTone(SPEAKER_PIN);
  b = Beeper();
}

void updateAudioManager(unsigned long now) {
  const bool emergency = emergencyLatched || elevatorState == ElevatorState::EMERGENCY;
  const bool unknown = sensorFaultLatched || !positionKnown || elevatorState == ElevatorState::POSITION_UNKNOWN;

  // Emergency has the highest priority, then the position-unknown warning.
  if (emergency || unknown) {
    arrivalBeepPending = false;
    if (arrivalBeepActive) {
      noTone(SPEAKER_PIN);
      arrivalBeepActive = false;
    }
    if (emergency) {
      stopBeeper(unknownBeep);
      blinkTone(emergencyBeep, now, EMERGENCY_BEEP_HZ, EMERGENCY_BEEP_ON_MS, EMERGENCY_BEEP_OFF_MS);
    } else {
      stopBeeper(emergencyBeep);
      blinkTone(unknownBeep, now, POSITION_UNKNOWN_BEEP_HZ, POSITION_UNKNOWN_BEEP_ON_MS, POSITION_UNKNOWN_BEEP_OFF_MS);
    }
    return;
  }

  stopBeeper(emergencyBeep);
  stopBeeper(unknownBeep);

  if (arrivalBeepPending) {
    tone(SPEAKER_PIN, ARRIVAL_BEEP_HZ);
    arrivalBeepStartedMs = now;
    arrivalBeepActive = true;
    arrivalBeepPending = false;
  }
  if (arrivalBeepActive && now - arrivalBeepStartedMs >= ARRIVAL_BEEP_DURATION_MS) {
    noTone(SPEAKER_PIN);
    arrivalBeepActive = false;
  }
}

// ----------------------------- Display --------------------------------
char previousLcdLine1[17] = "", previousLcdLine2[17] = "";

// Pads the text to 16 chars and writes only the characters that changed
// (e.g. "Floor: 1" -> "Floor: 2" sends one character instead of 16).
void showRow(uint8_t row, const char *text, char *previous) {
  char padded[17];
  snprintf(padded, sizeof(padded), "%-16s", text);
  int8_t nextCol = -1;  // column the LCD cursor is already at
  for (uint8_t i = 0; i < 16; i++) {
    if (padded[i] == previous[i]) continue;
    if ((int8_t)i != nextCol) lcd.setCursor(i, row);
    lcd.print(padded[i]);
    previous[i] = padded[i];
    nextCol = i + 1;
  }
}

void updateDisplay() {
  static const char *const STATE_TEXT[] = {"POSITION UNKNOWN", "IDLE", "MOVING UP",
                                           "MOVING DOWN", "EMERGENCY", "SENSOR ERROR", "LOCATING"};
  char line1[17];
  if (isPositionValid()) snprintf(line1, sizeof(line1), "Floor: %u", currentFloor);
  else strcpy(line1, "Floor: --");

  showRow(0, line1, previousLcdLine1);
  showRow(1, emergencyLatched ? "EMERGENCY" : STATE_TEXT[(uint8_t)elevatorState], previousLcdLine2);
}

// ------------------------------ Motor ---------------------------------
void stopMotor() {
  analogWrite(MOTOR_ENA_PIN, 0);
  digitalWrite(MOTOR_IN1_PIN, LOW);
  digitalWrite(MOTOR_IN2_PIN, LOW);
}

void setMotorRotation(MotorRotation rotation) {
  // Emergency always has priority over a movement command.
  if (emergencyLatched || elevatorState == ElevatorState::EMERGENCY || rotation == MotorRotation::STOPPED) {
    stopMotor();
    return;
  }
  const bool cw = (rotation == MotorRotation::CLOCKWISE);
  digitalWrite(MOTOR_IN1_PIN, cw);
  digitalWrite(MOTOR_IN2_PIN, !cw);
  analogWrite(MOTOR_ENA_PIN, DEFAULT_MOTOR_PWM);
}

// ------------------------------ Inputs --------------------------------
void registerButtonPress(uint8_t idx) {
  if (idx >= BUTTON_COUNT) return;
  const bool external = idx < FLOOR_COUNT;
  const uint8_t floorIndex = idx % FLOOR_COUNT, requestedFloor = floorIndex + 1;

  // Ignore repeated requests for the floor currently being served.
  if (floorStopDelayActive && requestedFloor == currentFloor) {
    Serial.print(F("Request ignored: cabin is serving Floor "));
    Serial.println(requestedFloor);
    return;
  }

  (external ? externalRequests : internalRequests)[floorIndex] = true;
  Serial.print(external ? F("External") : F("Internal"));
  Serial.print(F(" request: Floor "));
  Serial.println(requestedFloor);
}

void readButtons(unsigned long now) {
  for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
    const bool raw = (digitalRead(BUTTON_PINS[i]) == HIGH);
    // INPUT_PULLUP: a stable HIGH -> LOW change means the button was pressed.
    if (debounce(raw, buttonCandidateHigh[i], buttonStableHigh[i], buttonStateChangeMs[i], BUTTON_DEBOUNCE_MS, now) &&
        !buttonStableHigh[i])
      registerButtonPress(i);
  }
}

void readFloorSensors(unsigned long now) {
  for (uint8_t i = 0; i < FLOOR_COUNT; i++) {
    const bool raw = (digitalRead(FLOOR_SENSOR_PINS[i]) == FLOOR_SENSOR_ACTIVE_LEVEL);

    // Only an inactive -> active change is a newly reached floor.
    if (debounce(raw, candidateFloorSensorStates[i], floorSensorStates[i], floorSensorChangeMs[i],
                 SENSOR_DEBOUNCE_MS, now) &&
        floorSensorStates[i]) {
      const uint8_t newFloor = i + 1;
      // Cut power first, before any printing: target reached, or any floor found while locating.
      if (newFloor == targetFloor || elevatorState == ElevatorState::LOCATING) stopMotor();
      if (newFloor != currentFloor) currentFloorJustServed = false;
      currentFloor = newFloor;
      positionKnown = true;
      if (travelWatchActive) travelSegmentStartedMs = now;  // fresh floor-to-floor segment
      Serial.print(F("Position detected: Floor "));
      Serial.println(currentFloor);
    }
  }
}

// ------------------------------ Safety --------------------------------
bool isPositionConfirmedForReset() {
  uint8_t activeFloor;
  return isPositionValid() && countActiveSensors(activeFloor) == 1 && activeFloor == currentFloor;
}

void attemptEmergencyReset() {
  // A sensor fault can be cleared only after a floor sensor confirms the cabin.
  if (sensorFaultLatched && !emergencyLatched) {
    if (!isPositionConfirmedForReset()) {
      Serial.println(F("Sensor fault reset denied: position is not confirmed"));
      return;
    }
    sensorFaultLatched = travelWatchActive = false;
    cancelAllMovement();
    elevatorState = ElevatorState::IDLE;
    Serial.println(F("Sensor fault: RESET COMPLETE"));
    Serial.println(F("All pending requests cleared"));
    return;
  }

  if (!emergencyLatched) return;

  // The emergency switch must be released before reset.
  if (digitalRead(EMERGENCY_PIN) == HIGH) {
    Serial.println(F("Reset denied: emergency button is still pressed"));
    return;
  }

  // Re-sync the position from the floor sensors:
  //  - one active: the cabin is at that floor
  //  - none active: the cabin is between floors, so locate (drive down) first
  //  - several active: ambiguous, so deny
  uint8_t activeFloor;
  const uint8_t activeCount = countActiveSensors(activeFloor);
  if (activeCount > 1) {
    Serial.println(F("Reset denied: multiple floor sensors active"));
    return;
  }

  emergencyLatched = false;
  targetFloor = 0;
  currentDirection = Direction::STOPPED;
  positionKnown = (activeCount == 1);
  currentFloor = positionKnown ? activeFloor : 0;
  if (sensorFaultLatched)  elevatorState = ElevatorState::SENSOR_ERROR;
  else if (positionKnown)  elevatorState = ElevatorState::IDLE;
  else                     elevatorState = ElevatorState::LOCATING;
  Serial.println(F("Emergency: RESET COMPLETE"));
  if (elevatorState == ElevatorState::LOCATING)
    Serial.println(F("Locating: moving down until a floor sensor is active"));
}

void updateSafetyManager(unsigned long now) {
  // Latch emergency: releasing the NO button does not clear it.
  if (digitalRead(EMERGENCY_PIN) == HIGH && !emergencyLatched) {
    emergencyLatched = true;
    cancelAllMovement();
    travelWatchActive = false;
    elevatorState = ElevatorState::EMERGENCY;
    Serial.println(F("Emergency: LATCHED"));
    Serial.println(F("All pending requests cleared"));
  }

  // Keep the motor disabled for the entire latched state.
  if (emergencyLatched) {
    analogWrite(MOTOR_ENA_PIN, 0);
    elevatorState = ElevatorState::EMERGENCY;
    floorStopDelayActive = false;
  }

  // Reset button (NO, INPUT_PULLUP): a stable HIGH -> LOW change is one press.
  const bool rawResetHigh = (digitalRead(RESET_PIN) == HIGH);
  if (debounce(rawResetHigh, resetButtonCandidateHigh, resetButtonStableHigh, resetButtonChangeMs,
               RESET_DEBOUNCE_MS, now) && !resetButtonStableHigh)
    attemptEmergencyReset();

  digitalWrite(EMERGENCY_LED_PIN, emergencyLatched);
}

// ---------------------------- Scheduling ------------------------------
// Returns the first requested floor starting at `from` and moving by `step`, or 0.
uint8_t scanRequests(int8_t from, int8_t step) {
  for (int8_t f = from; f >= 1 && f <= FLOOR_COUNT; f += step)
    if (isFloorRequested(f)) return f;
  return 0;
}

uint8_t findNextRequestedFloor() {
  if (!isPositionValid()) return 0;

  // LOOK: keep going in the current direction, otherwise reverse.
  const int8_t dir = (int8_t)currentDirection;
  if (dir != 0) {
    const uint8_t ahead = scanRequests(currentFloor + dir, dir);
    return ahead ? ahead : scanRequests(currentFloor - dir, -dir);
  }

  // When idle, choose the closest pending floor. Ties go to the lower floor.
  uint8_t closestFloor = 0, closestDistance = FLOOR_COUNT + 1;
  for (uint8_t f = 1; f <= FLOOR_COUNT; f++) {
    if (!isFloorRequested(f) || (currentFloorJustServed && f == currentFloor)) continue;
    const uint8_t distance = (f > currentFloor) ? f - currentFloor : currentFloor - f;
    if (distance < closestDistance) {
      closestDistance = distance;
      closestFloor = f;
    }
  }
  return closestFloor;
}

void updateScheduling() {
  if (emergencyLatched || elevatorState == ElevatorState::EMERGENCY || sensorFaultLatched ||
      elevatorState == ElevatorState::LOCATING || floorStopDelayActive)
    return;

  if (!isPositionValid()) {
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::POSITION_UNKNOWN;
    return;
  }

  // A request for the floor the cabin is already on is served immediately.
  if (isFloorRequested(currentFloor) && !currentFloorJustServed) {
    clearFloorRequests(currentFloor - 1);
    currentFloorJustServed = true;
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::IDLE;
    Serial.print(F("Current floor request served: Floor "));
    Serial.println(currentFloor);
    return;
  }

  const uint8_t nextFloor = findNextRequestedFloor();
  if (nextFloor == 0) {
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::IDLE;
    return;
  }

  const uint8_t previousTarget = targetFloor;
  const Direction previousDirection = currentDirection;

  targetFloor = nextFloor;
  currentDirection = (targetFloor > currentFloor) ? Direction::UP : Direction::DOWN;
  elevatorState = (currentDirection == Direction::UP) ? ElevatorState::MOVING_UP : ElevatorState::MOVING_DOWN;

  if (targetFloor != previousTarget || currentDirection != previousDirection) {
    Serial.print(F("Next target: Floor "));
    Serial.print(targetFloor);
    Serial.print(F(" | Direction: "));
    Serial.println(currentDirection == Direction::UP ? F("UP") : F("DOWN"));
  }
}

// ------------------------- Elevator Controller ------------------------
void updateElevatorController() {
  if (emergencyLatched || elevatorState == ElevatorState::EMERGENCY) {
    stopMotor();
    travelWatchActive = false;
    return;
  }

  if (sensorFaultLatched || elevatorState == ElevatorState::SENSOR_ERROR) {
    stopMotor();
    return;
  }

  // Non-blocking hold at an intermediate floor.
  if (floorStopDelayActive) {
    stopMotor();
    if (millis() - floorStopDelayStartedMs < INTERMEDIATE_FLOOR_STOP_MS) return;
    floorStopDelayActive = travelWatchActive = false;
    Serial.println(F("Intermediate floor stop complete"));
  }

  // Startup locating: drive down until any floor sensor becomes active.
  if (elevatorState == ElevatorState::LOCATING) {
    if (isPositionValid()) {
      stopMotor();
      currentDirection = Direction::STOPPED;
      elevatorState = ElevatorState::IDLE;
      travelWatchActive = false;
      Serial.print(F("Locating complete: Floor "));
      Serial.println(currentFloor);
    } else {
      currentDirection = Direction::DOWN;
      setMotorRotation(DOWN_MOTOR_ROTATION);
    }
    return;
  }

  if (!isPositionValid()) {
    stopMotor();
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::POSITION_UNKNOWN;
    return;
  }

  // Target reached: stop and serve that floor.
  if (targetFloor != 0 && currentFloor == targetFloor) {
    stopMotor();
    clearFloorRequests(currentFloor - 1);
    currentFloorJustServed = true;
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::IDLE;
    travelWatchActive = false;
    arrivalBeepPending = true;

    Serial.print(F("Target reached: Floor "));
    Serial.println(currentFloor);

    // Pause for two seconds only when another request is still pending.
    if (hasRequests()) {
      floorStopDelayActive = true;
      floorStopDelayStartedMs = millis();
      Serial.println(F("Intermediate floor stop: 2 seconds"));
    }
    return;
  }

  if (targetFloor == 0) {
    stopMotor();
    if (elevatorState != ElevatorState::POSITION_UNKNOWN) elevatorState = ElevatorState::IDLE;
    return;
  }

  // Translate the logical direction into a motor rotation.
  const bool up = targetFloor > currentFloor;
  currentDirection = up ? Direction::UP : Direction::DOWN;
  elevatorState = up ? ElevatorState::MOVING_UP : ElevatorState::MOVING_DOWN;
  setMotorRotation(up ? UP_MOTOR_ROTATION : DOWN_MOTOR_ROTATION);
}

void updateSensorTimeout(unsigned long now) {
  if (emergencyLatched || sensorFaultLatched) return;

  if (elevatorState != ElevatorState::MOVING_UP && elevatorState != ElevatorState::MOVING_DOWN &&
      elevatorState != ElevatorState::LOCATING) {
    travelWatchActive = false;
    return;
  }

  if (!travelWatchActive) {
    travelWatchActive = true;
    travelSegmentStartedMs = now;
    return;
  }

  if (now - travelSegmentStartedMs >= MAX_FLOOR_TO_FLOOR_TRAVEL_MS) {
    sensorFaultLatched = true;
    travelWatchActive = false;
    stopMotor();
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::SENSOR_ERROR;
    Serial.println(F("SENSOR ERROR: floor sensor timeout"));
    Serial.println(F("Motor stopped; press RESET after position is confirmed"));
  }
}

// ------------------------ Fast startup detection ----------------------
// Reads the floor sensors once at power-up and resolves the position immediately.
void detectInitialPosition() {
  delay(2);  // let the sensor inputs settle
  const unsigned long now = millis();

  for (uint8_t i = 0; i < FLOOR_COUNT; i++) {
    const bool raw = (digitalRead(FLOOR_SENSOR_PINS[i]) == FLOOR_SENSOR_ACTIVE_LEVEL);
    floorSensorStates[i] = candidateFloorSensorStates[i] = raw;
    floorSensorChangeMs[i] = now;
  }

  uint8_t detectedFloor;
  const uint8_t count = countActiveSensors(detectedFloor);
  positionKnown = (count == 1);
  currentFloor = positionKnown ? detectedFloor : 0;

  // No sensor active (between floors) -> drive down until one is found.
  // Multiple sensors active is ambiguous, so that case stays POSITION_UNKNOWN.
  if (emergencyLatched)   elevatorState = ElevatorState::EMERGENCY;
  else if (positionKnown) elevatorState = ElevatorState::IDLE;
  else if (count == 0)    elevatorState = ElevatorState::LOCATING;
  else                    elevatorState = ElevatorState::POSITION_UNKNOWN;

  if (positionKnown) {
    Serial.print(F("Initial position: Floor "));
    Serial.println(currentFloor);
  } else {
    Serial.print(F("Initial position: UNKNOWN ("));
    Serial.print(count == 0 ? F("no floor sensor active") : F("multiple floor sensors active"));
    Serial.println(')');
  }
  if (elevatorState == ElevatorState::LOCATING)
    Serial.println(F("Locating: moving down until a floor sensor is active"));
}

// --------------------------- Arduino entry ----------------------------
void setup() {
  // Disable the motor before initializing anything else.
  pinMode(MOTOR_ENA_PIN, OUTPUT);
  pinMode(MOTOR_IN1_PIN, OUTPUT);
  pinMode(MOTOR_IN2_PIN, OUTPUT);
  stopMotor();

  Serial.begin(115200);

  pinMode(EMERGENCY_PIN, INPUT);
  pinMode(RESET_PIN, INPUT_PULLUP);
  pinMode(EMERGENCY_LED_PIN, OUTPUT);
  pinMode(SPEAKER_PIN, OUTPUT);
  noTone(SPEAKER_PIN);

  resetButtonStableHigh = resetButtonCandidateHigh = (digitalRead(RESET_PIN) == HIGH);
  emergencyLatched = (digitalRead(EMERGENCY_PIN) == HIGH);
  digitalWrite(EMERGENCY_LED_PIN, emergencyLatched);

  // IR module has its own pull-up, so plain INPUT is correct.
  for (uint8_t i = 0; i < FLOOR_COUNT; i++) pinMode(FLOOR_SENSOR_PINS[i], INPUT);

  detectInitialPosition();   // first thing after the pins, before anything slow

  for (uint8_t i = 0; i < BUTTON_COUNT; i++) {
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
    buttonStableHigh[i] = buttonCandidateHigh[i] = (digitalRead(BUTTON_PINS[i]) == HIGH);
  }

  Wire.begin();
  lcd.init();
  lcd.backlight();
  updateDisplay();           // shows the floor immediately, no "Starting..." screen

  Serial.println(F("Smart Elevator: startup complete"));
  Serial.println(emergencyLatched ? F("Emergency: ACTIVE") : F("Emergency: NORMAL"));
  Serial.println(elevatorState == ElevatorState::LOCATING ? F("Motor output: LOCATING (moving down)")
                                                          : F("Motor output: DISABLED"));

  const unsigned long now = millis();
  for (uint8_t i = 0; i < BUTTON_COUNT; i++) buttonStateChangeMs[i] = now;
  for (uint8_t i = 0; i < FLOOR_COUNT; i++) floorSensorChangeMs[i] = now;
  resetButtonChangeMs = now;
  lastButtonScanMs = lastPositionScanMs = lastSchedulingUpdateMs = now;
}

void loop() {
  const unsigned long now = millis();

  updateSafetyManager(now);

  if (now - lastButtonScanMs >= BUTTON_SCAN_INTERVAL_MS) {
    lastButtonScanMs = now;
    readButtons(now);
  }

  if (now - lastPositionScanMs >= POSITION_SCAN_INTERVAL_MS) {
    lastPositionScanMs = now;
    readFloorSensors(now);
  }

  updateSensorTimeout(now);       // detect a missing floor sensor before the next motor command
  updateElevatorController();     // serve a newly reached target before scheduling another
  updateDisplay();                // show the new floor right away

  if (now - lastSchedulingUpdateMs >= SCHEDULING_INTERVAL_MS) {
    lastSchedulingUpdateMs = now;
    updateScheduling();
  }

  updateElevatorController();
  updateDisplay();
  updateAudioManager(now);
}
