// Draws spiral patterns, one after another. Tap to skip to the next one.

const int OUTER = 170;
int inner;
float pen, angle, lastAngle;
uint16_t color;

int common(int a, int b) {
  return b == 0 ? a : common(b, a % b);
}

void newPattern() {
  do {
    inner = random(5, 27) * 5;
  } while (inner / common(OUTER, inner) < 5);
  pen = inner * random(60, 101) / 100.0;
  angle = 0;
  lastAngle = TWO_PI * inner / common(OUTER, inner);
  color = Screen.color565(random(80, 256), random(80, 256), random(80, 256));
  Screen.fillScreen(COLOR_BLACK);
}

int pointX(float a) {
  return 180 + (OUTER - inner) * cos(a) + pen * cos(a * (OUTER - inner) / inner);
}

int pointY(float a) {
  return 180 + (OUTER - inner) * sin(a) - pen * sin(a * (OUTER - inner) / inner);
}

void setup() {
  randomSeed(micros());
  newPattern();
}

void loop() {
  for (int i = 0; i < 8 && angle < lastAngle; i++) {
    float next = angle + 0.05;
    int x0 = pointX(angle), y0 = pointY(angle), x1 = pointX(next), y1 = pointY(next);
    Screen.drawLine(x0, y0, x1, y1, color);
    Screen.drawLine(x0 + 1, y0, x1 + 1, y1, color);
    angle = next;
  }
  if (angle >= lastAngle) {
    delay(1500);
    newPattern();
  }
  if (Screen.touched()) {
    while (Screen.touched()) {
      delay(10);
    }
    newPattern();
  }
  delay(10);
}
