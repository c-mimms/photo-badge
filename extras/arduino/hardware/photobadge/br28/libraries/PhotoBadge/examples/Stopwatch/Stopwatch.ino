// A stopwatch. Tap to start and stop. The top button sets it back to zero.

bool running = false;
bool touchedBefore = false;
unsigned long startedAt = 0;
unsigned long counted = 0;

void setup() {
}

void loop() {
  bool touched = Screen.touched();
  if (touched && !touchedBefore) {
    if (running) {
      counted += millis() - startedAt;
    } else {
      startedAt = millis();
    }
    running = !running;
  }
  touchedBefore = touched;

  if (digitalRead(BUTTON_TOP) == HIGH) {
    running = false;
    counted = 0;
  }

  unsigned long total = counted;
  if (running) {
    total += millis() - startedAt;
  }
  char text[16];
  sprintf(text, "%lu:%02lu.%lu", total / 60000, total / 1000 % 60, total / 100 % 10);

  Screen.fillScreen(COLOR_BLACK);
  Screen.drawCircle(180, 180, 160, COLOR_GRAY);
  float angle = total % 60000 * TWO_PI / 60000 - HALF_PI;
  Screen.fillCircle(180 + 160 * cos(angle), 180 + 160 * sin(angle), 12, running ? COLOR_GREEN : COLOR_RED);
  Screen.setTextSize(6);
  Screen.printCentered(text, 156);
  Screen.setTextSize(2);
  Screen.printCentered(running ? "Tap to stop" : "Tap to start", 240);
  delay(20);
}
