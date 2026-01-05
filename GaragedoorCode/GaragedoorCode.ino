#include <ESP8266WiFi.h> //ESP8266 by ESP8266 Community
#include <Firebase_ESP_Client.h> //FIREBASE ARDUINO CLIENT LIBRARY
#include <Servo.h>
#include <DHT.h> //DHT Sensor Library & Adafruit Unified Sensor by Adafruit

/* ================= WIFI ================= */
#define WIFI_SSID "Virus2G"    //Need palitan para sa connection
#define WIFI_PASSWORD "#ZxaBhtW@32J" //Need palitan para sa connection

/* ================= FIREBASE ================= */
#define DATABASE_URL "https://smart-garadge-door-default-rtdb.firebaseio.com" // sa Firebase 
#define DATABASE_SECRET "ZAGeixaz4hvnmaKn5a9DRq666VGWaCk3zNBjvpaT" // sa Firebase 

/* ================= PINS ================= */
#define RELAY_PIN D1
#define SERVO_PIN D4
#define PIR_PIN   D5
#define DHT_PIN   D7

/* ================= SENSOR TYPE ================= */
#define DHT_TYPE DHT11

/* ================= SERVO SETTINGS ================= */
#define SERVO_CLOSED_ANGLE 0
#define SERVO_OPEN_ANGLE   170
#define SERVO_MOVE_TIME    3000   // 3 seconds

/* ================= OBJECTS ================= */
FirebaseData fbdo;
FirebaseAuth auth;
FirebaseConfig config;

Servo garageServo;
DHT dht(DHT_PIN, DHT_TYPE);

/* ================= VARIABLES ================= */
unsigned long lastPrint = 0;
unsigned long lastDHTRead = 0;

const unsigned long PRINT_INTERVAL = 2000;
const unsigned long DHT_INTERVAL   = 3000;  

float temperature = NAN;
float humidity    = NAN;

int currentAngle = SERVO_CLOSED_ANGLE;
int lastCommand  = -1;

/* ================= SERVO FUNCTION ================= */
void moveServoSmooth(int fromAngle, int toAngle) {
  int step = (fromAngle < toAngle) ? 1 : -1;
  int steps = abs(toAngle - fromAngle);
  int delayPerStep = SERVO_MOVE_TIME / steps;

  for (int angle = fromAngle; angle != toAngle; angle += step) {
    garageServo.write(angle);
    delay(delayPerStep);
  }
  garageServo.write(toAngle);
}

/* ================= SETUP ================= */
void setup() {
  Serial.begin(115200);

  pinMode(RELAY_PIN, OUTPUT);
  pinMode(PIR_PIN, INPUT);

  digitalWrite(RELAY_PIN, LOW);

  garageServo.attach(SERVO_PIN);
  garageServo.write(SERVO_CLOSED_ANGLE);

  dht.begin();

  /* ===== WIFI ===== */
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("Connecting to WiFi");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }
  Serial.println("\nWiFi Connected");

  /* ===== FIREBASE ===== */
  config.database_url = DATABASE_URL;
  config.signer.tokens.legacy_token = DATABASE_SECRET;
  Firebase.begin(&config, &auth);
  Firebase.reconnectWiFi(true);

  Serial.println("Firebase Connected");

  Firebase.RTDB.setInt(&fbdo, "/garage/doorCommand", -1);
  Firebase.RTDB.setString(&fbdo, "/garage/doorState", "CLOSED");
}

/* ================= LOOP ================= */
void loop() {

  /* ===== READ COMMAND (ONE SHOT ONLY) ===== */
  if (Firebase.RTDB.getInt(&fbdo, "/garage/doorCommand")) {
    int command = fbdo.intData();

    if (command != lastCommand) {
      lastCommand = command;

      if (command == 1 && currentAngle != SERVO_OPEN_ANGLE) {
        Serial.println("OPEN COMMAND");
        Firebase.RTDB.setString(&fbdo, "/garage/doorState", "MOVING");
        digitalWrite(RELAY_PIN, HIGH);
        moveServoSmooth(currentAngle, SERVO_OPEN_ANGLE);
        currentAngle = SERVO_OPEN_ANGLE;
        Firebase.RTDB.setString(&fbdo, "/garage/doorState", "OPEN");
      }

      if (command == 0 && currentAngle != SERVO_CLOSED_ANGLE) {
        Serial.println("CLOSE COMMAND");
        Firebase.RTDB.setString(&fbdo, "/garage/doorState", "MOVING");
        digitalWrite(RELAY_PIN, LOW);
        moveServoSmooth(currentAngle, SERVO_CLOSED_ANGLE);
        currentAngle = SERVO_CLOSED_ANGLE;
        Firebase.RTDB.setString(&fbdo, "/garage/doorState", "CLOSED");
      }

      Firebase.RTDB.setInt(&fbdo, "/garage/doorCommand", -1);
    }
  }

  /* ===== PIR SENSOR ===== */
  int motion = digitalRead(PIR_PIN);
  Firebase.RTDB.setInt(&fbdo, "/garage/motion", motion);

  /* ===== DHT11 SENSOR ===== */
  if (millis() - lastDHTRead >= DHT_INTERVAL) {
    lastDHTRead = millis();

    float t = dht.readTemperature();
    float h = dht.readHumidity();

    if (!isnan(t) && !isnan(h)) {
      temperature = t;
      humidity = h;

      Firebase.RTDB.setFloat(&fbdo, "/garage/temperature", temperature);
      Firebase.RTDB.setFloat(&fbdo, "/garage/humidity", humidity);
    }
  }

  /* ===== SERIAL OUTPUT ===== */
  if (millis() - lastPrint >= PRINT_INTERVAL) {
    lastPrint = millis();

    Serial.println("===== SMART GARAGE STATUS =====");
    Serial.print("Motion: "); Serial.println(motion);
    Serial.print("Temperature: "); Serial.println(temperature);
    Serial.print("Humidity: "); Serial.println(humidity);
    Serial.print("Door State: ");
    Serial.println(currentAngle == SERVO_OPEN_ANGLE ? "OPEN" : "CLOSED");
    Serial.println("===============================\n");
  }
}
