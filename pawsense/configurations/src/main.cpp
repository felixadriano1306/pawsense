
#include <ESP32Servo.h>

// =====================================
// PAWSENSE SMART PET CARE STATION
// =====================================

// PIN CONFIGURATION
#define IR_PIN 23
#define TRIG_PIN 22
#define ECHO_PIN 21
#define SERVO_PIN 19
#define FLOAT_PIN 17

Servo feederServo;

// =====================================
// SENSOR CONFIGURATION
// =====================================

// IR sensor polarity
const int BOWL_EMPTY_STATE = HIGH;

// Float switch polarity
const int WATER_LOW_STATE = HIGH;

// Ultrasonic thresholds (cm)
const float FULL_THRESHOLD = 5.0;
const float MODERATE_THRESHOLD = 7.0;
const float LOW_THRESHOLD = 9.0;
const float EMPTY_THRESHOLD = 10.0;

// =====================================
// SERVO CONFIGURATION
// =====================================

// Maximum counterclockwise rotation
const int SERVO_LEFT = 1000;

// Neutral stop
const int SERVO_STOP = 1500;

// Rotate for 2 seconds
const unsigned long DISPENSE_TIME = 2000;

// Testing cooldown: 30 seconds
const unsigned long FEED_COOLDOWN = 30000;

// Sensor reading interval: 1 second
const unsigned long SENSOR_INTERVAL = 1000;

// =====================================
// FEEDING MODE
// =====================================

// false = Manual through future web app
// true  = Automatic sensor-based feeding

bool automaticMode = false;

// Future web application command
bool manualFeedRequested = false;

// =====================================
// SYSTEM VARIABLES
// =====================================

unsigned long lastSensorTime = 0;
unsigned long lastFeedTime = 0;
unsigned long dispenseStartTime = 0;

bool isDispensing = false;
bool hasFed = false;
bool bowlEmpty = false;
bool waterLow = false;
bool bowlArmed = true;

float distance = -1;

int feedingCount = 0;
int emptyReadings = 0;
int fullReadings = 0;

// Float switch filtering
int lastFloatState = -1;
int floatStableReadings = 0;

bool waterReadingValid = false;

String lastFeedingType = "NONE";

// =====================================
// ULTRASONIC SENSOR
// =====================================

float getDistance() {

  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);

  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);

  digitalWrite(TRIG_PIN, LOW);

  unsigned long duration =
      pulseIn(ECHO_PIN, HIGH, 30000);

  // No ultrasonic response
  if (duration == 0) {
    return -1;
  }

  float measuredDistance =
      duration * 0.0343 / 2.0;

  // Invalid measurement
  if (measuredDistance < 2 ||
      measuredDistance > 400) {
    return -1;
  }

  return measuredDistance;
}

// =====================================
// FOOD STORAGE CLASSIFICATION
// =====================================

String getFoodStatus(float dist) {

  if (dist < 0) {
    return "SENSOR ERROR";
  }

  if (dist <= FULL_THRESHOLD) {
    return "FULL";
  }

  else if (dist <= MODERATE_THRESHOLD) {
    return "MODERATE";
  }

  else if (dist <= LOW_THRESHOLD) {
    return "LOW";
  }

  else if (dist < EMPTY_THRESHOLD) {
    return "LOW - NEARLY EMPTY";
  }

  else {
    return "EMPTY";
  }
}

// =====================================
// WATER LEVEL CLASSIFICATION
// =====================================

String getWaterStatus() {

  if (!waterReadingValid) {
    return "CHECKING WATER LEVEL";
  }

  if (waterLow) {
    return "LOW - REFILL WATER";
  }

  return "SUFFICIENT";
}

// =====================================
// READ ALL SENSORS
// =====================================

void readSensors() {

  // IR food bowl sensor
  int irState = digitalRead(IR_PIN);

  bowlEmpty =
      (irState == BOWL_EMPTY_STATE);

  // Ultrasonic food storage
  distance = getDistance();

  // Float switch water level
  int floatState = digitalRead(FLOAT_PIN);

  // Confirm float state for 3 readings
  if (floatState == lastFloatState) {

    if (floatStableReadings < 3) {
      floatStableReadings++;
    }

  } else {

    lastFloatState = floatState;
    floatStableReadings = 1;
  }

  if (floatStableReadings >= 3) {

    waterLow =
        (floatState == WATER_LOW_STATE);

    waterReadingValid = true;
  }

  // ===================================
  // CONFIRM FOOD BOWL STATUS
  // ===================================

  if (bowlEmpty) {

    if (emptyReadings < 3) {
      emptyReadings++;
    }

    fullReadings = 0;

  } else {

    emptyReadings = 0;

    if (fullReadings < 3) {
      fullReadings++;
    }

    // Allow next automatic feeding only
    // after food has been detected
    if (fullReadings >= 3) {
      bowlArmed = true;
    }
  }
}

// =====================================
// CHECK FEEDING COOLDOWN
// =====================================

bool cooldownFinished() {

  if (!hasFed) {
    return true;
  }

  return millis() - lastFeedTime
         >= FEED_COOLDOWN;
}

// =====================================
// START FOOD DISPENSING
// =====================================

void startDispensing(String feedingType) {

  // Prevent overlapping operations
  if (isDispensing) {
    return;
  }

  // Check ultrasonic sensor
  if (distance < 0) {

    Serial.println(
      "BLOCKED: Ultrasonic sensor error."
    );

    return;
  }

  // Check food storage
  if (distance >= EMPTY_THRESHOLD) {

    Serial.println(
      "BLOCKED: Food storage is empty."
    );

    return;
  }

  // Confirm empty food bowl
  if (!bowlEmpty || emptyReadings < 3) {

    Serial.println(
      "BLOCKED: Bowl is not confirmed empty."
    );

    return;
  }

  // Prevent repeated feeding
  if (!bowlArmed) {

    Serial.println(
      "BLOCKED: Check food bowl or mechanism."
    );

    return;
  }

  // Check feeding cooldown
  if (!cooldownFinished()) {

    Serial.println(
      "BLOCKED: Feeding cooldown active."
    );

    return;
  }

  // ===================================
  // ALL FEEDING REQUIREMENTS MET
  // ===================================

  lastFeedingType = feedingType;

  Serial.println("======================");

  Serial.print("Feeding Type: ");
  Serial.println(feedingType);

  Serial.println(
    "All feeding requirements met."
  );

  Serial.println(
    "Turning LEFT at MAXIMUM speed"
  );

  // Rotate servo counterclockwise
  feederServo.writeMicroseconds(SERVO_LEFT);

  dispenseStartTime = millis();

  isDispensing = true;
  bowlArmed = false;

  // Reset bowl confirmation counters
  emptyReadings = 0;
  fullReadings = 0;

  Serial.println("======================");
}

// =====================================
// STOP FOOD DISPENSING
// =====================================

void stopDispensing() {

  // Neutral stop
  feederServo.writeMicroseconds(SERVO_STOP);

  isDispensing = false;
  hasFed = true;

  lastFeedTime = millis();

  feedingCount++;

  Serial.println("======================");
  Serial.println("STOP");
  Serial.println("Dispensing cycle completed.");

  Serial.print("Total Feeding Cycles: ");
  Serial.println(feedingCount);

  Serial.println("======================");
}

// =====================================
// AUTOMATIC AND MANUAL FEEDING LOGIC
// =====================================

void handleFeeding() {

  if (isDispensing) {
    return;
  }

  // AUTOMATIC MODE
  if (automaticMode) {

    manualFeedRequested = false;

    bool foodAvailable =
        distance >= 0 &&
        distance < EMPTY_THRESHOLD;

    if (bowlEmpty &&
        emptyReadings >= 3 &&
        foodAvailable &&
        bowlArmed &&
        cooldownFinished()) {

      startDispensing("AUTOMATIC");
    }
  }

  // MANUAL MODE
  // Future web application control
  else {

    if (manualFeedRequested) {

      // Consume command only once
      manualFeedRequested = false;

      startDispensing("MANUAL - WEB APP");
    }
  }
}

// =====================================
// DISPLAY SENSOR READINGS
// =====================================

void displayStatus() {

  String foodStatus = getFoodStatus(distance);

  Serial.println();
  Serial.println("============================");
  Serial.println("PAWSENSE SYSTEM STATUS");
  Serial.println("============================");

  // FOOD BOWL STATUS
  Serial.print("Food Bowl: ");

  Serial.println(
    bowlEmpty ? "EMPTY" : "FOOD DETECTED"
  );

  Serial.print("IR State: ");
  Serial.println(digitalRead(IR_PIN));

  // FOOD STORAGE DISTANCE
  Serial.print("Storage Distance: ");

  if (distance >= 0) {

    Serial.print(distance, 2);
    Serial.println(" cm");

  } else {

    Serial.println("INVALID READING");
  }

  // FOOD STORAGE STATUS
  Serial.print("Food Storage: ");
  Serial.println(foodStatus);

  // WATER LEVEL STATUS
  Serial.print("Water Level: ");
  Serial.println(getWaterStatus());

  Serial.print("Float Switch State: ");
  Serial.println(digitalRead(FLOAT_PIN));

  // SERVO STATUS
  Serial.print("Servo Status: ");

  Serial.println(
    isDispensing ? "ROTATING LEFT" : "STOPPED"
  );

  // FEEDING MODE
  Serial.print("Feeding Mode: ");

  Serial.println(
    automaticMode ? "AUTOMATIC" : "MANUAL - WEB APP"
  );

  Serial.print("Feeding Count: ");
  Serial.println(feedingCount);

  Serial.print("Last Feeding Type: ");
  Serial.println(lastFeedingType);

  // ===================================
  // SYSTEM NOTIFICATIONS
  // ===================================

  Serial.println("----------------------------");
  Serial.println("NOTIFICATIONS");

  // Empty food bowl
  if (bowlEmpty) {

    Serial.println(
      "ALERT: Food bowl is empty."
    );
  }

  // Food storage warnings
  if (foodStatus == "SENSOR ERROR") {

    Serial.println(
      "ALERT: Check ultrasonic sensor."
    );

  } else if (foodStatus == "EMPTY") {

    Serial.println(
      "ALERT: Refill food storage!"
    );

  } else if (distance > MODERATE_THRESHOLD) {

    Serial.println(
      "WARNING: Food storage is low."
    );
  }

  // Water level warning
  if (waterReadingValid && waterLow) {

    Serial.println(
      "ALERT: Refill water container!"
    );
  }

  // Feeding mechanism warning
  if (!bowlArmed &&
      bowlEmpty &&
      emptyReadings >= 3 &&
      !isDispensing) {

    Serial.println(
      "WARNING: Check dispensing mechanism."
    );
  }

  // Feeding cooldown
  if (!cooldownFinished()) {

    unsigned long elapsed =
        millis() - lastFeedTime;

    unsigned long remaining =
        elapsed < FEED_COOLDOWN
        ? (FEED_COOLDOWN - elapsed + 999) / 1000
        : 0;

    Serial.print("Feeding Cooldown: ");
    Serial.print(remaining);
    Serial.println(" seconds");
  }

  if (!automaticMode) {

    Serial.println(
      "Waiting for web application command."
    );
  }

  Serial.println("============================");
}

// =====================================
// SETUP
// =====================================

void setup() {

  Serial.begin(115200);

  // Sensor pin configuration
  pinMode(IR_PIN, INPUT);
  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  // Float switch internal pull-up
  pinMode(FLOAT_PIN, INPUT_PULLUP);

  digitalWrite(TRIG_PIN, LOW);

  // Initialize continuous rotation servo
  feederServo.setPeriodHertz(50);

  feederServo.attach(
    SERVO_PIN, 1000, 2000
  );

  // Stop servo during startup
  feederServo.writeMicroseconds(SERVO_STOP);

  delay(1000);

  Serial.println("============================");
  Serial.println("PAWSENSE SMART CARE STATION");
  Serial.println("============================");

  Serial.println("System initialized!");
  Serial.println("IR Sensor: GPIO 23");
  Serial.println("Ultrasonic TRIG: GPIO 22");
  Serial.println("Ultrasonic ECHO: GPIO 21");
  Serial.println("Servo Motor: GPIO 19");
  Serial.println("Float Switch: GPIO 17");

  Serial.println("Water Monitoring: ENABLED");

  Serial.println("============================");
}

// =====================================
// MAIN LOOP
// =====================================

void loop() {

  unsigned long currentTime = millis();

  // Stop servo after 2 seconds
  if (isDispensing) {

    if (currentTime - dispenseStartTime
        >= DISPENSE_TIME) {

      stopDispensing();
    }

    // Avoid blocking sensor reads while
    // the servo is actively rotating
    return;
  }

  // Read sensors every second
  if (currentTime - lastSensorTime
      >= SENSOR_INTERVAL) {

    lastSensorTime = currentTime;

    // Read sensors
    readSensors();

    // Display current conditions
    displayStatus();

    // Process automatic/manual feeding
    handleFeeding();
  }
}
