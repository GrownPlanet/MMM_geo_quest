/*
 * GeoQuest navigator
 *
 * - Ontvangt tussenpunten via MQTT: NEXT<lon>,<lat>
 * - Publiceert de GPS-locatie via MQTT: LOC<lon>,<lat>
 * - Leest eigen positie via GPS (bearing maximaal elke seconde herberekenen)
 * - Tussen GPS-updates: heading via BMI270/BMM150 (tilt-compensatie + smoothing)
 * - Toont relatieve pijl naar het doel op OLED
 *
 * Bestanden:
 * - navigator.ino       configuratie, globale state, setup en loop
 * - geo.ino             hoek- en afstandsberekeningen
 * - gps.ino             GPS uitlezen en bearing naar het doel
 * - imu.ino             heading uit de magnetometer/accelerometer
 * - mqtt.ino            Wi-Fi/MQTT-verbinding en waypointberichten
 * - calibration.ino     magnetometerkalibratie
 * - serial_commands.ino waypoints en kalibratie via Serial
 * - display.ino         OLED-weergave en pijl
 */

#include <Adafruit_GFX.h>
#include <Adafruit_GPS.h>
#include <Adafruit_SSD1306.h>
#include <Arduino_BMI270_BMM150.h>
#include <PubSubClient.h>
#include <WiFiEspAT.h>
#include <Wire.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

// --- Hardware ---
UART GPSSerial(digitalPinToPinName(7), digitalPinToPinName(8), NC, NC);
Adafruit_GPS GPS(&GPSSerial);
Adafruit_SSD1306 display(128, 64, &Wire, -1);

// ESP8266 AT-module is connected to Serial1 (D0=RX, D1=TX).
const unsigned long ESP8266_BAUD = 115200;
// Sluit een momentane drukknop aan tussen D2 en GND.
const uint8_t CALIBRATION_BUTTON_PIN = 2;
const unsigned long BUTTON_DEBOUNCE_MS = 50;
const unsigned long CALIBRATION_FEEDBACK_DURATION_MS = 2000;
const char WIFI_SSID[] = "123test";
const char WIFI_PASSWORD[] = "12345test";
const char MQTT_BROKER[] = "public.mqttserver.eu";
const uint16_t MQTT_PORT = 1883;
const char MQTT_OUT_TOPIC[] = "ugent/MMM/GeoQuest/arduino";
const char MQTT_IN_TOPIC[] = "ugent/MMM/GeoQuest/computer";
const unsigned long NETWORK_RETRY_INTERVAL_MS = 10000;
const unsigned long LOCATION_PUBLISH_INTERVAL_MS = 1000;

WiFiClient wifiClient;
PubSubClient mqttClient(wifiClient);

// --- Timing ---
const unsigned long GPS_BEARING_INTERVAL_MS = 1000;
const unsigned long GPS_DATA_TIMEOUT_MS = 3500;
const unsigned long GPS_STATUS_LOG_INTERVAL_MS = 10000;
const unsigned long DISPLAY_INTERVAL_MS = 200;
const float ARRIVAL_RADIUS_M = 7.5f;
const unsigned long ARRIVAL_MESSAGE_DURATION_MS = 1500;
const float HEADING_SMOOTH_ALPHA = 0.18f;  // lager = stabieler, trager
// Compenseer de gemeten 90° afwijking: de pijl stond 90° te ver met de klok
// mee.
const float HEADING_MOUNT_OFFSET_DEG = 90.0f;
// Keer de Y-as om zodat de heading op deze sensor met de klok mee toeneemt.
const bool HEADING_REVERSE_Y = true;
// Oostelijke magnetische declinatie is positief. Stel in voor de speelregio.
const float MAGNETIC_DECLINATION_DEG =
    2.44f;  // Centrum Gent, WMM-2025 (19-11-2026)

// Vul deze waarden in met de uitvoer van CAL/CALDONE en zet daarna op true.
const bool MAG_CALIBRATION_CONFIGURED = true;
const float MAG_OFFSET_X = 56.5f;
const float MAG_OFFSET_Y = -19.0f;
const float MAG_OFFSET_Z = -41.5f;
const float MAG_SCALE_X = 0.9597f;
const float MAG_SCALE_Y = 1.0155f;
const float MAG_SCALE_Z = 1.0275f;

// --- Waypoint / GPS state ---
bool haveTarget = false;
bool routeComplete = false;
float targetLat = 0.0f;
float targetLon = 0.0f;

bool haveFix = false;
bool havePositionSentence = false;
float currentLat = 0.0f;
float currentLon = 0.0f;

float bearingToTargetDeg = 0.0f;  // absolute, true north
float distanceToTargetM = 0.0f;
bool haveBearing = false;
bool arrivalMessageActive = false;
bool arrivalMessageShownForTarget = false;

unsigned long lastPositionUpdateMs = 0;
unsigned long lastBearingUpdateMs = 0;
unsigned long lastDisplayMs = 0;
unsigned long arrivalMessageStartedMs = 0;
unsigned long lastGpsStatusLogMs = 0;
unsigned long lastWiFiAttemptMs = 0;
unsigned long lastMqttAttemptMs = 0;
unsigned long lastLocationPublishMs = 0;
bool hasPublishedLocation = false;
bool wifiModuleReady = false;
bool wifiConnected = false;
bool mqttConnected = false;

enum CalibrationFeedback {
  CALIBRATION_FEEDBACK_NONE,
  CALIBRATION_FEEDBACK_SUCCESS,
  CALIBRATION_FEEDBACK_TOO_FEW_SAMPLES,
  CALIBRATION_FEEDBACK_INCOMPLETE_ROTATION
};
CalibrationFeedback calibrationFeedback = CALIBRATION_FEEDBACK_NONE;
unsigned long calibrationFeedbackStartedMs = 0;
int calibrationButtonLastReading = HIGH;
int calibrationButtonState = HIGH;
unsigned long calibrationButtonLastChangeMs = 0;

// --- IMU / heading ---
float headingDeg = 0.0f;  // 0..360, device forward vs true north
bool haveHeading = false;

float magOffsetX = MAG_OFFSET_X;
float magOffsetY = MAG_OFFSET_Y;
float magOffsetZ = MAG_OFFSET_Z;
float magScaleX = MAG_SCALE_X;
float magScaleY = MAG_SCALE_Y;
float magScaleZ = MAG_SCALE_Z;
bool haveMagCalibration = MAG_CALIBRATION_CONFIGURED;
bool magCalibrationRunning = false;
bool magCalibrationHasSample = false;
unsigned long magCalibrationSamples = 0;
float magMinX, magMinY, magMinZ;
float magMaxX, magMaxY, magMaxZ;

// Serial command buffer
String serialLine;

void setup() {
  Serial.begin(115200);
  Wire.begin();
  pinMode(CALIBRATION_BUTTON_PIN, INPUT_PULLUP);
  calibrationButtonLastReading = digitalRead(CALIBRATION_BUTTON_PIN);
  calibrationButtonState = calibrationButtonLastReading;
  calibrationButtonLastChangeMs = millis();

  unsigned long waitStart = millis();
  while (!Serial && millis() - waitStart < 3000) {
    delay(10);
  }

  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("ERROR: SSD1306 not found at 0x3C");
    while (true) delay(1000);
  }
  showBootMessage("GeoQuest boot");

  if (!IMU.begin()) {
    showBootMessage("IMU error");
    while (true) delay(100);
  }

  GPS.begin(9600);
  delay(200);
  GPS.sendCommand(PMTK_SET_NMEA_OUTPUT_RMCGGA);
  delay(200);
  GPS.sendCommand(PMTK_SET_NMEA_UPDATE_1HZ);

  Serial1.begin(ESP8266_BAUD);
  wifiModuleReady = WiFi.init(Serial1);
  if (!wifiModuleReady) {
    Serial.println("ERROR: ESP8266 AT module not responding; will retry");
  }
  mqttClient.setServer(MQTT_BROKER, MQTT_PORT);
  mqttClient.setCallback(handleMqttMessage);

  showBootMessage("Navigator OK");
  delay(800);
  Serial.println("READY");
  Serial.println("Waiting for MQTT NEXT<lon>,<lat>");
  Serial.println("Press D2 button to start/stop magnetometer calibration.");
}

void loop() {
  pollCalibrationButton();
  pollSerial();
  pollGPS();
  maintainMqttConnection();
  publishCurrentLocation();
  updateHeadingFromIMU();
  updateBearingFromGPS();
  updateDisplay();
}
