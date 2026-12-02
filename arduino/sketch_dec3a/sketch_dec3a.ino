
#include <WiFi.h>
#include <WebServer.h>
#include <ESP32Servo.h>

// =====================================
// PAWSENSE SMART PET CARE STATION
// WITH AUTOMATIC FEEDING RETRY
// =====================================

// PIN CONFIGURATION

#define IR_PIN 23
#define TRIG_PIN 22
#define ECHO_PIN 21
#define SERVO_PIN 19
#define FLOAT_PIN 17

Servo feederServo;
WebServer server(80);

// =====================================
// WIFI AND API CONFIGURATION
// =====================================

const char* ssid = "Bense";
const char* password = "PLDTbro1821";

const char* apiUser = "pawsense";
const char* apiPassword = "STEAMpass";

// =====================================
// SENSOR CONFIGURATION
// =====================================

// IR sensor polarity
const int BOWL_EMPTY_STATE = HIGH;

// Float switch polarity
const int WATER_LOW_STATE = HIGH;

// Ultrasonic thresholds in centimeters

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

// Wait for food to settle
const unsigned long SETTLE_TIME = 1500;

// Sensor reading interval
const unsigned long SENSOR_INTERVAL = 1000;

// Maximum automatic dispensing attempts
const int MAX_FEED_ATTEMPTS = 3;

// =====================================
// SYSTEM VARIABLES
// =====================================

bool automaticMode = false;
bool manualFeedRequested = false;

bool isDispensing = false;
bool waitingForFood = false;
bool currentCycleAutomatic = false;

bool bowlEmpty = false;
bool waterLow = false;
bool waterReadingValid = false;
bool wifiReported = false;

bool feedingFault = false;

float distance = -1;

int feedingCount = 0;
int feedAttempts = 0;

int emptyReadings = 0;
int fullReadings = 0;

// Float switch filtering

int lastFloatState = -1;
int floatStableReadings = 0;

// System timers

unsigned long lastSensorTime = 0;
unsigned long dispenseStartTime = 0;
unsigned long settleStartTime = 0;
unsigned long lastWiFiAttempt = 0;

// System messages

String lastFeedingType = "NONE";
String lastFeedResult = "NONE";
String feedingMessage = "System initialized";
String feedingAlert = "";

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

  // Invalid ultrasonic reading

  if (duration == 0) {
    return -1;
  }

  float measuredDistance =
      duration * 0.0343 / 2.0;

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

  } else if (dist <= FULL_THRESHOLD) {

    return "FULL";

  } else if (dist <= MODERATE_THRESHOLD) {

    return "MODERATE";

  } else if (dist <= LOW_THRESHOLD) {

    return "LOW";

  } else if (dist < EMPTY_THRESHOLD) {

    return "NEARLY EMPTY";

  } else {

    return "EMPTY";
  }
}

// =====================================
// CHECK FOOD AVAILABILITY
// =====================================

bool foodAvailable() {

  return distance >= 2 &&
         distance < EMPTY_THRESHOLD;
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
// RESET FEEDING FAULT
// =====================================

void resetFeedingFault() {

  feedAttempts = 0;
  feedingFault = false;
  feedingAlert = "";
}

// =====================================
// READ ALL SENSORS
// =====================================

void readSensors() {

  // IR FOOD BOWL SENSOR

  int irState = digitalRead(IR_PIN);

  bowlEmpty =
      (irState == BOWL_EMPTY_STATE);

  // ULTRASONIC FOOD STORAGE SENSOR

  distance = getDistance();

  // FLOAT SWITCH WATER SENSOR

  int floatState = digitalRead(FLOAT_PIN);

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

    // Food detected for 3 readings.
    // Clear fault after the problem is resolved.

    if (fullReadings >= 3 &&
        !waitingForFood &&
        !isDispensing) {

      if (feedingFault) {

        Serial.println(
          "Feeding fault cleared. Food detected."
        );

        feedingMessage =
            "Food detected. Feeding fault cleared.";
      }

      resetFeedingFault();
    }
  }
}

// =====================================
// CHECK MANUAL FEEDING CONDITIONS
// =====================================

String manualFeedCheck() {

  if (isDispensing) {

    return "Servo is busy";
  }

  if (waitingForFood) {

    return "Checking previous dispensing attempt";
  }

  if (distance < 0) {

    return "Ultrasonic sensor error";
  }

  if (!foodAvailable()) {

    return "Food storage is empty";
  }

  // Manual feeding does not require
  // an empty food bowl.

  return "READY";
}

// =====================================
// CHECK AUTOMATIC FEEDING CONDITIONS
// =====================================

String automaticFeedCheck() {

  String condition = manualFeedCheck();

  if (condition != "READY") {

    return condition;
  }

  if (feedingFault) {

    return "Feeding fault detected. Check dispenser";
  }

  if (feedAttempts >= MAX_FEED_ATTEMPTS) {

    return "Maximum feeding attempts reached";
  }

  if (!bowlEmpty ||
      emptyReadings < 3 ||
      digitalRead(IR_PIN) != BOWL_EMPTY_STATE) {

    return "Food bowl is not confirmed empty";
  }

  return "READY";
}

// =====================================
// GENERATE FEEDING FAILURE ALERT
// =====================================

void triggerFeedingFault(String message) {

  feedingFault = true;

  automaticMode = false;
  manualFeedRequested = false;
  waitingForFood = false;

  feederServo.writeMicroseconds(SERVO_STOP);

  isDispensing = false;

  feedingAlert = message;
  feedingMessage = message;

  lastFeedResult = "FAILED";

  Serial.println("============================");
  Serial.println("CRITICAL FEEDING ALERT");
  Serial.println(feedingAlert);

  Serial.print("Total automatic attempts: ");
  Serial.println(feedAttempts);

  Serial.println("Automatic feeding disabled.");
  Serial.println("Check dispensing mechanism.");
  Serial.println("============================");
}

// =====================================
// START DISPENSING
// =====================================

bool startDispensing(bool automaticRequest) {

  if (isDispensing || waitingForFood) {

    return false;
  }

  if (WiFi.status() != WL_CONNECTED) {

    return false;
  }

  // Get a fresh ultrasonic reading

  distance = getDistance();

  String condition;

  if (automaticRequest) {

    condition = automaticFeedCheck();

  } else {

    condition = manualFeedCheck();
  }

  if (condition != "READY") {

    feedingMessage = condition;
    lastFeedResult = "BLOCKED";

    Serial.print("Feeding blocked: ");
    Serial.println(condition);

    return false;
  }

  // ===================================
  // FEEDING TYPE
  // ===================================

  currentCycleAutomatic = automaticRequest;

  if (automaticRequest) {

    feedAttempts++;

    lastFeedingType = "AUTOMATIC";

    feedingMessage =
        "Automatic feeding attempt " +
        String(feedAttempts) +
        " of " +
        String(MAX_FEED_ATTEMPTS);

  } else {

    lastFeedingType = "MANUAL - WEB APP";

    feedingMessage = "Manual food dispensing";
  }

  lastFeedResult = "IN_PROGRESS";

  // Reset bowl confirmation counters

  emptyReadings = 0;
  fullReadings = 0;

  // Start servo

  dispenseStartTime = millis();

  isDispensing = true;

  feederServo.writeMicroseconds(SERVO_LEFT);

  Serial.println("============================");

  Serial.print("Feeding Type: ");
  Serial.println(lastFeedingType);

  if (automaticRequest) {

    Serial.print("Feeding attempt: ");
    Serial.print(feedAttempts);
    Serial.print("/");
    Serial.println(MAX_FEED_ATTEMPTS);
  }

  Serial.println("Turning LEFT at MAXIMUM speed");
  Serial.println("============================");

  return true;
}

// =====================================
// STOP DISPENSING
// =====================================

void stopDispensing() {

  feederServo.writeMicroseconds(SERVO_STOP);

  isDispensing = false;

  feedingCount++;

  lastFeedResult = "COMPLETED";

  Serial.println("============================");
  Serial.println("STOP");
  Serial.println("Dispensing cycle completed.");

  Serial.print("Total dispensing cycles: ");
  Serial.println(feedingCount);

  // Automatic mode must check the bowl
  // after each dispensing attempt.

  if (currentCycleAutomatic) {

    waitingForFood = true;

    settleStartTime = millis();

    emptyReadings = 0;
    fullReadings = 0;

    feedingMessage =
        "Checking food bowl after attempt " +
        String(feedAttempts);

    Serial.println("Waiting for food to settle...");

  } else {

    // Manual dispensing is one portion only.

    waitingForFood = false;

    feedingMessage =
        "Manual dispensing cycle completed.";
  }

  Serial.println("============================");
}

// =====================================
// CHECK FOOD BOWL AFTER DISPENSING
// =====================================

void checkAfterDispensing() {

  if (!waitingForFood) {

    return;
  }

  // Wait for the food to settle

  if (millis() - settleStartTime < SETTLE_TIME) {

    return;
  }

  // Wait for 3 stable IR readings
  // taken after the settling period.

  if (emptyReadings < 3 && fullReadings < 3) {

    return;
  }

  // ===================================
  // FOOD SUCCESSFULLY DETECTED
  // ===================================

  if (!bowlEmpty && fullReadings >= 3) {

    Serial.println("============================");
    Serial.println("FEEDING SUCCESSFUL");
    Serial.println("Food detected in the bowl.");

    Serial.print("Attempts required: ");
    Serial.println(feedAttempts);

    Serial.println("============================");

    waitingForFood = false;

    resetFeedingFault();

    lastFeedResult = "SUCCESS";

    feedingMessage =
        "Food successfully detected in bowl.";

    return;
  }

  // ===================================
  // FOOD BOWL STILL EMPTY
  // ===================================

  if (bowlEmpty && emptyReadings >= 3) {

    waitingForFood = false;

    Serial.println("Food bowl is still empty.");

    // Maximum of three attempts reached

    if (feedAttempts >= MAX_FEED_ATTEMPTS) {

      triggerFeedingFault(
        "Feeding failed after 3 attempts. "
        "Check dispenser or IR sensor."
      );

      return;
    }

    // Check food storage before retry

    distance = getDistance();

    if (distance < 0) {

      triggerFeedingFault(
        "Feeding stopped: Ultrasonic sensor error."
      );

      return;
    }

    if (!foodAvailable()) {

      triggerFeedingFault(
        "Feeding stopped: Refill food storage."
      );

      return;
    }

    // Retry automatically

    if (automaticMode &&
        WiFi.status() == WL_CONNECTED) {

      feedingMessage =
          "Food bowl still empty. Retrying feeding.";

      Serial.print("Starting next attempt: ");
      Serial.println(feedAttempts + 1);

      // handleFeeding() will start
      // the next dispensing cycle.
    }
  }
}

// =====================================
// HANDLE AUTOMATIC AND MANUAL FEEDING
// =====================================

void handleFeeding() {

  if (isDispensing || waitingForFood) {

    return;
  }

  if (WiFi.status() != WL_CONNECTED) {

    return;
  }

  // ===================================
  // MANUAL FEEDING
  // ===================================

  if (manualFeedRequested) {

    manualFeedRequested = false;

    automaticMode = false;

    startDispensing(false);

    return;
  }

  // ===================================
  // AUTOMATIC FEEDING
  // ===================================

  if (automaticMode && !feedingFault) {

    if (feedAttempts > 0 && !foodAvailable()) {

      triggerFeedingFault(
        distance < 0
          ? "Feeding stopped: Ultrasonic sensor error."
          : "Feeding stopped: Refill food storage."
      );

      return;
    }

    if (automaticFeedCheck() == "READY") {

      startDispensing(true);
    }
  }
}

// =====================================
// SERIAL MONITOR DISPLAY
// =====================================

void displayStatus() {

  String foodStatus = getFoodStatus(distance);

  Serial.println();
  Serial.println("============================");
  Serial.println("PAWSENSE SYSTEM STATUS");
  Serial.println("============================");

  // WIFI CONNECTION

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

  // FOOD BOWL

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

  // FOOD STORAGE LEVEL

  Serial.print("Food Storage: ");
  Serial.println(foodStatus);

  // WATER LEVEL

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
    automaticMode
      ? "AUTOMATIC"
      : "MANUAL - WEB APP"
  );

  // FEEDING COUNT

  Serial.print("Feeding Count: ");
  Serial.println(feedingCount);

  // AUTOMATIC FEEDING ATTEMPTS

  Serial.print("Automatic Attempts: ");
  Serial.print(feedAttempts);
  Serial.print("/");
  Serial.println(MAX_FEED_ATTEMPTS);

  Serial.print("Last Feeding Type: ");
  Serial.println(lastFeedingType);

  Serial.print("Last Feeding Result: ");
  Serial.println(lastFeedResult);

  Serial.print("Feeding Fault: ");

  Serial.println(
    feedingFault ? "DETECTED" : "NONE"
  );

  Serial.println("Feeding Cooldown: DISABLED");

  // ===================================
  // NOTIFICATIONS
  // ===================================

  Serial.println("----------------------------");
  Serial.println("NOTIFICATIONS");

  if (feedingFault) {

    Serial.print("CRITICAL ALERT: ");
    Serial.println(feedingAlert);
  }

  if (bowlEmpty) {

    Serial.println(
      "ALERT: Food bowl is empty."
    );

  } else {

    Serial.println(
      "Food is available in the bowl."
    );
  }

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

  if (waterReadingValid && waterLow) {

    Serial.println(
      "ALERT: Refill water container!"
    );
  }

  if (waitingForFood) {

    Serial.println(
      "Checking food bowl after dispensing..."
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
// API AUTHENTICATION
// =====================================

bool authorized() {

  if (server.authenticate(apiUser, apiPassword)) {

    return true;
  }

  server.requestAuthentication();

  return false;
}

// =====================================
// JSON RESPONSE
// =====================================

void reply(int code, bool ok, String message) {

  server.sendHeader(
    "Cache-Control",
    "no-store"
  );

  String json = "{\"success\":";

  json += ok ? "true" : "false";

  json += ",\"message\":\"";
  json += message;
  json += "\"}";

  server.send(
    code,
    "application/json",
    json
  );
}

// =====================================
// API: LIVE SENSOR STATUS
// =====================================

void statusAPI() {

  if (!authorized()) {

    return;
  }

  String json =
      "{\"device\":\"PawSense\",\"online\":true";

  // FOOD BOWL

  json += String(",\"bowl_status\":\"") +
          (bowlEmpty ? "EMPTY" : "HAS FOOD") +
          "\"";

  json += String(",\"bowl_empty\":") +
          (bowlEmpty ? "true" : "false");

  // FOOD STORAGE DISTANCE

  json += String(",\"food_distance\":") +
          (distance < 0
            ? String("null")
            : String(distance, 2));

  // FOOD STORAGE STATUS

  json += ",\"food_status\":\"";
  json += getFoodStatus(distance);
  json += "\"";

  // WATER LEVEL STATUS

  json += ",\"water_status\":\"";
  json += getWaterStatus();
  json += "\"";

  json += ",\"float_state\":";
  json += String(digitalRead(FLOAT_PIN));

  // SERVO STATUS

  json += String(",\"servo_status\":\"") +
          (isDispensing
            ? "DISPENSING"
            : "STOPPED") +
          "\"";

  // FEEDING MODE

  json += String(",\"feeding_mode\":\"") +
          (automaticMode
            ? "AUTOMATIC"
            : "MANUAL") +
          "\"";

  json += String(",\"automatic_mode\":") +
          (automaticMode ? "true" : "false");

  // FEEDING COUNT

  json += ",\"feeding_count\":";
  json += String(feedingCount);

  // AUTOMATIC FEEDING ATTEMPTS

  json += ",\"feed_attempts\":";
  json += String(feedAttempts);

  json += ",\"max_feed_attempts\":";
  json += String(MAX_FEED_ATTEMPTS);

  // FEEDING FAULT STATUS

  json += String(",\"feeding_fault\":") +
          (feedingFault ? "true" : "false");

  json += ",\"feeding_alert\":\"";
  json += feedingAlert;
  json += "\"";

  // FOOD SETTLING STATUS

  json += String(",\"waiting_for_food\":") +
          (waitingForFood ? "true" : "false");

  // LAST FEEDING TYPE

  json += ",\"last_feeding_type\":\"";
  json += lastFeedingType;
  json += "\"";

  // LAST FEEDING RESULT

  json += ",\"last_feed_result\":\"";
  json += lastFeedResult;
  json += "\"";

  // NO COOLDOWN
  // Retained for web app compatibility

  json += ",\"cooldown_remaining\":0";

  // MANUAL FEEDING AVAILABILITY

  json += String(",\"can_feed\":") +
          (manualFeedCheck() == "READY"
            ? "true"
            : "false");

  // SYSTEM MESSAGE

  json += ",\"message\":\"";
  json += feedingMessage;
  json += "\"";

  json += "}";

  server.sendHeader(
    "Cache-Control",
    "no-store"
  );

  server.send(
    200,
    "application/json",
    json
  );
}

// =====================================
// WEB APPLICATION API
// =====================================

void setupAPI() {

  // ROOT ENDPOINT

  server.on("/", HTTP_GET, []() {

    if (authorized()) {

      server.send(
        200,
        "text/plain",
        "PawSense API running"
      );
    }
  });

  // SENSOR STATUS ENDPOINT

  server.on(
    "/api/status",
    HTTP_GET,
    statusAPI
  );

  // ===================================
  // MANUAL FOOD DISPENSING
  // ===================================

  server.on("/api/feed", HTTP_POST, []() {

    if (!authorized()) {

      return;
    }

    if (manualFeedRequested) {

      reply(
        409,
        false,
        "Command already pending"
      );

      return;
    }

    distance = getDistance();

    String condition = manualFeedCheck();

    if (condition != "READY") {

      reply(
        409,
        false,
        condition
      );

      return;
    }

    // Switch to manual mode automatically

    automaticMode = false;

    manualFeedRequested = true;

    reply(
      202,
      true,
      "Manual feeding request accepted"
    );
  });

  // ===================================
  // CHANGE FEEDING MODE
  // ===================================

  
server.on("/api/mode", HTTP_POST, []() {

  if (!authorized()) {
    return;
  }

  String mode = server.arg("mode");

  mode.toLowerCase();

  if (mode != "automatic" &&
      mode != "manual") {

    reply(400, false, "Invalid feeding mode");
    return;
  }

  if (isDispensing || waitingForFood) {

    reply(409, false, "Wait for current feeding cycle");
    return;
  }

  manualFeedRequested = false;

  if (mode == "automatic") {

    // Reset fault after owner inspection
    if (feedingFault) {

      resetFeedingFault();

      Serial.println("Feeding fault reset by owner.");
    }

    automaticMode = true;

    emptyReadings = 0;
    fullReadings = 0;

    feedingMessage = "Automatic feeding enabled";

    Serial.println("MODE CHANGED: AUTOMATIC");

  } else {

    automaticMode = false;

    feedingMessage = "Manual feeding enabled";

    Serial.println("MODE CHANGED: MANUAL");
  }

  reply(200, true, feedingMessage);
});


  // ===================================
  // DISABLE AUTOMATIC FEEDING
  // ===================================

  server.on("/api/stop", HTTP_POST, []() {

    if (!authorized()) {

      return;
    }

    automaticMode = false;

    manualFeedRequested = false;

    waitingForFood = false;

    feederServo.writeMicroseconds(SERVO_STOP);

    isDispensing = false;

    feedingMessage =
        "Automatic feeding disabled";

    reply(
      200,
      true,
      "Automatic feeding disabled; servo stopped"
    );
  });

  // ===================================
  // INVALID ENDPOINT
  // ===================================

  server.onNotFound([]() {

    reply(
      404,
      false,
      "API endpoint not found"
    );
  });

  server.begin();

  Serial.println("PawSense API started.");
}

// =====================================
// WIFI CONNECTION
// =====================================

void maintainWiFi() {

  if (WiFi.status() == WL_CONNECTED) {

    if (!wifiReported) {

      wifiReported = true;

      Serial.println("============================");

      Serial.println("WiFi Connected!");

      Serial.print("ESP32 IP Address: ");
      Serial.println(WiFi.localIP());

      Serial.print("Status URL: http://");
      Serial.print(WiFi.localIP());
      Serial.println("/api/status");

      Serial.println("============================");
    }

  } else {

    wifiReported = false;

    // Disable automatic feeding
    // when disconnected.

    automaticMode = false;

    manualFeedRequested = false;

    // Attempt reconnect every 15 seconds

    if (millis() - lastWiFiAttempt >= 15000) {

      lastWiFiAttempt = millis();

      Serial.println(
        "Reconnecting to WiFi..."
      );

      WiFi.reconnect();
    }
  }
}

// =====================================
// SETUP
// =====================================

void setup() {

  Serial.begin(115200);

  // SENSOR PIN CONFIGURATION

  pinMode(IR_PIN, INPUT);

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);

  pinMode(FLOAT_PIN, INPUT_PULLUP);

  digitalWrite(TRIG_PIN, LOW);

  // SERVO INITIALIZATION

  feederServo.setPeriodHertz(50);

  feederServo.attach(
    SERVO_PIN,
    1000,
    2000
  );

  // Keep servo stopped during startup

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

  Serial.println("Feeding Cooldown: DISABLED");

  Serial.println("Automatic Retry: ENABLED");

  Serial.println("Maximum Feeding Attempts: 3");

  Serial.println("Default Feeding Mode: MANUAL");

  // CONNECT TO WIFI

  WiFi.mode(WIFI_STA);

  WiFi.setAutoReconnect(true);

  WiFi.begin(ssid, password);

  lastWiFiAttempt = millis();

  Serial.println("Connecting to WiFi...");

  // START API SERVER

  setupAPI();

  Serial.println("============================");
}

// =====================================
// MAIN LOOP
// =====================================

void loop() {

  unsigned long currentTime = millis();

  // ===================================
  // SERVO ROTATION CONTROL
  // ===================================

  if (isDispensing) {

    if (currentTime - dispenseStartTime
        >= DISPENSE_TIME) {

      stopDispensing();
    }

    // Avoid blocking network or sensor reads
    // during the two-second motor rotation.

    return;
  }

  // ===================================
  // WIFI CONNECTION
  // ===================================

  maintainWiFi();

  // ===================================
  // SENSOR MONITORING
  // ===================================

  if (currentTime - lastSensorTime
      >= SENSOR_INTERVAL) {

    lastSensorTime = currentTime;

    readSensors();

    // Ignore bowl confirmation readings
    // until the food has settled.

    if (waitingForFood &&
        millis() - settleStartTime < SETTLE_TIME) {

      emptyReadings = 0;
      fullReadings = 0;
    }

    displayStatus();
  }

  // ===================================
  // WEB APPLICATION COMMANDS
  // ===================================

  if (WiFi.status() == WL_CONNECTED) {

    server.handleClient();
  }

  // ===================================
  // CHECK PREVIOUS DISPENSING ATTEMPT
  // ===================================

  checkAfterDispensing();

  // ===================================
  // AUTOMATIC OR MANUAL FEEDING
  // ===================================

  handleFeeding();
}
