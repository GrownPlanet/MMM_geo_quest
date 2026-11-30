void startMagCalibration() {
  magCalibrationRunning = true;
  magCalibrationHasSample = false;
  magCalibrationSamples = 0;
  haveHeading = false;
  calibrationFeedback = CALIBRATION_FEEDBACK_NONE;
  Serial.println(
      "MAG CAL started: rotate the device in all orientations, "
      "then press the button to stop");
}

void finishMagCalibration() {
  if (!magCalibrationRunning) {
    Serial.println("ERR MAG CAL not running");
    return;
  }
  magCalibrationRunning = false;

  if (magCalibrationSamples < 100 || !magCalibrationHasSample) {
    calibrationFeedback = CALIBRATION_FEEDBACK_TOO_FEW_SAMPLES;
    calibrationFeedbackStartedMs = millis();
    Serial.println("ERR MAG CAL too few samples; rotate longer and try again");
    return;
  }

  const float rangeX = (magMaxX - magMinX) * 0.5f;
  const float rangeY = (magMaxY - magMinY) * 0.5f;
  const float rangeZ = (magMaxZ - magMinZ) * 0.5f;
  if (rangeX < 5.0f || rangeY < 5.0f || rangeZ < 5.0f) {
    calibrationFeedback = CALIBRATION_FEEDBACK_INCOMPLETE_ROTATION;
    calibrationFeedbackStartedMs = millis();
    Serial.println(
        "ERR MAG CAL incomplete rotation; rotate across all "
        "axes and try again");
    return;
  }

  magOffsetX = (magMaxX + magMinX) * 0.5f;
  magOffsetY = (magMaxY + magMinY) * 0.5f;
  magOffsetZ = (magMaxZ + magMinZ) * 0.5f;
  const float averageRange = (rangeX + rangeY + rangeZ) / 3.0f;
  magScaleX = averageRange / rangeX;
  magScaleY = averageRange / rangeY;
  magScaleZ = averageRange / rangeZ;
  haveMagCalibration = true;
  haveHeading = false;
  calibrationFeedback = CALIBRATION_FEEDBACK_SUCCESS;
  calibrationFeedbackStartedMs = millis();

  Serial.println("MAG CAL values (copy to the constants in navigator.ino):");
  Serial.print("MAG_OFFSET_X = ");
  Serial.println(magOffsetX, 4);
  Serial.print("MAG_OFFSET_Y = ");
  Serial.println(magOffsetY, 4);
  Serial.print("MAG_OFFSET_Z = ");
  Serial.println(magOffsetZ, 4);
  Serial.print("MAG_SCALE_X = ");
  Serial.println(magScaleX, 4);
  Serial.print("MAG_SCALE_Y = ");
  Serial.println(magScaleY, 4);
  Serial.print("MAG_SCALE_Z = ");
  Serial.println(magScaleZ, 4);
  Serial.println(
      "Set MAG_CALIBRATION_CONFIGURED to true, then upload again "
      "to keep them after reboot.");
}

void pollCalibrationButton() {
  const unsigned long now = millis();
  const int reading = digitalRead(CALIBRATION_BUTTON_PIN);

  if (reading != calibrationButtonLastReading) {
    calibrationButtonLastReading = reading;
    calibrationButtonLastChangeMs = now;
  }

  if (now - calibrationButtonLastChangeMs < BUTTON_DEBOUNCE_MS ||
      reading == calibrationButtonState) {
    return;
  }

  calibrationButtonState = reading;
  if (calibrationButtonState == LOW) {
    if (magCalibrationRunning) {
      finishMagCalibration();
    } else {
      startMagCalibration();
    }
  }
}
