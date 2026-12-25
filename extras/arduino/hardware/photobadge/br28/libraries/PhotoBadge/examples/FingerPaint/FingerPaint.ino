// Draw with a finger. The top button clears the screen.

int lastX, lastY;
bool drawing = false;
byte hue = 0;

uint16_t rainbow(byte h) {
  if (h < 85) return Screen.color565(255 - h * 3, h * 3, 0);
  if (h < 170) return Screen.color565(0, 255 - (h - 85) * 3, (h - 85) * 3);
  return Screen.color565((h - 170) * 3, 0, 255 - (h - 170) * 3);
}

void setup() {
  Screen.setTextSize(3);
  Screen.printCentered("Draw!", 168);
}

void loop() {
  if (digitalRead(BUTTON_TOP) == HIGH) {
    Screen.fillScreen(COLOR_BLACK);
  }
  if (!Screen.touched()) {
    drawing = false;
    delay(10);
    return;
  }
  int x = Screen.touchX(), y = Screen.touchY();
  if (!drawing) {
    lastX = x;
    lastY = y;
    drawing = true;
  }
  int steps = max(max(abs(x - lastX), abs(y - lastY)) / 3, 1);
  for (int i = 1; i <= steps; i++) {
    Screen.fillCircle(lastX + (x - lastX) * i / steps, lastY + (y - lastY) * i / steps, 8, rainbow(hue));
  }
  hue += 2;
  lastX = x;
  lastY = y;
}
