// Draw with a finger and see it mirrored all around. The top button clears the screen.

const int PARTS = 8;

void setup() {
  Screen.setTextSize(3);
  Screen.printCentered("Draw here", 168);
}

void loop() {
  static bool empty = true;

  if (digitalRead(BUTTON_TOP) == HIGH) {
    Screen.fillScreen(COLOR_BLACK);
  }
  if (Screen.touched()) {
    if (empty) {
      Screen.fillScreen(COLOR_BLACK);
      empty = false;
    }
    float x = Screen.touchX() - 180, y = Screen.touchY() - 180;
    float hue = millis() / 600.0;
    uint16_t color = Screen.color565(128 + 127 * sin(hue), 128 + 127 * sin(hue + 2.1), 128 + 127 * sin(hue + 4.2));
    for (int i = 0; i < PARTS; i++) {
      float angle = i * TWO_PI / PARTS;
      float c = cos(angle), s = sin(angle);
      Screen.fillCircle(180 + x * c - y * s, 180 + x * s + y * c, 7, color);
      Screen.fillCircle(180 + x * c + y * s, 180 + x * s - y * c, 7, color);
    }
  }
  delay(10);
}
