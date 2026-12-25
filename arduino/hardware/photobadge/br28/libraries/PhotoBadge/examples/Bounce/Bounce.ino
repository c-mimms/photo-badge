// Balls that bounce off the round edge of the screen.

const int BALLS = 12;
float x[BALLS], y[BALLS], dx[BALLS], dy[BALLS];
uint16_t color[BALLS];

void setup() {
  randomSeed(micros());
  for (int i = 0; i < BALLS; i++) {
    x[i] = random(120, 240);
    y[i] = random(120, 240);
    dx[i] = random(-50, 50) / 10.0;
    dy[i] = random(-50, 50) / 10.0;
    color[i] = Screen.color565(random(80, 256), random(80, 256), random(80, 256));
  }
}

void loop() {
  Screen.fillScreen(COLOR_BLACK);
  for (int i = 0; i < BALLS; i++) {
    x[i] += dx[i];
    y[i] += dy[i];
    float nx = x[i] - 180, ny = y[i] - 180;
    float far = sqrt(nx * nx + ny * ny);
    float outward = dx[i] * nx + dy[i] * ny;
    if (far > 164 && outward > 0) {
      dx[i] -= 2 * outward * nx / (far * far);
      dy[i] -= 2 * outward * ny / (far * far);
    }
    Screen.fillCircle(x[i], y[i], 16, color[i]);
  }
}
