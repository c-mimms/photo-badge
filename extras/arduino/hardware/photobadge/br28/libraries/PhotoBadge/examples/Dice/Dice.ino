// Two dice. Tap the screen to roll them.

int first = 3, second = 4;

void drawDie(int x, int number) {
  Screen.fillRoundRect(x, 110, 110, 110, 18, COLOR_WHITE);
  int left = x + 27, middle = x + 55, right = x + 83;
  if (number % 2 == 1) {
    Screen.fillCircle(middle, 165, 10, COLOR_BLACK);
  }
  if (number >= 2) {
    Screen.fillCircle(left, 137, 10, COLOR_BLACK);
    Screen.fillCircle(right, 193, 10, COLOR_BLACK);
  }
  if (number >= 4) {
    Screen.fillCircle(right, 137, 10, COLOR_BLACK);
    Screen.fillCircle(left, 193, 10, COLOR_BLACK);
  }
  if (number == 6) {
    Screen.fillCircle(left, 165, 10, COLOR_BLACK);
    Screen.fillCircle(right, 165, 10, COLOR_BLACK);
  }
}

void drawDice() {
  Screen.fillScreen(COLOR_RED);
  drawDie(60, first);
  drawDie(190, second);
}

void drawTotal() {
  Screen.setTextSize(5);
  Screen.printCentered(String(first + second), 255);
}

void setup() {
  randomSeed(micros());
  drawDice();
  drawTotal();
}

void loop() {
  if (Screen.touched()) {
    for (int wait = 30; wait < 200; wait += 15) {
      first = random(1, 7);
      second = random(1, 7);
      drawDice();
      delay(wait);
    }
    drawTotal();
  }
  delay(20);
}
