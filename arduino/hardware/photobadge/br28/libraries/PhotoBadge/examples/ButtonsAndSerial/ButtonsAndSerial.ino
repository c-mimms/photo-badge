// Shows the buttons, and shows the text you type in the Serial Monitor.

const char *names[] = {"UP", "DOWN", "TOP"};
int before[3];

void setup() {
  Serial.begin(115200);
  Serial.println("Type a line and press Enter.");
  Screen.setTextSize(3);
  Screen.printCentered("Hello", 60);
}

void loop() {
  for (int i = 0; i < 3; i++) {
    int now = digitalRead(BUTTON_UP + i);
    Screen.fillCircle(100 + i * 80, 260, 25, now ? COLOR_GREEN : COLOR_GRAY);
    if (now != before[i]) {
      Serial.print(names[i]);
      Serial.println(now ? " pressed" : " released");
      before[i] = now;
    }
  }
  if (Serial.available()) {
    String line = Serial.readStringUntil('\n');
    line.trim();
    Screen.fillRect(0, 150, 360, 30, COLOR_BLACK);
    Screen.printCentered(line, 150);
    Serial.println("Showing: " + line);
  }
  delay(20);
}
