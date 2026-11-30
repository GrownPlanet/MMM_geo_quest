void pollGPS() {
  while (GPSSerial.available() > 0) {
    GPS.read();
    if (GPS.newNMEAreceived()) {
      char* sentence = GPS.lastNMEA();
      if (GPS.parse(sentence)) {
        lastPositionUpdateMs = millis();
        havePositionSentence = true;
      }
    }
  }

  const unsigned long now = millis();
  if (!havePositionSentence ||
      now - lastPositionUpdateMs > GPS_DATA_TIMEOUT_MS) {
    haveFix = false;
    if (now - lastGpsStatusLogMs >= GPS_STATUS_LOG_INTERVAL_MS) {
      lastGpsStatusLogMs = now;
      Serial.println("GPS: waiting for a fix; LOC cannot be sent yet");
    }
    return;
  }

  if (!GPS.fix) {
    haveFix = false;
    if (now - lastGpsStatusLogMs >= GPS_STATUS_LOG_INTERVAL_MS) {
      lastGpsStatusLogMs = now;
      Serial.println("GPS: no fix; LOC cannot be sent yet");
    }
    return;
  }

  if (!haveFix) {
    Serial.println("GPS fix acquired");
  }
  currentLat = GPS.latitudeDegrees;
  currentLon = GPS.longitudeDegrees;
  haveFix = true;
}

void updateBearingFromGPS() {
  if (!haveFix || !haveTarget) return;

  const unsigned long now = millis();
  if (haveBearing && (now - lastBearingUpdateMs < GPS_BEARING_INTERVAL_MS)) {
    return;
  }

  bearingToTargetDeg =
      calculateBearingDeg(currentLat, currentLon, targetLat, targetLon);
  distanceToTargetM =
      calculateDistanceM(currentLat, currentLon, targetLat, targetLon);
  haveBearing = true;
  lastBearingUpdateMs = now;

  Serial.print("BEARING ");
  Serial.print(bearingToTargetDeg, 1);
  Serial.print(" deg  DIST ");
  Serial.print(distanceToTargetM, 1);
  Serial.println(" m");
}
