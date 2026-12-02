#include <WiFi.h>
#include <WebServer.h>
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
WebServer server(80);
const char* ssid = "Bense";
const char* password = "PLDTbro1821";
const char* apiUser = "pawsense";
const char* apiPassword = "STEAMpass";
bool wifiReported = false;
String lastFeedResult = "NONE";
String feedingMessage = "System initialized";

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
unsigned long dispenseStartTime = 0;

bool isDispensing = false;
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
    return "NEARLY EMPTY";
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
    return "CHECKING";
  }

  if (waterLow) {
    return "LOW";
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
// START FOOD DISPENSING
// =====================================

void startDispensing(String feedingType) {
  bool manual = feedingType == "MANUAL - WEB APP";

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
  if (!manual && (!bowlEmpty || emptyReadings < 3)) {

    Serial.println(
      "BLOCKED: Bowl is not confirmed empty."
    );

    return;
  }

  // Prevent repeated feeding
  if (!manual && !bowlArmed) {

    Serial.println(
      "BLOCKED: Check food bowl or mechanism."
    );

    return;
  }

  // ===================================
  // ALL FEEDING REQUIREMENTS MET
  // ===================================

  lastFeedingType = feedingType;
  lastFeedResult = "IN_PROGRESS";
  feedingMessage = "Dispensing food";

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

  feedingCount++;
  lastFeedResult = "COMPLETED";
  feedingMessage = "Dispensing cycle completed";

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
  if (automaticMode && WiFi.status() == WL_CONNECTED) {

    manualFeedRequested = false;

    bool foodAvailable =
        distance >= 0 &&
        distance < EMPTY_THRESHOLD;

    if (bowlEmpty &&
        emptyReadings >= 3 &&
        foodAvailable &&
        bowlArmed) {

      distance = getDistance();
      if (digitalRead(IR_PIN) == BOWL_EMPTY_STATE) {
        startDispensing("AUTOMATIC");
      }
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

  // Show Wi-Fi connection and IP with every sensor report
  Serial.println("----------------------------");
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println("WiFi Status: CONNECTED");
    Serial.print("ESP32 IP Address: ");
    Serial.println(WiFi.localIP());
    Serial.print("Status URL: http://");
    Serial.print(WiFi.localIP());
    Serial.println("/api/status");
  } else {
    Serial.println("WiFi Status: DISCONNECTED");
    Serial.print("WiFi Status Code: ");
    Serial.println((int)WiFi.status());
  }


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


// Web application API
String feedCheck(bool manual) {
  if (isDispensing) return "Servo is busy";
  if (distance < 0) return "Ultrasonic sensor error";
  if (distance >= EMPTY_THRESHOLD) return "Food storage is empty";
  if (!manual && (!bowlEmpty || emptyReadings < 3 || digitalRead(IR_PIN) != BOWL_EMPTY_STATE))
    return "Food bowl is not confirmed empty";
  if (!manual && !bowlArmed) return "Check previous dispensing cycle";
  return "READY";
}

bool authorized() {
  if (server.authenticate(apiUser, apiPassword)) return true;
  server.requestAuthentication();
  return false;
}

void reply(int code, bool ok, String message) {
  server.sendHeader("Cache-Control", "no-store");
  String json = "{\"success\":";
  json += ok ? "true" : "false";
  json += ",\"message\":\"" + message + "\"}";
  server.send(code, "application/json", json);
}

void statusAPI() {
  if (!authorized()) return;
  String json = "{\"device\":\"PawSense\",\"online\":true";
  json += String(",\"bowl_status\":\"") + (bowlEmpty ? "EMPTY" : "HAS FOOD") + "\"";
  json += String(",\"bowl_empty\":") + (bowlEmpty ? "true" : "false");
  json += String(",\"food_distance\":") + (distance < 0 ? String("null") : String(distance, 2));
  json += ",\"food_status\":\"" + getFoodStatus(distance) + "\"";
  json += ",\"water_status\":\"" + getWaterStatus() + "\"";
  json += ",\"float_state\":" + String(digitalRead(FLOAT_PIN));
  json += String(",\"servo_status\":\"") + (isDispensing ? "DISPENSING" : "STOPPED") + "\"";
  json += String(",\"feeding_mode\":\"") + (automaticMode ? "AUTOMATIC" : "MANUAL") + "\"";
  json += String(",\"automatic_mode\":") + (automaticMode ? "true" : "false");
  json += ",\"feeding_count\":" + String(feedingCount);
  json += ",\"last_feeding_type\":\"" + lastFeedingType + "\"";
  json += ",\"last_feed_result\":\"" + lastFeedResult + "\"";
  json += ",\"cooldown_remaining\":" + String(0);
  json += String(",\"can_feed\":") + (feedCheck(true) == "READY" ? "true" : "false");
  json += ",\"feed_reason\":\"" + feedCheck(true) + "\"";
  json += ",\"message\":\"" + feedingMessage + "\"}";
  server.sendHeader("Cache-Control", "no-store");
  server.send(200, "application/json", json);
}

void setupAPI() {
  server.on("/", HTTP_GET, [](){ if (authorized()) server.send(200, "text/plain", "PawSense API running"); });
  server.on("/api/status", HTTP_GET, statusAPI);
  server.on("/api/feed", HTTP_POST, [](){
    if (!authorized()) return;
    
    distance = getDistance();
    String condition = feedCheck(true);
    if (condition != "READY" || manualFeedRequested) {
      reply(409, false, manualFeedRequested ? String("Command already pending") : condition); return;
    }
    automaticMode = false;
    manualFeedRequested = true;
    reply(202, true, "Manual feeding request accepted; automatic mode disabled");
  });
  server.on("/api/mode", HTTP_POST, [](){
    if (!authorized()) return;
    String mode = server.arg("mode");
    if (mode != "automatic" && mode != "manual") { reply(400, false, "Invalid mode"); return; }
    automaticMode = mode == "automatic";
    manualFeedRequested = false;
    reply(200, true, automaticMode ? "Automatic feeding enabled" : "Manual feeding enabled");
  });
  server.on("/api/stop", HTTP_POST, [](){
    if (!authorized()) return;
    automaticMode = false;
    manualFeedRequested = false;
    feederServo.writeMicroseconds(SERVO_STOP);
    reply(200, true, "Automatic feeding disabled; servo stopped");
  });
  server.begin();
}

void maintainWiFi() {
  if (WiFi.status() == WL_CONNECTED) {
    if (!wifiReported) {
      wifiReported = true;
      Serial.print("ESP32 IP Address: "); Serial.println(WiFi.localIP());
      Serial.print("Status URL: http://"); Serial.print(WiFi.localIP()); Serial.println("/api/status");
    }
  } else {
    wifiReported = false;
    automaticMode = false;
    manualFeedRequested = false;
  }
}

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
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(ssid, password);
  Serial.println("Connecting to WiFi...");
  setupAPI();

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

  maintainWiFi();

  // Read sensors every second
  if (currentTime - lastSensorTime
      >= SENSOR_INTERVAL) {

    lastSensorTime = currentTime;

    // Read sensors
    readSensors();

    // Display current conditions
    displayStatus();

  }
  if (WiFi.status() == WL_CONNECTED) {
    server.handleClient();
    if (manualFeedRequested) {
      distance = getDistance();
      String condition = feedCheck(true);
      if (condition != "READY") {
        manualFeedRequested = false;
        lastFeedResult = "BLOCKED";
        feedingMessage = condition;
      }
    }
    handleFeeding();
  }
}

