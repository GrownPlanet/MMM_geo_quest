void updateHeadingFromIMU() {
  if (!IMU.accelerationAvailable() || !IMU.magneticFieldAvailable()) {
    return;
  }

  float ax, ay, az;
  float mx, my, mz;
  IMU.readAcceleration(ax, ay, az);
  IMU.readMagneticField(mx, my, mz);

  if (magCalibrationRunning) {
    if (!magCalibrationHasSample) {
      magMinX = magMaxX = mx;
      magMinY = magMaxY = my;
      magMinZ = magMaxZ = mz;
      magCalibrationHasSample = true;
    } else {
      magMinX = min(magMinX, mx);
      magMinY = min(magMinY, my);
      magMinZ = min(magMinZ, mz);
      magMaxX = max(magMaxX, mx);
      magMaxY = max(magMaxY, my);
      magMaxZ = max(magMaxZ, mz);
    }
    magCalibrationSamples++;
    return;
  }

  if (!haveMagCalibration) {
    return;
  }

  mx -= magOffsetX;
  my -= magOffsetY;
  mz -= magOffsetZ;
  mx *= magScaleX;
  my *= magScaleY;
  mz *= magScaleZ;

  // Roll / pitch uit accelerometer (rad)
  float roll = atan2(ay, az);
  float pitch = atan2(-ax, sqrt(ay * ay + az * az));

  // Tilt-gecompenseerde magnetometer in horizontaal vlak
  float cosR = cos(roll);
  float sinR = sin(roll);
  float cosP = cos(pitch);
  float sinP = sin(pitch);

  float mxH = mx * cosP + mz * sinP;
  float myH = mx * sinR * sinP + my * cosR - mz * sinR * cosP;

  // Gebruik een clockwise-positive heading voor de relatieve pijlberekening.
  float headingY = HEADING_REVERSE_Y ? -myH : myH;
  float rawHeading =
      wrap360(radToDeg(atan2(headingY, mxH)) + HEADING_MOUNT_OFFSET_DEG +
              MAGNETIC_DECLINATION_DEG);

  if (!haveHeading) {
    headingDeg = rawHeading;
    haveHeading = true;
  } else {
    // Circulaire exponential moving average
    float delta = angleDiffDeg(rawHeading, headingDeg);
    headingDeg = wrap360(headingDeg + HEADING_SMOOTH_ALPHA * delta);
  }
}
