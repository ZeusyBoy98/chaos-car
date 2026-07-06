#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include <WiFiClientSecure.h>
#include <ArduinoJson.h>
#include <ESP32Servo.h>

// ---------------------------------------------------------------------------
// Configuration — edit these before flashing
// ---------------------------------------------------------------------------

#ifndef WIFI_SSID
#define WIFI_SSID "VankeYunCheng"
#endif

#ifndef WIFI_PASSWORD
#define WIFI_PASSWORD "SJGS6666"
#endif

// Base URL including /api suffix, e.g. "http://192.168.1.10:8080/api"
#ifndef API_BASE_URL
#define API_BASE_URL "https://zeusyboy.com/chaos-car/App/api/"
#endif

// Set to 1 when API_BASE_URL uses https://
#ifndef API_USE_HTTPS
#define API_USE_HTTPS 0
#endif

// DRV8833 motor inputs (one channel per motor: IN1 + IN2)
static const uint8_t LEFT_MOTOR_IN1 = 2; // D0
static const uint8_t LEFT_MOTOR_IN2 = 3; // D1
static const uint8_t RIGHT_MOTOR_IN1 = 4; // D2
static const uint8_t RIGHT_MOTOR_IN2 = 5; // D3

static const uint8_t HAMMER_SERVO_PIN = 6; // D4

static const uint32_t PWM_FREQUENCY_HZ = 20000;
static const uint8_t PWM_RESOLUTION_BITS = 8;
static const uint8_t MAX_COMMAND = 10;

static const uint32_t POLL_INTERVAL_MS = 100;
static const uint32_t HTTP_TIMEOUT_MS = 2500;
static const uint32_t API_STALE_TIMEOUT_MS = 2000;

static const uint16_t FIRE_RISE_MS = 250;
static const uint16_t FIRE_HOLD_MS = 150;
static const uint16_t FIRE_RETURN_MS = 250;

static const uint8_t HAMMER_REST_ANGLE = 0;
static const uint8_t HAMMER_STRIKE_ANGLE = 90;

// ---------------------------------------------------------------------------
// Globals
// ---------------------------------------------------------------------------

Servo hammerServo;

WiFiClient wifiClient;
#if API_USE_HTTPS
WiFiClientSecure secureClient;
#endif

int lastSeenVersion = -1;
int lastFireHandledVersion = -1;
unsigned long lastSuccessfulPollMs = 0;

// ---------------------------------------------------------------------------
// Motor control (DRV8833)
// ---------------------------------------------------------------------------

static uint8_t speedToPwm(int speed) {
  speed = constrain(speed, -MAX_COMMAND, MAX_COMMAND);
  return static_cast<uint8_t>((abs(speed) * 255) / MAX_COMMAND);
}

static void writeMotorPin(uint8_t pin, uint8_t pwmValue) {
  if (pwmValue == 0) {
    ledcWrite(pin, 0);
    return;
  }
  ledcWrite(pin, pwmValue);
}

static void setMotor(uint8_t in1, uint8_t in2, int speed) {
  const uint8_t pwm = speedToPwm(speed);

  if (speed > 0) {
    writeMotorPin(in1, pwm);
    writeMotorPin(in2, 0);
  } else if (speed < 0) {
    writeMotorPin(in1, 0);
    writeMotorPin(in2, pwm);
  } else {
    writeMotorPin(in1, 0);
    writeMotorPin(in2, 0);
  }
}

static void stopMotors() {
  setMotor(LEFT_MOTOR_IN1, LEFT_MOTOR_IN2, 0);
  setMotor(RIGHT_MOTOR_IN1, RIGHT_MOTOR_IN2, 0);
}

static void initMotors() {
  const uint8_t motorPins[] = {
      LEFT_MOTOR_IN1, LEFT_MOTOR_IN2, RIGHT_MOTOR_IN1, RIGHT_MOTOR_IN2};

  for (uint8_t pin : motorPins) {
    ledcAttach(pin, PWM_FREQUENCY_HZ, PWM_RESOLUTION_BITS);
    ledcWrite(pin, 0);
  }
}

static void applyDriveCommand(int pitch, int yaw) {
  pitch = constrain(pitch, -MAX_COMMAND, MAX_COMMAND);
  yaw = constrain(yaw, -MAX_COMMAND, MAX_COMMAND);

  int left = constrain(pitch + yaw, -MAX_COMMAND, MAX_COMMAND);
  int right = constrain(pitch - yaw, -MAX_COMMAND, MAX_COMMAND);

  setMotor(LEFT_MOTOR_IN1, LEFT_MOTOR_IN2, left);
  setMotor(RIGHT_MOTOR_IN1, RIGHT_MOTOR_IN2, right);
}

// ---------------------------------------------------------------------------
// Hammer servo
// ---------------------------------------------------------------------------

static void initHammerServo() {
  hammerServo.setPeriodHertz(50);
  hammerServo.attach(HAMMER_SERVO_PIN, 500, 2400);
  hammerServo.write(HAMMER_REST_ANGLE);
}

static void strikeHammer() {
  stopMotors();

  hammerServo.write(HAMMER_STRIKE_ANGLE);
  delay(FIRE_RISE_MS);
  delay(FIRE_HOLD_MS);
  hammerServo.write(HAMMER_REST_ANGLE);
  delay(FIRE_RETURN_MS);
}

// ---------------------------------------------------------------------------
// HTTP helpers
// ---------------------------------------------------------------------------

static bool beginHttp(HTTPClient &http, const String &url) {
#if API_USE_HTTPS
  secureClient.setInsecure();
  return http.begin(secureClient, url);
#else
  return http.begin(wifiClient, url);
#endif
}

static bool fetchState(int &yaw, int &pitch, bool &fire, int &version) {
  HTTPClient http;
  const String url = String(API_BASE_URL) + "/esp/state";

  if (!beginHttp(http, url)) {
    Serial.println("HTTP begin failed for state poll");
    return false;
  }

  http.setTimeout(HTTP_TIMEOUT_MS);
  const int status = http.GET();

  if (status != HTTP_CODE_OK) {
    Serial.printf("State poll failed, status=%d\n", status);
    http.end();
    return false;
  }

  const String payload = http.getString();
  http.end();

  StaticJsonDocument<256> doc;
  const DeserializationError err = deserializeJson(doc, payload);
  if (err) {
    Serial.printf("JSON parse failed: %s\n", err.c_str());
    return false;
  }

  yaw = doc["yaw"] | 0;
  pitch = doc["pitch"] | 0;
  fire = doc["fire"] | false;
  version = doc["version"] | 0;
  return true;
}

static bool postFireAck(int version) {
  HTTPClient http;
  const String url = String(API_BASE_URL) + "/esp/ack";

  if (!beginHttp(http, url)) {
    Serial.println("HTTP begin failed for fire ack");
    return false;
  }

  http.addHeader("Content-Type", "application/json");
  http.setTimeout(HTTP_TIMEOUT_MS);

  StaticJsonDocument<64> doc;
  doc["version"] = version;
  String body;
  serializeJson(doc, body);

  const int status = http.POST(body);
  http.end();

  if (status != HTTP_CODE_OK) {
    Serial.printf("Fire ack failed, status=%d\n", status);
    return false;
  }

  Serial.printf("Fire ack sent for version %d\n", version);
  return true;
}

// ---------------------------------------------------------------------------
// WiFi
// ---------------------------------------------------------------------------

static void connectWiFi() {
  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  Serial.printf("Connecting to WiFi: %s\n", WIFI_SSID);

  uint8_t attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(500);
    Serial.print('.');
    attempts++;
  }
  Serial.println();

  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("WiFi connection failed");
    return;
  }

  Serial.print("WiFi connected, IP: ");
  Serial.println(WiFi.localIP());
}

// ---------------------------------------------------------------------------
// Arduino entry points
// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  delay(500);

  initMotors();
  initHammerServo();
  connectWiFi();

  lastSuccessfulPollMs = millis();
  Serial.println("chaos-car firmware ready");
}

void loop() {
  if (WiFi.status() != WL_CONNECTED) {
    stopMotors();
    connectWiFi();
    delay(500);
    return;
  }

  int yaw = 0;
  int pitch = 0;
  bool fire = false;
  int version = 0;

  const bool pollOk = fetchState(yaw, pitch, fire, version);

  if (pollOk) {
    lastSuccessfulPollMs = millis();
    applyDriveCommand(pitch, yaw);

    if (version != lastSeenVersion) {
      lastSeenVersion = version;
      Serial.printf("State version=%d pitch=%d yaw=%d fire=%s\n", version, pitch,
                      yaw, fire ? "true" : "false");
    }

    if (fire && version != lastFireHandledVersion) {
      Serial.printf("Fire command received, version=%d\n", version);
      strikeHammer();

      if (postFireAck(version)) {
        lastFireHandledVersion = version;
      }
    }
  }

  if (millis() - lastSuccessfulPollMs > API_STALE_TIMEOUT_MS) {
    stopMotors();
  }

  delay(POLL_INTERVAL_MS);
}
