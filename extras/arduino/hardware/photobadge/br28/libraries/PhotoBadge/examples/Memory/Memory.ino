// A memory game. Watch the circles light up, then tap them in the same order.

const int LONGEST = 100;
const int padX[] = {180, 285, 180, 75};
const int padY[] = {75, 180, 285, 180};
const uint16_t bright[] = {COLOR_RED, COLOR_GREEN, COLOR_YELLOW, COLOR_CYAN};
const uint16_t dark[] = {Screen.color565(80, 0, 0), Screen.color565(0, 70, 0), Screen.color565(80, 70, 0), Screen.color565(0, 60, 80)};
int order[LONGEST];
int steps = 0;

void drawPad(int pad, bool lit) {
  Screen.fillCircle(padX[pad], padY[pad], 55, lit ? bright[pad] : dark[pad]);
}

void message(String text) {
  Screen.fillRect(132, 160, 96, 40, COLOR_BLACK);
  Screen.setTextSize(3);
  Screen.printCentered(text, 168);
}

void flash(int pad, int ms) {
  drawPad(pad, true);
  delay(ms);
  drawPad(pad, false);
  delay(120);
}

int waitForPad() {
  for (;;) {
    if (Screen.touched()) {
      for (int pad = 0; pad < 4; pad++) {
        if (sq(Screen.touchX() - padX[pad]) + sq(Screen.touchY() - padY[pad]) < sq(60)) {
          drawPad(pad, true);
          while (Screen.touched()) {
            delay(10);
          }
          drawPad(pad, false);
          return pad;
        }
      }
    }
    delay(10);
  }
}

void setup() {
  randomSeed(micros());
  Screen.fillScreen(COLOR_BLACK);
  for (int pad = 0; pad < 4; pad++) {
    drawPad(pad, false);
  }
}

void loop() {
  if (steps == LONGEST) {
    steps = 0;
  }
  order[steps++] = random(4);

  message("WATCH");
  delay(700);
  for (int i = 0; i < steps; i++) {
    flash(order[i], 400);
  }

  message("TAP");
  for (int i = 0; i < steps; i++) {
    if (waitForPad() != order[i]) {
      message("OOPS");
      for (int n = 0; n < 3; n++) {
        flash(order[i], 200);
      }
      delay(600);
      message(String(steps - 1));
      delay(1500);
      steps = 0;
      return;
    }
  }
  message("YES!");
  delay(600);
}
