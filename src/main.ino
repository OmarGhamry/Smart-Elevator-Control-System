/*
  Smart Elevator Control System
  Arduino Uno R3 / Proteus simulation.
*/

#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>

// -----------------------------------------------------------------------------
// System configuration
// -----------------------------------------------------------------------------

constexpr uint8_t FLOOR_COUNT = 3;
constexpr unsigned long BUTTON_SCAN_INTERVAL_MS = 20;
constexpr unsigned long BUTTON_DEBOUNCE_MS = 40;
constexpr unsigned long POSITION_SCAN_INTERVAL_MS = 20;
constexpr unsigned long SENSOR_DEBOUNCE_MS = 30;
constexpr unsigned long POSITION_STARTUP_CHECK_MS = 50;
constexpr unsigned long RESET_DEBOUNCE_MS = 40;
constexpr unsigned long INTERMEDIATE_FLOOR_STOP_MS = 2000;
constexpr unsigned long MAX_FLOOR_TO_FLOOR_TRAVEL_MS = 5000;

// -----------------------------------------------------------------------------
// Arduino Uno pin mapping
// -----------------------------------------------------------------------------

constexpr uint8_t EMERGENCY_PIN = A0;  // NO switch: LOW = normal, HIGH = pressed
constexpr uint8_t EMERGENCY_LED_PIN = 13;  // Red LED: ON while emergency is latched
constexpr uint8_t RESET_PIN = 7;       // NO push button: LOW while pressed
constexpr uint8_t SPEAKER_PIN   = A1;
constexpr uint8_t I2C_SDA_PIN = A4;
constexpr uint8_t I2C_SCL_PIN = A5;

LiquidCrystal_I2C lcd(0x27, 16, 2);

constexpr uint8_t MOTOR_IN1_PIN = 5;
constexpr uint8_t MOTOR_IN2_PIN = 6;
constexpr uint8_t MOTOR_ENA_PIN = 9;
constexpr uint8_t DEFAULT_MOTOR_PWM = 150;

const uint8_t FLOOR_SENSOR_PINS[FLOOR_COUNT] = {10, 11, 12};
constexpr uint8_t FLOOR_SENSOR_ACTIVE_LEVEL = HIGH;

// -----------------------------------------------------------------------------
// Direct button mapping — NO buttons wired between input pins and GND
// -----------------------------------------------------------------------------

// Order: external floors 1–3, then internal floors 1–3.
const uint8_t BUTTON_PINS[6] = {2, 3, 4, 8, A2, A3};

// -----------------------------------------------------------------------------
// Shared application state
// -----------------------------------------------------------------------------

enum class ElevatorState : uint8_t {
  POSITION_UNKNOWN,
  IDLE,
  MOVING_UP,
  MOVING_DOWN,
  EMERGENCY,
  SENSOR_ERROR
};

enum class Direction : int8_t {
  DOWN = -1,
  STOPPED = 0,
  UP = 1
};

// Floors are numbered 1..4. Zero means that the position is unknown.
uint8_t currentFloor = 0;
uint8_t targetFloor = 0;
Direction currentDirection = Direction::STOPPED;
ElevatorState elevatorState = ElevatorState::POSITION_UNKNOWN;
bool positionKnown = false;
bool emergencyLatched = false;
bool floorStopDelayActive = false;
unsigned long floorStopDelayStartedMs = 0;
bool currentFloorJustServed = false;
bool sensorFaultLatched = false;
bool travelWatchActive = false;
unsigned long travelSegmentStartedMs = 0;

bool internalRequests[FLOOR_COUNT] = {false};
bool externalRequests[FLOOR_COUNT] = {false};

bool buttonStableHigh[6] = {true, true, true, true, true, true};
bool buttonCandidateHigh[6] = {true, true, true, true, true, true};
unsigned long buttonStateChangeMs[6] = {0};

bool floorSensorStates[FLOOR_COUNT] = {false};
bool candidateFloorSensorStates[FLOOR_COUNT] = {false};
unsigned long floorSensorChangeMs[FLOOR_COUNT] = {0};
bool positionSensorsInitialized = false;
unsigned long positionStartupCheckMs = 0;

unsigned long lastButtonScanMs = 0;
unsigned long lastPositionScanMs = 0;
unsigned long lastSchedulingUpdateMs = 0;
unsigned long lastAudioUpdateMs = 0;

bool resetButtonStableHigh = true;
bool resetButtonCandidateHigh = true;
unsigned long resetButtonChangeMs = 0;

// -----------------------------------------------------------------------------
// LCD Display Manager — 16x2 I2C LCD
// -----------------------------------------------------------------------------

char previousLcdLine1[17] = "";
char previousLcdLine2[17] = "";

// -----------------------------------------------------------------------------
// Audio Manager — non-blocking arrival and emergency notifications
// -----------------------------------------------------------------------------

constexpr unsigned int ARRIVAL_BEEP_FREQUENCY_HZ = 1500;
constexpr unsigned long ARRIVAL_BEEP_DURATION_MS = 150;

constexpr unsigned int EMERGENCY_BEEP_FREQUENCY_HZ = 1000;
constexpr unsigned long EMERGENCY_BEEP_ON_MS = 120;
constexpr unsigned long EMERGENCY_BEEP_OFF_MS = 120;

constexpr unsigned int POSITION_UNKNOWN_BEEP_FREQUENCY_HZ = 600;
constexpr unsigned long POSITION_UNKNOWN_BEEP_ON_MS = 300;
constexpr unsigned long POSITION_UNKNOWN_BEEP_OFF_MS = 700;

bool arrivalBeepPending = false;
bool arrivalBeepActive = false;
unsigned long arrivalBeepStartedMs = 0;

bool emergencyBeepInitialized = false;
bool emergencyBeepActive = false;
unsigned long emergencyBeepChangedMs = 0;

bool positionUnknownBeepInitialized = false;
bool positionUnknownBeepActive = false;
unsigned long positionUnknownBeepChangedMs = 0;

void requestArrivalBeep() {
  arrivalBeepPending = true;
}

void updateAudioManager(unsigned long now) {
  // Emergency audio has the highest priority and overrides all other sounds.
  if (emergencyLatched || elevatorState == ElevatorState::EMERGENCY) {
    arrivalBeepPending = false;

    if (arrivalBeepActive || positionUnknownBeepActive) {
      noTone(SPEAKER_PIN);
      arrivalBeepActive = false;
      positionUnknownBeepActive = false;
    }

    positionUnknownBeepInitialized = false;

    if (!emergencyBeepInitialized) {
      tone(SPEAKER_PIN, EMERGENCY_BEEP_FREQUENCY_HZ);
      emergencyBeepActive = true;
      emergencyBeepChangedMs = now;
      emergencyBeepInitialized = true;
    } else if (emergencyBeepActive &&
               now - emergencyBeepChangedMs >= EMERGENCY_BEEP_ON_MS) {
      noTone(SPEAKER_PIN);
      emergencyBeepActive = false;
      emergencyBeepChangedMs = now;
    } else if (!emergencyBeepActive &&
               now - emergencyBeepChangedMs >= EMERGENCY_BEEP_OFF_MS) {
      tone(SPEAKER_PIN, EMERGENCY_BEEP_FREQUENCY_HZ);
      emergencyBeepActive = true;
      emergencyBeepChangedMs = now;
    }

    return;
  }

  // Stop and reset the emergency pattern after a valid manual reset.
  if (emergencyBeepInitialized) {
    noTone(SPEAKER_PIN);
    emergencyBeepInitialized = false;
    emergencyBeepActive = false;
  }

  // Alert only after startup sensor evaluation confirms an unknown position.
  if (sensorFaultLatched ||
      (positionSensorsInitialized &&
       (!positionKnown || elevatorState == ElevatorState::POSITION_UNKNOWN))) {
    arrivalBeepPending = false;

    if (arrivalBeepActive) {
      noTone(SPEAKER_PIN);
      arrivalBeepActive = false;
    }

    if (!positionUnknownBeepInitialized) {
      tone(SPEAKER_PIN, POSITION_UNKNOWN_BEEP_FREQUENCY_HZ);
      positionUnknownBeepActive = true;
      positionUnknownBeepChangedMs = now;
      positionUnknownBeepInitialized = true;
    } else if (positionUnknownBeepActive &&
               now - positionUnknownBeepChangedMs >= POSITION_UNKNOWN_BEEP_ON_MS) {
      noTone(SPEAKER_PIN);
      positionUnknownBeepActive = false;
      positionUnknownBeepChangedMs = now;
    } else if (!positionUnknownBeepActive &&
               now - positionUnknownBeepChangedMs >= POSITION_UNKNOWN_BEEP_OFF_MS) {
      tone(SPEAKER_PIN, POSITION_UNKNOWN_BEEP_FREQUENCY_HZ);
      positionUnknownBeepActive = true;
      positionUnknownBeepChangedMs = now;
    }

    return;
  }

  // Stop the position warning as soon as the cabin position is confirmed.
  if (positionUnknownBeepInitialized) {
    noTone(SPEAKER_PIN);
    positionUnknownBeepInitialized = false;
    positionUnknownBeepActive = false;
  }

  if (arrivalBeepPending) {
    tone(SPEAKER_PIN, ARRIVAL_BEEP_FREQUENCY_HZ);
    arrivalBeepStartedMs = now;
    arrivalBeepActive = true;
    arrivalBeepPending = false;
  }

  if (arrivalBeepActive &&
      now - arrivalBeepStartedMs >= ARRIVAL_BEEP_DURATION_MS) {
    noTone(SPEAKER_PIN);
    arrivalBeepActive = false;
  }
}

// -----------------------------------------------------------------------------

void updateDisplay() {
  char line1[17];
  char line2[17];

  if (positionKnown && currentFloor >= 1 && currentFloor <= FLOOR_COUNT) {
    snprintf(line1, sizeof(line1), "Floor: %u", currentFloor);
  } else {
    snprintf(line1, sizeof(line1), "Floor: --");
  }

  if (emergencyLatched || elevatorState == ElevatorState::EMERGENCY) {
    snprintf(line2, sizeof(line2), "EMERGENCY");
  } else {
    switch (elevatorState) {
      case ElevatorState::POSITION_UNKNOWN:
        snprintf(line2, sizeof(line2), "POSITION UNKNOWN");
        break;
      case ElevatorState::IDLE:
        snprintf(line2, sizeof(line2), "IDLE");
        break;
      case ElevatorState::MOVING_UP:
        snprintf(line2, sizeof(line2), "MOVING UP");
        break;
      case ElevatorState::MOVING_DOWN:
        snprintf(line2, sizeof(line2), "MOVING DOWN");
        break;
      case ElevatorState::EMERGENCY:
        snprintf(line2, sizeof(line2), "EMERGENCY");
        break;
      case ElevatorState::SENSOR_ERROR:
        snprintf(line2, sizeof(line2), "SENSOR ERROR");
        break;
    }
  }

  // Update only changed rows to avoid unnecessary LCD flicker.
  if (strcmp(line1, previousLcdLine1) != 0) {
    lcd.setCursor(0, 0);
    lcd.print(F("                "));
    lcd.setCursor(0, 0);
    lcd.print(line1);
    strcpy(previousLcdLine1, line1);
  }

  if (strcmp(line2, previousLcdLine2) != 0) {
    lcd.setCursor(0, 1);
    lcd.print(F("                "));
    lcd.setCursor(0, 1);
    lcd.print(line2);
    strcpy(previousLcdLine2, line2);
  }
}

// -----------------------------------------------------------------------------
// Motor Controller — direction-neutral rotation commands
// -----------------------------------------------------------------------------
// Rotation A/B are intentionally not mapped to elevator UP/DOWN yet.
// That mapping depends on the physical motor, pulley, and rope arrangement.

enum class MotorRotation : uint8_t {
  STOPPED,
  CLOCKWISE,
  COUNTERCLOCKWISE
};
void setMotorRotation(MotorRotation rotation);
// PROVISIONAL mapping for Proteus integration.
// Confirm the real UP/DOWN relationship on the physical pulley before hardware use.
constexpr MotorRotation UP_MOTOR_ROTATION = MotorRotation::COUNTERCLOCKWISE;
constexpr MotorRotation DOWN_MOTOR_ROTATION = MotorRotation::CLOCKWISE;

void stopMotor() {
  analogWrite(MOTOR_ENA_PIN, 0);
  digitalWrite(MOTOR_IN1_PIN, LOW);
  digitalWrite(MOTOR_IN2_PIN, LOW);
}

void setMotorRotation(MotorRotation rotation) {
  // Emergency always has priority over a movement command.
  if (emergencyLatched || elevatorState == ElevatorState::EMERGENCY ||
      rotation == MotorRotation::STOPPED) {
    stopMotor();
    return;
  }

  if (rotation == MotorRotation::CLOCKWISE) {
    digitalWrite(MOTOR_IN1_PIN, HIGH);
    digitalWrite(MOTOR_IN2_PIN, LOW);
  } else {
    digitalWrite(MOTOR_IN1_PIN, LOW);
    digitalWrite(MOTOR_IN2_PIN, HIGH);
  }

  analogWrite(MOTOR_ENA_PIN, DEFAULT_MOTOR_PWM);
}

// -----------------------------------------------------------------------------
// Request Manager — stores and clears floor requests
// -----------------------------------------------------------------------------

void addInternalRequest(uint8_t floorIndex) {
  if (floorIndex < FLOOR_COUNT) {
    internalRequests[floorIndex] = true;
  }
}

void addExternalRequest(uint8_t floorIndex) {
  if (floorIndex < FLOOR_COUNT) {
    externalRequests[floorIndex] = true;
  }
}

bool hasRequests() {
  for (uint8_t floorIndex = 0; floorIndex < FLOOR_COUNT; floorIndex++) {
    if (internalRequests[floorIndex] || externalRequests[floorIndex]) {
      return true;
    }
  }
  return false;
}

void clearFloorRequests(uint8_t floorIndex) {
  if (floorIndex >= FLOOR_COUNT) {
    return;
  }

  const bool hadRequest =
      internalRequests[floorIndex] || externalRequests[floorIndex];

  internalRequests[floorIndex] = false;
  externalRequests[floorIndex] = false;

  if (hadRequest) {
    Serial.print(F("Requests cleared at Floor "));
    Serial.println(floorIndex + 1);
  }
}

// -----------------------------------------------------------------------------
// Input Manager — six direct NO buttons with per-button debouncing
// -----------------------------------------------------------------------------

void registerButtonPress(uint8_t buttonIndex) {
  if (buttonIndex >= 6) {
    return;
  }

  const uint8_t floorIndex = (buttonIndex < 3)
      ? buttonIndex
      : buttonIndex - 3;
  const uint8_t requestedFloor = floorIndex + 1;

  // Ignore repeated requests for the floor that has just been served while
  // the cabin is still there. Once another floor is detected, new requests
  // for the previously served floor are accepted normally.
  if (floorStopDelayActive && requestedFloor == currentFloor) {
    Serial.print(F("Request ignored: cabin is serving Floor "));
    Serial.println(requestedFloor);
    return;
  }

  if (buttonIndex < 3) {
    addExternalRequest(floorIndex);
    Serial.print(F("External request: Floor "));
    Serial.println(requestedFloor);
  } else {
    addInternalRequest(floorIndex);
    Serial.print(F("Internal request: Floor "));
    Serial.println(requestedFloor);
  }
}

void readButtons(unsigned long now) {
  for (uint8_t buttonIndex = 0; buttonIndex < 6; buttonIndex++) {
    const bool rawIsHigh = (digitalRead(BUTTON_PINS[buttonIndex]) == HIGH);

    if (rawIsHigh != buttonCandidateHigh[buttonIndex]) {
      buttonCandidateHigh[buttonIndex] = rawIsHigh;
      buttonStateChangeMs[buttonIndex] = now;
    }

    if (buttonCandidateHigh[buttonIndex] != buttonStableHigh[buttonIndex] &&
        now - buttonStateChangeMs[buttonIndex] >= BUTTON_DEBOUNCE_MS) {
      const bool wasHigh = buttonStableHigh[buttonIndex];
      buttonStableHigh[buttonIndex] = buttonCandidateHigh[buttonIndex];

      // INPUT_PULLUP: a HIGH -> LOW transition means the NO button was pressed.
      if (wasHigh && !buttonStableHigh[buttonIndex]) {
        registerButtonPress(buttonIndex);
      }
    }
  }
}

// -----------------------------------------------------------------------------
// Position Manager — four IR floor sensors
// -----------------------------------------------------------------------------

void readFloorSensors(unsigned long now) {
  bool allSensorsStable = true;

  for (uint8_t floorIndex = 0; floorIndex < FLOOR_COUNT; floorIndex++) {
    const bool rawDetected =
        (digitalRead(FLOOR_SENSOR_PINS[floorIndex]) == FLOOR_SENSOR_ACTIVE_LEVEL);

    if (rawDetected != candidateFloorSensorStates[floorIndex]) {
      candidateFloorSensorStates[floorIndex] = rawDetected;
      floorSensorChangeMs[floorIndex] = now;
    }

    if (candidateFloorSensorStates[floorIndex] != floorSensorStates[floorIndex]) {
      if (now - floorSensorChangeMs[floorIndex] >= SENSOR_DEBOUNCE_MS) {
        const bool wasDetected = floorSensorStates[floorIndex];
        floorSensorStates[floorIndex] = candidateFloorSensorStates[floorIndex];

        // After startup calibration, only a new inactive -> active transition
        // represents a newly reached floor.
        if (positionSensorsInitialized &&
            !wasDetected && floorSensorStates[floorIndex]) {
          const uint8_t newlyDetectedFloor = floorIndex + 1;
          if (newlyDetectedFloor != currentFloor) {
            // Once the cabin leaves a served floor, any new request for that
            // floor becomes eligible to be served on a later pass.
            currentFloorJustServed = false;
          }

          currentFloor = newlyDetectedFloor;
          positionKnown = true;

          // A newly confirmed floor starts a fresh floor-to-floor travel segment.
          if (travelWatchActive) {
            travelSegmentStartedMs = now;
          }

          Serial.print(F("Position detected: Floor "));
          Serial.println(currentFloor);
        }
      } else {
        allSensorsStable = false;
      }
    }
  }

  // At startup, wait until every sensor has settled before determining whether
  // the cabin is already aligned with exactly one floor sensor.
  if (!positionSensorsInitialized &&
      allSensorsStable &&
      now - positionStartupCheckMs >= POSITION_STARTUP_CHECK_MS) {
    uint8_t detectedCount = 0;
    uint8_t detectedFloor = 0;

    for (uint8_t floorIndex = 0; floorIndex < FLOOR_COUNT; floorIndex++) {
      if (floorSensorStates[floorIndex]) {
        detectedCount++;
        detectedFloor = floorIndex + 1;
      }
    }

    if (detectedCount == 1) {
      currentFloor = detectedFloor;
      positionKnown = true;
      Serial.print(F("Initial position: Floor "));
      Serial.println(currentFloor);
    } else {
      currentFloor = 0;
      positionKnown = false;

      if (detectedCount == 0) {
        Serial.println(F("Initial position: UNKNOWN (no floor sensor active)"));
      } else {
        Serial.println(F("Initial position: UNKNOWN (multiple floor sensors active)"));
      }
    }

    positionSensorsInitialized = true;
  }
}

// -----------------------------------------------------------------------------
// Safety Manager — emergency latch and guarded manual reset
// -----------------------------------------------------------------------------

bool isPositionConfirmedForReset() {
  if (!positionSensorsInitialized || !positionKnown ||
      currentFloor < 1 || currentFloor > FLOOR_COUNT) {
    return false;
  }

  uint8_t activeSensorCount = 0;
  uint8_t activeFloor = 0;

  for (uint8_t floorIndex = 0; floorIndex < FLOOR_COUNT; floorIndex++) {
    if (floorSensorStates[floorIndex]) {
      activeSensorCount++;
      activeFloor = floorIndex + 1;
    }
  }

  return activeSensorCount == 1 && activeFloor == currentFloor;
}

void attemptEmergencyReset() {
  // A sensor fault can be cleared only after a floor sensor confirms the cabin.
  if (sensorFaultLatched && !emergencyLatched) {
    if (!isPositionConfirmedForReset()) {
      Serial.println(F("Sensor fault reset denied: position is not confirmed"));
      return;
    }

    sensorFaultLatched = false;
    travelWatchActive = false;

    // A sensor fault reset cancels all pending requests.
    for (uint8_t floorIndex = 0; floorIndex < FLOOR_COUNT; floorIndex++) {
      internalRequests[floorIndex] = false;
      externalRequests[floorIndex] = false;
    }

    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    floorStopDelayActive = false;
    currentFloorJustServed = false;
    elevatorState = ElevatorState::IDLE;

    Serial.println(F("Sensor fault: RESET COMPLETE"));
    Serial.println(F("All pending requests cleared"));
    return;
  }

  if (!emergencyLatched) {
    return;
  }

  // The emergency NO switch must be released before reset is accepted.
  if (digitalRead(EMERGENCY_PIN) == HIGH) {
    Serial.println(F("Reset denied: emergency button is still pressed"));
    return;
  }

  // Never resume motion from an uncertain or unconfirmed cabin position.
  if (!isPositionConfirmedForReset()) {
    Serial.println(F("Reset denied: position is not confirmed"));
    return;
  }

  emergencyLatched = false;
  targetFloor = 0;
  currentDirection = Direction::STOPPED;
  elevatorState = sensorFaultLatched
      ? ElevatorState::SENSOR_ERROR
      : ElevatorState::IDLE;

  Serial.println(F("Emergency: RESET COMPLETE"));
}

void updateSafetyManager(unsigned long now) {
  // Latch the emergency state. Releasing the NO button does not clear it.
  if (digitalRead(EMERGENCY_PIN) == HIGH && !emergencyLatched) {
    emergencyLatched = true;

    // Emergency cancels every pending cabin and hall request.
    for (uint8_t floorIndex = 0; floorIndex < FLOOR_COUNT; floorIndex++) {
      internalRequests[floorIndex] = false;
      externalRequests[floorIndex] = false;
    }

    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    floorStopDelayActive = false;
    currentFloorJustServed = false;
    travelWatchActive = false;
    elevatorState = ElevatorState::EMERGENCY;
    Serial.println(F("Emergency: LATCHED"));
    Serial.println(F("All pending requests cleared"));
  }

  // Keep the Arduino motor command disabled for the entire latched state.
  if (emergencyLatched) {
    analogWrite(MOTOR_ENA_PIN, 0);
    elevatorState = ElevatorState::EMERGENCY;
    floorStopDelayActive = false;
  }

  // Debounce the normally-open reset button (INPUT_PULLUP).
  const bool rawResetHigh = (digitalRead(RESET_PIN) == HIGH);

  if (rawResetHigh != resetButtonCandidateHigh) {
    resetButtonCandidateHigh = rawResetHigh;
    resetButtonChangeMs = now;
  }

  if (resetButtonCandidateHigh != resetButtonStableHigh &&
      now - resetButtonChangeMs >= RESET_DEBOUNCE_MS) {
    const bool wasHigh = resetButtonStableHigh;
    resetButtonStableHigh = resetButtonCandidateHigh;

    // A HIGH -> LOW transition is one deliberate reset-button press.
    if (wasHigh && !resetButtonStableHigh) {
      attemptEmergencyReset();
    }
  }

  // Keep the red LED synchronized with the latched emergency state.
  digitalWrite(EMERGENCY_LED_PIN, emergencyLatched ? HIGH : LOW);
}

// -----------------------------------------------------------------------------
// Scheduling Manager — LOOK-style directional request selection
// -----------------------------------------------------------------------------

constexpr unsigned long SCHEDULING_INTERVAL_MS = 100;

bool isFloorRequested(uint8_t floorIndex) {
  if (floorIndex >= FLOOR_COUNT) {
    return false;
  }

  return internalRequests[floorIndex] || externalRequests[floorIndex];
}

uint8_t findNextRequestedFloor() {
  if (!positionKnown || currentFloor < 1 || currentFloor > FLOOR_COUNT) {
    return 0;
  }

  // Continue in the current direction first.
  if (currentDirection == Direction::UP) {
    for (uint8_t floor = currentFloor + 1; floor <= FLOOR_COUNT; floor++) {
      if (isFloorRequested(floor - 1)) {
        return floor;
      }
    }
  } else if (currentDirection == Direction::DOWN) {
    for (int8_t floor = currentFloor - 1; floor >= 1; floor--) {
      if (isFloorRequested((uint8_t)(floor - 1))) {
        return (uint8_t)floor;
      }
    }
  }

  // No request remains ahead: look in the opposite direction.
  if (currentDirection == Direction::UP) {
    for (int8_t floor = currentFloor - 1; floor >= 1; floor--) {
      if (isFloorRequested((uint8_t)(floor - 1))) {
        return (uint8_t)floor;
      }
    }
  } else if (currentDirection == Direction::DOWN) {
    for (uint8_t floor = currentFloor + 1; floor <= FLOOR_COUNT; floor++) {
      if (isFloorRequested(floor - 1)) {
        return floor;
      }
    }
  } else {
    // When idle, choose the closest pending floor. Ties go to the lower floor.
    uint8_t closestFloor = 0;
    uint8_t closestDistance = FLOOR_COUNT + 1;

    for (uint8_t floor = 1; floor <= FLOOR_COUNT; floor++) {
      if (!isFloorRequested(floor - 1) ||
          (currentFloorJustServed && floor == currentFloor)) {
        continue;
      }

      const uint8_t distance = (floor > currentFloor)
          ? floor - currentFloor
          : currentFloor - floor;

      if (distance < closestDistance) {
        closestDistance = distance;
        closestFloor = floor;
      }
    }

    return closestFloor;
  }

  return 0;
}

void updateScheduling() {
  if (emergencyLatched || elevatorState == ElevatorState::EMERGENCY ||
      sensorFaultLatched || floorStopDelayActive) {
    return;
  }

  if (!positionKnown || currentFloor < 1 || currentFloor > FLOOR_COUNT) {
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::POSITION_UNKNOWN;
    return;
  }

  // A request for the floor the cabin is already on must be served
  // immediately; it must never be interpreted as a DOWN movement.
  if (isFloorRequested(currentFloor - 1) && !currentFloorJustServed) {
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
  currentDirection = (targetFloor > currentFloor)
      ? Direction::UP
      : Direction::DOWN;
  elevatorState = (currentDirection == Direction::UP)
      ? ElevatorState::MOVING_UP
      : ElevatorState::MOVING_DOWN;

  if (targetFloor != previousTarget || currentDirection != previousDirection) {
    Serial.print(F("Next target: Floor "));
    Serial.print(targetFloor);
    Serial.print(F(" | Direction: "));
    Serial.println(currentDirection == Direction::UP ? F("UP") : F("DOWN"));
  }
}

// -----------------------------------------------------------------------------
// Elevator Controller — coordinates scheduling, position, and safe stopping
// -----------------------------------------------------------------------------
// Motor direction mapping is intentionally kept separate until the physical
// UP/DOWN relationship of the pulley is confirmed.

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

  // Hold the cabin at an intermediate requested floor without blocking the
  // main loop, so safety, buttons, and sensors remain responsive.
  if (floorStopDelayActive) {
    stopMotor();

    if (millis() - floorStopDelayStartedMs < INTERMEDIATE_FLOOR_STOP_MS) {
      return;
    }

    floorStopDelayActive = false;
    travelWatchActive = false;
    Serial.println(F("Intermediate floor stop complete"));
  }

  if (!positionKnown || currentFloor < 1 || currentFloor > FLOOR_COUNT) {
    stopMotor();
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::POSITION_UNKNOWN;
    return;
  }

  // If the cabin reaches its selected target, stop and serve that floor.
  if (targetFloor != 0 && currentFloor == targetFloor) {
    stopMotor();
    clearFloorRequests(currentFloor - 1);
    currentFloorJustServed = true;
    targetFloor = 0;
    currentDirection = Direction::STOPPED;
    elevatorState = ElevatorState::IDLE;
    travelWatchActive = false;

    Serial.print(F("Target reached: Floor "));
    Serial.println(currentFloor);
    requestArrivalBeep();

    // Pause for two seconds only when another floor request is still pending.
    if (hasRequests()) {
      floorStopDelayActive = true;
      floorStopDelayStartedMs = millis();
      Serial.println(F("Intermediate floor stop: 2 seconds"));
    }

    return;
  }

  if (targetFloor == 0) {
    stopMotor();
    if (elevatorState != ElevatorState::POSITION_UNKNOWN) {
      elevatorState = ElevatorState::IDLE;
    }
    return;
  }

  // Translate the scheduler's logical direction into a motor rotation.
  // The timeout monitor starts when the controller actually begins moving.
  if (targetFloor > currentFloor) {
    currentDirection = Direction::UP;
    elevatorState = ElevatorState::MOVING_UP;
    setMotorRotation(UP_MOTOR_ROTATION);
  } else if (targetFloor < currentFloor) {
    currentDirection = Direction::DOWN;
    elevatorState = ElevatorState::MOVING_DOWN;
    setMotorRotation(DOWN_MOTOR_ROTATION);
  }
}

// -----------------------------------------------------------------------------
// Arduino entry points
// -----------------------------------------------------------------------------

void setup() {
  // Disable the motor before initializing the rest of the system.
  pinMode(MOTOR_ENA_PIN, OUTPUT);
  pinMode(MOTOR_IN1_PIN, OUTPUT);
  pinMode(MOTOR_IN2_PIN, OUTPUT);
  analogWrite(MOTOR_ENA_PIN, 0);
  digitalWrite(MOTOR_IN1_PIN, LOW);
  digitalWrite(MOTOR_IN2_PIN, LOW);

  pinMode(EMERGENCY_PIN, INPUT);
  pinMode(RESET_PIN, INPUT_PULLUP);
  resetButtonStableHigh = (digitalRead(RESET_PIN) == HIGH);
  resetButtonCandidateHigh = resetButtonStableHigh;
  emergencyLatched = (digitalRead(EMERGENCY_PIN) == HIGH);
  pinMode(EMERGENCY_LED_PIN, OUTPUT);
  digitalWrite(EMERGENCY_LED_PIN, emergencyLatched ? HIGH : LOW);
  if (emergencyLatched) {
    elevatorState = ElevatorState::EMERGENCY;
  }

  pinMode(SPEAKER_PIN, OUTPUT);
  noTone(SPEAKER_PIN);

  for (uint8_t i = 0; i < FLOOR_COUNT; i++) {
    pinMode(FLOOR_SENSOR_PINS[i], INPUT);
  }

  // Configure the six direct NO request buttons (pressed = LOW).
  for (uint8_t i = 0; i < 6; i++) {
    pinMode(BUTTON_PINS[i], INPUT_PULLUP);
    buttonStableHigh[i] = (digitalRead(BUTTON_PINS[i]) == HIGH);
    buttonCandidateHigh[i] = buttonStableHigh[i];
  }

  Wire.begin();
  lcd.init();
  lcd.backlight();
  lcd.setCursor(0, 0);
  lcd.print(F("Smart Elevator"));
  lcd.setCursor(0, 1);
  lcd.print(F("Starting..."));

  Serial.begin(9600);
  Serial.println(F("Smart Elevator: startup complete"));
  Serial.println(emergencyLatched ? F("Emergency: ACTIVE") : F("Emergency: NORMAL"));
  Serial.println(F("Direct buttons: READY"));
  Serial.println(F("Motor output: DISABLED"));

  const unsigned long now = millis();
  for (uint8_t i = 0; i < 6; i++) {
    buttonStateChangeMs[i] = now;
  }
  for (uint8_t i = 0; i < FLOOR_COUNT; i++) {
    floorSensorChangeMs[i] = now;
  }

  positionStartupCheckMs = now;
  resetButtonChangeMs = now;
  lastButtonScanMs = now;
  lastPositionScanMs = now;
  lastSchedulingUpdateMs = now;
  lastAudioUpdateMs = now;
}

void updateSensorTimeout(unsigned long now) {
  if (emergencyLatched || sensorFaultLatched) {
    return;
  }

  const bool moving =
      elevatorState == ElevatorState::MOVING_UP ||
      elevatorState == ElevatorState::MOVING_DOWN;

  if (!moving) {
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

  // Detect a missing floor sensor before issuing another motor command.
  updateSensorTimeout(now);

  // Service a newly reached target before the scheduler selects another one.
  updateElevatorController();

  if (now - lastSchedulingUpdateMs >= SCHEDULING_INTERVAL_MS) {
    lastSchedulingUpdateMs = now;
    updateScheduling();
  }

  updateElevatorController();
  updateDisplay();
  updateAudioManager(now);
}
