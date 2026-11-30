// Protocol:  WP:<lat>,<lon>     bv. WP:51.053700,3.725000
// Optioneel: CLEAR              wis waypoint
//           CAL                start magnetometerkalibratie
//           CALDONE            stop en toon kalibratiewaarden

void handleSerialLine(String line) {
  line.trim();
  if (line.length() == 0) return;

  if (line.equalsIgnoreCase("CLEAR")) {
    haveTarget = false;
    routeComplete = false;
    haveBearing = false;
    arrivalMessageActive = false;
    arrivalMessageShownForTarget = false;
    Serial.println("OK CLEAR");
    return;
  }

  if (line.equalsIgnoreCase("CAL")) {
    startMagCalibration();
    return;
  }

  if (line.equalsIgnoreCase("CALDONE")) {
    finishMagCalibration();
    return;
  }

  if (line.startsWith("WP:") || line.startsWith("wp:")) {
    String payload = line.substring(3);
    int comma = payload.indexOf(',');
    if (comma < 0) {
      Serial.println("ERR WP format");
      return;
    }
    float lat = payload.substring(0, comma).toFloat();
    float lon = payload.substring(comma + 1).toFloat();
    if (lat < -90.0f || lat > 90.0f || lon < -180.0f || lon > 180.0f) {
      Serial.println("ERR WP range");
      return;
    }
    targetLat = lat;
    targetLon = lon;
    haveTarget = true;
    routeComplete = false;
    haveBearing = false;  // force herberekening bij volgende GPS-cycle
    arrivalMessageActive = false;
    arrivalMessageShownForTarget = false;
    lastBearingUpdateMs = 0;
    Serial.print("OK WP ");
    Serial.print(targetLat, 6);
    Serial.print(",");
    Serial.println(targetLon, 6);
    return;
  }

  Serial.println("ERR unknown cmd");
}

void pollSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (serialLine.length() > 0) {
        handleSerialLine(serialLine);
        serialLine = "";
      }
    } else {
      if (serialLine.length() < 80) {
        serialLine += c;
      }
    }
  }
}
