// A clock with hands. It starts at 12:00. Type the time to set it, for example 14:35.

long setAt = 12 * 3600L;
unsigned long setWhen = 0;

void hand(float turn, int length, int width, uint16_t color) {
  float angle = turn * TWO_PI - HALF_PI;
  float x = cos(angle), y = sin(angle);
  Screen.fillTriangle(180 + x * length, 180 + y * length,
                      180 - y * width, 180 + x * width,
                      180 + y * width, 180 - x * width, color);
}

void setup() {
  Serial.println("Type the time, for example 14:35");
}

void loop() {
  if (Serial.available()) {
    String typed = Serial.readStringUntil('\n');
    int colon = typed.indexOf(":");
    int hours = typed.toInt();
    int minutes = typed.substring(colon + 1).toInt();
    if (colon > 0 && hours >= 0 && hours < 24 && minutes >= 0 && minutes < 60) {
      setAt = hours * 3600L + minutes * 60L;
      setWhen = millis();
    } else {
      Serial.println("Please type it like 14:35");
    }
  }

  long seconds = (setAt + (millis() - setWhen) / 1000) % 86400;

  Screen.fillScreen(COLOR_BLACK);
  for (int i = 0; i < 12; i++) {
    float angle = i * TWO_PI / 12;
    int size = i % 3 == 0 ? 9 : 4;
    Screen.fillCircle(180 + 160 * cos(angle), 180 + 160 * sin(angle), size, COLOR_WHITE);
  }
  hand(seconds / 43200.0, 90, 9, COLOR_WHITE);
  hand(seconds / 3600.0, 135, 7, COLOR_CYAN);
  hand(seconds / 60.0, 145, 3, COLOR_RED);
  Screen.fillCircle(180, 180, 10, COLOR_RED);
  delay(100);
}
