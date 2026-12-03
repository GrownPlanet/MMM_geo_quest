void handleMqttMessage(char* topic, byte* payload, unsigned int length) {
  if (strcmp(topic, MQTT_IN_TOPIC) != 0) return;

  String message;
  message.reserve(length);
  for (unsigned int i = 0; i < length; i++) {
    message += (char)payload[i];
  }
  message.trim();

  if (message == "LAST") {
    haveTarget = false;
    haveBearing = false;
    arrivalMessageActive = false;
    routeComplete = true;
    Serial.println("MQTT: LAST");
    return;
  }

  if (!message.startsWith("NEXT")) {
    Serial.print("ERROR: unknown MQTT message: ");
    Serial.println(message);
    return;
  }

  String coordinates = message.substring(4);
  int comma = coordinates.indexOf(',');
  if (comma <= 0 || comma >= (int)coordinates.length() - 1) {
    Serial.println("ERROR: MQTT NEXT format; expected NEXT<lon>,<lat>");
    return;
  }

  String longitude = coordinates.substring(0, comma);
  String latitude = coordinates.substring(comma + 1);
  char* lonEnd;
  char* latEnd;
  float lon = strtof(longitude.c_str(), &lonEnd);
  float lat = strtof(latitude.c_str(), &latEnd);
  if (lonEnd == longitude.c_str() || *lonEnd != '\0' ||
      latEnd == latitude.c_str() || *latEnd != '\0' || !isfinite(lon) ||
      !isfinite(lat) || lat < -90.0f || lat > 90.0f || lon < -180.0f ||
      lon > 180.0f) {
    Serial.println("ERROR: MQTT NEXT coordinates invalid or out of range");
    return;
  }

  targetLat = lat;
  targetLon = lon;
  haveTarget = true;
  routeComplete = false;
  haveBearing = false;
  arrivalMessageActive = false;
  arrivalMessageShownForTarget = false;
  lastBearingUpdateMs = 0;
  Serial.print("MQTT: NEXT ");
  Serial.print(targetLon, 6);
  Serial.print(",");
  Serial.println(targetLat, 6);
}

const char* wifiStatusName(int status) {
  switch (status) {
    case WL_NO_MODULE:
      return "NO_MODULE";
    case WL_IDLE_STATUS:
      return "IDLE";
    case WL_NO_SSID_AVAIL:
      return "NO_SSID";
    case WL_CONNECTED:
      return "CONNECTED";
    case WL_CONNECT_FAILED:
      return "CONNECT_FAILED";
    case WL_CONNECTION_LOST:
      return "CONNECTION_LOST";
    case WL_DISCONNECTED:
      return "DISCONNECTED";
    default:
      return "UNKNOWN";
  }
}

const char* wifiDriverErrorName(EspAtDrvError error) {
  switch (error) {
    case EspAtDrvError::NO_ERROR:
      return "NO_ERROR";
    case EspAtDrvError::NOT_INITIALIZED:
      return "NOT_INITIALIZED";
    case EspAtDrvError::AT_NOT_RESPONDIG:
      return "AT_NOT_RESPONDING";
    case EspAtDrvError::AT_ERROR:
      return "AT_ERROR";
    case EspAtDrvError::NO_AP:
      return "NO_AP";
    case EspAtDrvError::LINK_ALREADY_CONNECTED:
      return "LINK_ALREADY_CONNECTED";
    case EspAtDrvError::LINK_NOT_ACTIVE:
      return "LINK_NOT_ACTIVE";
    case EspAtDrvError::RECEIVE:
      return "RECEIVE";
    case EspAtDrvError::SEND:
      return "SEND";
    case EspAtDrvError::UDP_BUSY:
      return "UDP_BUSY";
    case EspAtDrvError::UDP_LARGE:
      return "UDP_LARGE";
    case EspAtDrvError::UDP_TIMEOUT:
      return "UDP_TIMEOUT";
    default:
      return "UNKNOWN";
  }
}

void maintainMqttConnection() {
  const unsigned long now = millis();

  if (!wifiModuleReady) {
    wifiConnected = false;
    mqttConnected = false;
    if (lastWiFiAttemptMs == 0 ||
        now - lastWiFiAttemptMs >= NETWORK_RETRY_INTERVAL_MS) {
      lastWiFiAttemptMs = now;
      Serial.println("Initializing ESP8266 AT module...");
      wifiModuleReady = WiFi.init(Serial1);
      if (!wifiModuleReady) {
        Serial.println("ERROR: ESP8266 AT module not responding; will retry");
        return;
      }
      lastWiFiAttemptMs = 0;
    } else {
      return;
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    wifiConnected = false;
    mqttConnected = false;
    if (mqttClient.connected()) mqttClient.disconnect();

    if (lastWiFiAttemptMs == 0 ||
        now - lastWiFiAttemptMs >= NETWORK_RETRY_INTERVAL_MS) {
      lastWiFiAttemptMs = now;
      Serial.println("Connecting to phone hotspot...");
      int beginStatus = WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      EspAtDrvError driverError = WiFi.getLastDriverError();
      int currentStatus = WiFi.status();

      Serial.print("WiFi.begin: ");
      Serial.println(wifiStatusName(beginStatus));
      Serial.print("WiFi.status: ");
      Serial.println(wifiStatusName(currentStatus));
      Serial.print("ESP8266 AT error: ");
      Serial.println(wifiDriverErrorName(driverError));

      if (currentStatus == WL_CONNECTED) {
        Serial.println("WiFi connected");
      } else {
        Serial.println(
            "ERROR: WiFi connection failed; will retry in 10 seconds");
      }
    }
    return;
  }
  wifiConnected = true;

  if (!mqttClient.connected()) {
    mqttConnected = false;
    if (lastMqttAttemptMs == 0 ||
        now - lastMqttAttemptMs >= NETWORK_RETRY_INTERVAL_MS) {
      lastMqttAttemptMs = now;
      Serial.println("Connecting to MQTT broker...");
      if (mqttClient.connect("GeoQuestNavigator")) {
        if (mqttClient.subscribe(MQTT_IN_TOPIC)) {
          mqttConnected = true;
          Serial.println("MQTT connected and subscribed");
          hasPublishedLocation = false;
        } else {
          Serial.println("ERROR: MQTT subscribe failed");
          mqttClient.disconnect();
        }
      } else {
        Serial.print("ERROR: MQTT connection failed, state ");
        Serial.println(mqttClient.state());
      }
    }
    return;
  }

  mqttClient.loop();
  mqttConnected = mqttClient.connected();
}

void publishCurrentLocation() {
  if (!haveFix || !mqttClient.connected()) return;

  const unsigned long now = millis();
  if (hasPublishedLocation &&
      now - lastLocationPublishMs < LOCATION_PUBLISH_INTERVAL_MS) {
    return;
  }
  lastLocationPublishMs = now;

  char payload[40];
  snprintf(payload, sizeof(payload), "LOC%.12f,%.12f", currentLon, currentLat);
  if (mqttClient.publish(MQTT_OUT_TOPIC, payload)) {
    hasPublishedLocation = true;
    Serial.print("MQTT: ");
    Serial.println(payload);
  } else {
    Serial.println("ERROR: MQTT location publish failed");
  }
}
