void showBootMessage(const char* msg) {
  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 24);
  display.println(msg);
  display.display();
  Serial.println(msg);
}

void drawArrow(int cx, int cy, float relativeDeg, int length) {
  // 0° = recht vooruit (omhoog op scherm), hoek loopt met de klok mee
  float rad = degToRad(relativeDeg);
  float tipX = cx + length * sin(rad);
  float tipY = cy - length * cos(rad);

  // Basis loodrecht op de pijlrichting
  float backX = cx - (length * 0.35f) * sin(rad);
  float backY = cy + (length * 0.35f) * cos(rad);
  float orthoX = (length * 0.45f) * cos(rad);
  float orthoY = (length * 0.45f) * sin(rad);

  int x0 = (int)(tipX + 0.5f);
  int y0 = (int)(tipY + 0.5f);
  int x1 = (int)(backX + orthoX + 0.5f);
  int y1 = (int)(backY + orthoY + 0.5f);
  int x2 = (int)(backX - orthoX + 0.5f);
  int y2 = (int)(backY - orthoY + 0.5f);

  display.fillTriangle(x0, y0, x1, y1, x2, y2, SSD1306_WHITE);
  display.drawLine(cx, cy, x0, y0, SSD1306_WHITE);
}

void updateDisplay() {
  const unsigned long now = millis();
  if (now - lastDisplayMs < DISPLAY_INTERVAL_MS) return;
  lastDisplayMs = now;

  display.clearDisplay();
  display.setTextSize(1);
  display.setTextColor(SSD1306_WHITE);
  display.setCursor(0, 0);

  if (magCalibrationRunning) {
    display.println("KALIBREREN");
    display.println("Draai alle richtingen");
    display.print("Samples: ");
    display.println(magCalibrationSamples);
    display.println("Knop: stoppen");
    display.display();
    return;
  }

  if (calibrationFeedback != CALIBRATION_FEEDBACK_NONE) {
    if (now - calibrationFeedbackStartedMs < CALIBRATION_FEEDBACK_DURATION_MS) {
      if (calibrationFeedback == CALIBRATION_FEEDBACK_SUCCESS) {
        display.println("Calibration OK");
        display.println("Compass active");
      } else if (calibrationFeedback == CALIBRATION_FEEDBACK_TOO_FEW_SAMPLES) {
        display.println("Not enough samples");
        display.println("Rotate longer");
      } else {
        display.println("Calibration incomplete");
        display.println("Rotate all axes");
      }
      display.display();
      return;
    }
    calibrationFeedback = CALIBRATION_FEEDBACK_NONE;
  }

  if (!haveMagCalibration) {
    display.println("Calibration needed");
    display.println("Press button: start");
    display.display();
    return;
  }

  if (routeComplete) {
    display.println("Route completed");
    display.display();
    return;
  }

  if (haveFix && haveTarget && haveBearing &&
      distanceToTargetM <= ARRIVAL_RADIUS_M && !arrivalMessageShownForTarget) {
    arrivalMessageShownForTarget = true;
    arrivalMessageActive = true;
    arrivalMessageStartedMs = now;
  }

  if (arrivalMessageActive &&
      now - arrivalMessageStartedMs < ARRIVAL_MESSAGE_DURATION_MS) {
    display.setTextSize(2);
    display.setCursor(4, 16);
    display.println("WAYPOINT");
    display.setCursor(22, 40);
    display.println("REACHED");
    display.display();
    return;
  }
  arrivalMessageActive = false;

  if (!haveTarget) {
    if (!wifiModuleReady) {
      display.println("ESP8266 not ready");
      display.println("Check module");
      display.display();
      return;
    }

    if (!wifiConnected) {
      display.println("Wi-Fi connecting...");
      display.println("Button: calibrate");
      display.display();
      return;
    }

    if (!mqttConnected) {
      display.println("MQTT connecting...");
      display.println("Button: calibrate");
      display.display();
      return;
    }

    if (!haveFix) {
      display.println("GPS: searching...");
      display.println("Button: calibrate");
      display.display();
      return;
    }

    display.println("GPS OK");
    display.println("Waiting for NEXT...");
    display.println("Button: calibrate");
    display.display();
    return;
  }

  if (!haveFix) {
    display.println("GPS: searching...");
    display.display();
    return;
  }

  if (!haveBearing) {
    display.println("Sensors...");
    display.display();
    return;
  }

  if (!haveHeading) {
    display.println("IMU: searching...");
    display.display();
    return;
  }

  float relative = angleDiffDeg(bearingToTargetDeg, headingDeg);

  // Info links
  display.print("d=");
  if (distanceToTargetM >= 1000.0f) {
    display.print(distanceToTargetM / 1000.0f, 2);
    display.println("km");
  } else {
    display.print((int)distanceToTargetM);
    display.println("m");
  }

  display.print("rel=");
  display.print(relative, 0);
  display.println(" deg");

  // Pijl rechts-centraal
  drawArrow(96, 36, relative + 90.0f, 22);

  // Klein kompas-hint
  display.setCursor(0, 56);
  display.print("Hdg ");
  display.print(headingDeg, 0);
  display.print("  Knop=CAL");

  display.display();
}
