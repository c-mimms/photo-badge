// Tap anywhere for a firework. It also starts one by itself now and then.

const int BURSTS = 6, SPARKS = 36, LIFE = 45;

struct Burst {
  int age;
  int red, green, blue;
  float x[SPARKS], y[SPARKS], dx[SPARKS], dy[SPARKS];
};

Burst bursts[BURSTS];
int nextBurst = 0;
unsigned long lastBurst = 0;
bool touchedBefore = false;

void explode(int x, int y) {
  Burst &b = bursts[nextBurst];
  nextBurst = (nextBurst + 1) % BURSTS;
  b.age = 0;
  float hue = random(628) / 100.0;
  b.red = 150 + 105 * sin(hue);
  b.green = 150 + 105 * sin(hue + 2.1);
  b.blue = 150 + 105 * sin(hue + 4.2);
  for (int i = 0; i < SPARKS; i++) {
    float angle = random(628) / 100.0;
    float speed = random(10, 60) / 10.0;
    b.x[i] = x;
    b.y[i] = y;
    b.dx[i] = cos(angle) * speed;
    b.dy[i] = sin(angle) * speed;
  }
  lastBurst = millis();
}

void setup() {
  randomSeed(micros());
  for (int i = 0; i < BURSTS; i++) {
    bursts[i].age = LIFE;
  }
}

void loop() {
  bool touched = Screen.touched();
  if (touched && !touchedBefore) {
    explode(Screen.touchX(), Screen.touchY());
  }
  touchedBefore = touched;
  if (millis() - lastBurst > 1500) {
    explode(random(100, 260), random(80, 200));
  }

  Screen.fillScreen(COLOR_BLACK);
  for (int n = 0; n < BURSTS; n++) {
    Burst &b = bursts[n];
    if (b.age >= LIFE) {
      continue;
    }
    b.age++;
    int left = min(2 * (LIFE - b.age), LIFE);
    uint16_t color = Screen.color565(b.red * left / LIFE, b.green * left / LIFE, b.blue * left / LIFE);
    for (int i = 0; i < SPARKS; i++) {
      b.x[i] += b.dx[i];
      b.y[i] += b.dy[i];
      b.dy[i] += 0.12;
      Screen.fillCircle(b.x[i], b.y[i], 5, color);
    }
  }
}
