// A name tag inside a turning rainbow. Change the name in the code, or type one while it runs.

String name = "ROBIN";

uint16_t rainbow(int step) {
  float angle = step * TWO_PI / 24;
  return Screen.color565(128 + 127 * sin(angle), 128 + 127 * sin(angle + 2.1), 128 + 127 * sin(angle + 4.2));
}

void setup() {
  Serial.println("Type a name and press Enter.");
}

void loop() {
  if (Serial.available()) {
    String typed = Serial.readStringUntil('\n');
    typed.trim();
    if (typed.length() > 0) {
      name = typed;
    }
  }

  Screen.fillScreen(COLOR_BLACK);
  int turn = millis() / 80;
  for (int i = 0; i < 24; i++) {
    float angle = i * TWO_PI / 24;
    Screen.fillCircle(180 + 158 * cos(angle), 180 + 158 * sin(angle), 14, rainbow(i + turn));
  }

  Screen.setTextColor(COLOR_WHITE);
  Screen.setTextSize(3);
  Screen.printCentered("HELLO, I AM", 100);
  int size = constrain(260 / (6 * (int)name.length()), 1, 8);
  Screen.setTextSize(size);
  Screen.printCentered(name, 190 - 4 * size);
  delay(20);
}
