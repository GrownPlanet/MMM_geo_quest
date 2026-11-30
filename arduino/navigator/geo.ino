float wrap360(float deg) {
  while (deg < 0.0f) deg += 360.0f;
  while (deg >= 360.0f) deg -= 360.0f;
  return deg;
}

/** Kleinste verschil a - b in (-180, 180]. */
float angleDiffDeg(float a, float b) {
  float d = wrap360(a) - wrap360(b);
  if (d > 180.0f) d -= 360.0f;
  if (d <= -180.0f) d += 360.0f;
  return d;
}

float degToRad(float deg) { return deg * (PI / 180.0f); }
float radToDeg(float rad) { return rad * (180.0f / PI); }

/** Initial bearing van punt A naar B (graden t.o.v. true north). */
float calculateBearingDeg(float lat1, float lon1, float lat2, float lon2) {
  float phi1 = degToRad(lat1);
  float phi2 = degToRad(lat2);
  float dLon = degToRad(lon2 - lon1);

  float y = sin(dLon) * cos(phi2);
  float x = cos(phi1) * sin(phi2) - sin(phi1) * cos(phi2) * cos(dLon);
  return wrap360(radToDeg(atan2(y, x)));
}

/** Haversine-afstand in meters. */
float calculateDistanceM(float lat1, float lon1, float lat2, float lon2) {
  const float R = 6371000.0f;
  float dLat = degToRad(lat2 - lat1);
  float dLon = degToRad(lon2 - lon1);
  float a = sin(dLat / 2) * sin(dLat / 2) + cos(degToRad(lat1)) *
                                                cos(degToRad(lat2)) *
                                                sin(dLon / 2) * sin(dLon / 2);
  float c = 2.0f * atan2(sqrt(a), sqrt(1.0f - a));
  return R * c;
}
