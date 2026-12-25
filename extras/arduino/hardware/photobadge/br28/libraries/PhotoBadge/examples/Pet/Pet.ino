// A pet that hatches from an egg. Feed it, play with it, pat it and put it to bed. It grows when you care for it.

enum Doing { EGG, IDLE, EATING, PLAYING, SLEEPING };

const int ICON_Y = 292;
const int ICON_X[] = {112, 180, 248};
const uint16_t WATER = Screen.color565(126, 205, 226);
const uint16_t GLOW = Screen.color565(160, 224, 238);
const uint16_t NIGHT = Screen.color565(44, 52, 104);
const uint16_t NIGHT_GLOW = Screen.color565(62, 72, 132);
const uint16_t SAND = Screen.color565(250, 226, 178);
const uint16_t NIGHT_SAND = Screen.color565(108, 104, 146);
const uint16_t LINE = Screen.color565(112, 50, 82);
const uint16_t SKIN = Screen.color565(255, 188, 208);
const uint16_t SKIN_SHADE = Screen.color565(246, 158, 188);
const uint16_t SKIN_LIGHT = Screen.color565(255, 222, 232);
const uint16_t GILL = Screen.color565(244, 96, 130);
const uint16_t BLUSH = Screen.color565(255, 136, 164);
const uint16_t EYE = Screen.color565(58, 26, 54);
const uint16_t EYE_GLOW = Screen.color565(150, 78, 140);
const uint16_t BERRY = Screen.color565(238, 62, 84);
const uint16_t LEAF = Screen.color565(92, 184, 104);
const uint16_t SUN = Screen.color565(255, 214, 92);
const uint16_t SHELL = Screen.color565(255, 246, 228);
const uint16_t SHELL_SHADE = Screen.color565(240, 222, 200);

Doing doing = EGG;
unsigned long doingSince = 0, lastTick = 0, lastTouch = 0;
float food = 70, fun = 70, energy = 90, care = 0;
int cracks = 0;
float lookX = 0, lookY = 0, aimX = 0, aimY = 0;
float hearts = 0;
bool wasPressed = false;

// The body behaves like a spring: positive is short and wide, negative is tall and thin.
float squash = 0, squashSpeed = 0;

// Where the pet stands, and how big it is drawn.
float petX = 180, petY = 252, wide = 1, tall = 1;

void begin(Doing next) {
  doing = next;
  doingSince = millis();
}

float add(float value, float change) {
  return constrain(value + change, 0, 100);
}

float wave(float period, float shift = 0) {
  return sinf(fmodf(millis() / period + shift, 2 * PI));
}

// Mixes a color with what is already on the screen, for soft edges.
void blend(int x, int y, uint16_t color, float cover) {
  int part = cover * 4 + 0.5f;
  if (part <= 0) {
    return;
  }
  if (part >= 4) {
    Screen.drawPixel(x, y, color);
    return;
  }
  uint16_t old = Screen.getPixel(x, y);
  int r = ((old >> 11) * (4 - part) + (color >> 11) * part) / 4;
  int g = ((old >> 5 & 63) * (4 - part) + (color >> 5 & 63) * part) / 4;
  int b = ((old & 31) * (4 - part) + (color & 31) * part) / 4;
  Screen.drawPixel(x, y, r << 11 | g << 5 | b);
}

float halfWidth(float y, float rx, float ry) {
  float in = 1 - y * y / (ry * ry);
  return in > 0 ? rx * sqrtf(in) : 0;
}

void oval(float x, float y, float rx, float ry, uint16_t color) {
  if (rx < 1 || ry < 1) {
    return;
  }
  for (int row = max(0, int(y - ry - 1)); row <= min(359, int(y + ry + 1)); row++) {
    float off = fabsf(row - y);
    float outer = halfWidth(max(off - 0.5f, 0.0f), rx, ry) + 0.5f;
    float inner = off + 0.5f < ry ? halfWidth(off + 0.5f, rx, ry) - 0.5f : 0;
    int solidLeft = ceilf(x - inner), solidRight = floorf(x + inner);
    if (off - 0.5f >= ry) {
      continue;
    }
    if (solidRight >= solidLeft) {
      Screen.drawFastHLine(solidLeft, row, solidRight - solidLeft + 1, color);
    }
    float edge = max(outer - inner, 1.0f);
    float fade = min(1.0f, ry + 0.5f - off);
    for (int column = max(0, int(x - outer)); column < solidLeft; column++) {
      blend(column, row, color, fade * (outer - (x - column)) / edge);
    }
    for (int column = max(solidLeft, solidRight + 1); column <= min(359, int(x + outer) + 1); column++) {
      blend(column, row, color, fade * (outer - (column - x)) / edge);
    }
  }
}

// A round-ended line that goes from one thickness to another.
void limb(float x0, float y0, float r0, float x1, float y1, float r1, uint16_t color) {
  float dx = x1 - x0, dy = y1 - y0, length = max(dx * dx + dy * dy, 0.01f), r = max(r0, r1) + 1;
  for (int y = max(0, int(min(y0, y1) - r)); y <= min(359, int(max(y0, y1) + r)); y++) {
    for (int x = max(0, int(min(x0, x1) - r)); x <= min(359, int(max(x0, x1) + r)); x++) {
      float along = constrain(((x - x0) * dx + (y - y0) * dy) / length, 0.0f, 1.0f);
      float ox = x - x0 - along * dx, oy = y - y0 - along * dy;
      float reach = r0 + (r1 - r0) * along + 0.5f, far = ox * ox + oy * oy;
      if (far < reach * reach) {
        blend(x, y, color, reach - sqrtf(far));
      }
    }
  }
}

// Half a circle. Up is 1 for a hill and -1 for a smile.
void arc(float x, float y, float radius, float thick, int up, uint16_t color) {
  float lastX = 0, lastY = 0;
  for (int i = 0; i <= 6; i++) {
    float turn = PI * (0.1f + i * 0.8f / 6);
    float nextX = x - radius * cosf(turn), nextY = y - up * radius * sinf(turn);
    if (i > 0) {
      limb(lastX, lastY, thick, nextX, nextY, thick, color);
    }
    lastX = nextX;
    lastY = nextY;
  }
}

void outlinedOval(float x, float y, float rx, float ry, uint16_t color) {
  oval(x, y, rx + 3, ry + 3, LINE);
  oval(x, y, rx, ry, color);
}

void outlinedLimb(float x0, float y0, float r0, float x1, float y1, float r1, uint16_t color) {
  limb(x0, y0, r0 + 3, x1, y1, r1 + 3, LINE);
  limb(x0, y0, r0, x1, y1, r1, color);
}

void heart(float x, float y, float size, uint16_t color) {
  for (int side = -1; side <= 1; side += 2) {
    limb(x + side * size * 0.5f, y, size * 0.55f, x, y + size * 0.8f, size * 0.2f, color);
  }
}

void berry(float x, float y, float size) {
  outlinedLimb(x, y - size * 0.2f, size * 0.7f, x, y + size * 0.55f, size * 0.3f, BERRY);
  for (int i = -1; i <= 1; i++) {
    limb(x, y - size * 0.8f, 2, x + i * size * 0.5f, y - size * 0.65f, size * 0.17f, LEAF);
    oval(x + i * size * 0.35f, y + (i ? -0.1f : 0.3f) * size, 1.3f, 1.8f, SUN);
  }
}

void ball(float x, float y, float size, float turn) {
  outlinedOval(x, y, size, size, SHELL);
  for (int i = 0; i < 3; i++) {
    float angle = turn + i * 2 * PI / 3;
    limb(x, y, 1, x + size * 0.62f * cosf(angle), y + size * 0.62f * sinf(angle), size * 0.33f, i == 0 ? BERRY : i == 1 ? SUN : WATER);
  }
  oval(x, y, size * 0.2f, size * 0.2f, SHELL);
}

void moon(float x, float y, float size, uint16_t behind) {
  oval(x, y, size, size, SUN);
  oval(x + size * 0.5f, y - size * 0.3f, size * 0.8f, size * 0.8f, behind);
}

void icon(int which, float x, float y, float size, uint16_t behind) {
  if (which == 0) {
    berry(x, y, size);
  } else if (which == 1) {
    ball(x, y, size * 0.85f, 0.5f);
  } else {
    moon(x, y, size, behind);
  }
}

// 0 is a baby, 1 is a child and 2 is grown up.
int age() {
  return care < 40 ? 0 : care < 120 ? 1 : 2;
}

// These turn a place on the pet, with its feet at 0, into a place on the screen.
float atX(float x) { return petX + x * wide; }
float atY(float y) { return petY - y * tall; }

void part(float x, float y, float rx, float ry, uint16_t color) {
  oval(atX(x), atY(y), rx * wide, ry * tall, color);
}

void outlinedPart(float x, float y, float rx, float ry, uint16_t color) {
  outlinedOval(atX(x), atY(y), rx * wide, ry * tall, color);
}

void drawGills() {
  const float LONG[] = {24, 31, 38};
  for (int side = -1; side <= 1; side += 2) {
    for (int i = 0; i < 3; i++) {
      float angle = 0.95f - i * 0.55f + 0.09f * wave(330, i * 0.9f + side);
      float fromX = 58 * cosf(angle), fromY = 88 + 44 * sinf(angle);
      float reach = LONG[age()] * (i == 1 ? 1.15f : 1);
      float toX = fromX + reach * cosf(angle), toY = fromY + reach * sinf(angle);
      outlinedLimb(atX(side * fromX), atY(fromY), 10 * wide, atX(side * toX), atY(toY), 6 * wide, GILL);
      limb(atX(side * fromX), atY(fromY), 4 * wide, atX(side * toX), atY(toY), 2 * wide, BLUSH);
    }
  }
}

void drawEyes(bool closed, bool joyful) {
  for (int side = -1; side <= 1; side += 2) {
    float x = side * 36 + lookX * 4, y = 86 - lookY * 3;
    if (joyful || closed) {
      arc(atX(x), atY(y) + (joyful ? 5 : -5) * tall, 11 * wide, 2.6f, joyful ? 1 : -1, EYE);
    } else {
      part(x, y, 13, 16, EYE);
      part(x, y - 8, 8, 6, EYE_GLOW);
      part(x - 4 + lookX * 2, y + 6, 5.5f, 6, COLOR_WHITE);
      part(x + 5 + lookX * 2, y - 6, 2.6f, 2.6f, COLOR_WHITE);
    }
  }
}

void drawMouth(float open, bool happy) {
  float x = atX(lookX * 4), y = atY(70);
  if (open > 0) {
    oval(x, y + 3, 11 * wide, 3 + 11 * open, LINE);
    oval(x, y + 5 + 5 * open, 7 * wide, 1 + 5 * open, BLUSH);
  } else if (happy) {
    arc(x - 5.5f * wide, y - 2, 5.5f * wide, 1.8f, -1, EYE);
    arc(x + 5.5f * wide, y - 2, 5.5f * wide, 1.8f, -1, EYE);
  } else {
    arc(x, y + 5, 7 * wide, 1.8f, 1, EYE);
  }
}

void drawFlower(float x, float y) {
  for (int i = 0; i < 5; i++) {
    float angle = i * 2 * PI / 5 + 0.1f * wave(600);
    outlinedOval(x + 10 * cosf(angle), y + 10 * sinf(angle), 7, 7, SHELL);
  }
  for (int i = 0; i < 5; i++) {
    float angle = i * 2 * PI / 5 + 0.1f * wave(600);
    oval(x + 9 * cosf(angle), y + 9 * sinf(angle), 7, 7, SHELL);
  }
  oval(x, y, 6, 6, SUN);
}

void drawPet(bool closed, bool joyful, float open, bool happy, float arms) {
  float wag = wave(joyful ? 110 : 420);
  outlinedLimb(atX(18), atY(16), 13 * wide, atX(56), atY(20 + 8 * wag), 6 * wide, SKIN_SHADE);
  drawGills();
  for (int side = -1; side <= 1; side += 2) {
    outlinedPart(side * 17, 5, 12, 7, SKIN_SHADE);
  }
  outlinedPart(0, 26, 31, 27, SKIN);
  part(0, 22, 20, 19, SKIN_LIGHT);
  for (int side = -1; side <= 1; side += 2) {
    outlinedLimb(atX(side * 25), atY(34), 7 * wide, atX(side * (37 + 5 * arms)), atY(22 + 26 * arms), 6 * wide, SKIN);
  }
  outlinedPart(0, 86, 72, 50, SKIN_SHADE);
  part(0, 89, 71, 46, SKIN);
  part(-26, 121, 20, 7, SKIN_LIGHT);
  part(-54, 66, 12, 7, BLUSH);
  part(54, 66, 12, 7, BLUSH);
  drawEyes(closed, joyful);
  drawMouth(open, happy);
  if (age() == 2) {
    drawFlower(atX(38), atY(128));
  }
}

void drawScene(bool night) {
  Screen.fillScreen(night ? NIGHT : WATER);
  oval(180, 150, 150, 135, night ? NIGHT_GLOW : GLOW);
  for (int side = -1; side <= 1; side += 2) {
    for (int i = 0; i < 2; i++) {
      float x = 180 + side * (128 + i * 22), sway = 9 * wave(900, i + side);
      uint16_t color = night ? Screen.color565(50, 92, 118) : LEAF;
      limb(x, 270, 8, x + sway * 0.4f, 225 + i * 12, 7, color);
      limb(x + sway * 0.4f, 225 + i * 12, 7, x + sway, 185 + i * 22, 3, color);
    }
  }
  oval(180, 350, 250, 108, night ? NIGHT_SAND : SAND);
  for (int i = 0; i < 5; i++) {
    float rise = fmodf(millis() / 22.0f + i * 73, 300);
    float x = 60 + i * 60 + 6 * wave(500, i * 2);
    oval(x, 270 - rise, 4 + i % 3 * 2, 4 + i % 3 * 2, night ? NIGHT : COLOR_WHITE);
    oval(x, 270 - rise, 2.5f + i % 3 * 2, 2.5f + i % 3 * 2, night ? NIGHT_GLOW : GLOW);
  }
}

void drawIcons() {
  for (int i = 0; i < 3; i++) {
    float level = i == 0 ? food : i == 1 ? fun : energy;
    float left = ICON_X[i] - 17;
    outlinedOval(ICON_X[i], ICON_Y, 23, 23, SHELL);
    icon(i, ICON_X[i], ICON_Y, 14, SHELL);
    limb(left, ICON_Y + 34, 6, left + 34, ICON_Y + 34, 6, LINE);
    limb(left, ICON_Y + 34, 3.5f, left + 34 * level / 100, ICON_Y + 34, 3.5f, level < 25 ? BERRY : LEAF);
  }
}

// The pet thinks of what it needs most. -1 means that it is content.
int wish() {
  return food < 25 ? 0 : energy < 25 ? 2 : fun < 25 ? 1 : -1;
}

void drawThought(int which) {
  float bob = 3 * wave(500);
  outlinedOval(262, 118, 4, 4, SHELL);
  outlinedOval(272, 101, 6, 6, SHELL);
  outlinedOval(272, 64 + bob, 28, 25, SHELL);
  icon(which, 272, 65 + bob, 16, SHELL);
}

void drawEgg() {
  float since = millis() - doingSince;
  float lean = since < 500 && cracks ? 9 * wave(45) * (1 - since / 500) : 2 * wave(300);
  oval(180, 252, 62, 9, Screen.color565(224, 194, 150));
  outlinedOval(180 + lean, 175, 62, 76, SHELL_SHADE);
  oval(178 + lean, 171, 58, 70, SHELL);
  const int SPOTS[][3] = {{-30, 40, 11}, {28, 48, 8}, {38, 8, 10}, {-40, -8, 7}, {4, 58, 6}};
  for (const auto &spot : SPOTS) {
    oval(180 + lean + spot[0], 175 + spot[1], spot[2], spot[2], SKIN);
  }
  oval(156 + lean, 124, 9, 14, COLOR_WHITE);
  if (cracks == 3) {
    petX = 180 + lean;
    petY = 256;
    wide = tall = 0.85f;
    oval(180 + lean, 183, 50, 24, LINE);
    oval(180 + lean, 185, 46, 20, SKIN);
    drawEyes(millis() % 1800 < 150, false);
  } else {
    for (int i = 0; i < cracks * 4; i++) {
      int x = 180 + lean - cracks * 24 + i * 12, up = i % 2 ? 8 : -8;
      limb(x, 165 + up, 1.6f, x + 12, 165 - up, 1.6f, LINE);
    }
  }
  Screen.setTextSize(2);
  Screen.setTextColor(LINE);
  Screen.printCentered("Tap the egg", 296);
}

void drawSparkles(float age) {
  for (int i = 0; i < 8; i++) {
    float angle = i * PI / 4, far = 60 + 100 * age, size = 9 * (1 - age);
    limb(180 + far * cosf(angle), 165 + far * sinf(angle), size, 180 + (far + 14) * cosf(angle), 165 + (far + 14) * sinf(angle), size * 0.4f, i % 2 ? SHELL : SUN);
  }
}

// The finger, or the buttons: top is food, middle is play, bottom is bed.
void handleInput() {
  bool touched = Screen.touched();
  bool top = digitalRead(BUTTON_TOP), middle = digitalRead(BUTTON_UP), bottom = digitalRead(BUTTON_DOWN);
  bool pressed = touched || top || middle || bottom;
  if (touched) {
    aimX = constrain((Screen.touchX() - 180) / 90.0f, -1.0f, 1.0f);
    aimY = constrain((Screen.touchY() - 160) / 90.0f, -1.0f, 1.0f);
  }
  bool fresh = pressed && !wasPressed;
  wasPressed = pressed;
  if (!fresh) {
    return;
  }
  lastTouch = millis();
  squashSpeed += 0.07f;

  if (doing == EGG) {
    cracks++;
    begin(cracks == 4 ? IDLE : EGG);
    return;
  }
  if (doing == EATING || doing == PLAYING) {
    return;
  }
  bool icons = touched && Screen.touchY() > ICON_Y - 32;
  int icon = Screen.touchX() < 146 ? 0 : Screen.touchX() < 214 ? 1 : 2;
  if (top || (icons && icon == 0)) {
    begin(EATING);
  } else if (middle || (icons && icon == 1)) {
    begin(PLAYING);
  } else if (bottom || (icons && icon == 2)) {
    begin(doing == SLEEPING ? IDLE : SLEEPING);
  } else if (doing == SLEEPING) {
    begin(IDLE);
  } else {
    hearts = 1;
    fun = add(fun, 4);
    care += 1;
  }
}

// Runs once a second. A full pet gets hungry in about 8 minutes.
void live() {
  if (doing == EGG) {
    return;
  }
  food = add(food, -0.2);
  fun = add(fun, doing == SLEEPING ? 0 : -0.25);
  energy = add(energy, doing == SLEEPING ? 2 : -0.1);
  if (doing == SLEEPING && energy == 100) {
    begin(IDLE);
  } else if (doing == IDLE && energy < 5) {
    begin(SLEEPING);
  }
}

void finishDoing() {
  if (doing == EATING) {
    food = add(food, 30);
  } else {
    fun = add(fun, 30);
    energy = add(energy, -6);
  }
  care += 8;
  hearts = 1;
  squashSpeed += 0.05f;
  begin(IDLE);
}

void setup() {
  randomSeed(micros());
}

void loop() {
  handleInput();
  if (millis() - lastTick > 1000) {
    lastTick = millis();
    live();
  }
  bool night = doing == SLEEPING;
  Screen.brightness(night || millis() - lastTouch > 60000 ? 60 : 255);
  drawScene(night);
  if (doing == EGG) {
    drawEgg();
    delay(20);
    return;
  }

  float progress = (millis() - doingSince) / 2600.0f;
  bool closed = night || millis() % 3700 < 130;
  bool joyful = hearts > 0 || doing == PLAYING;
  float open = 0, arms = 0.1f + 0.1f * wave(700), jump = 0, sway = 0;
  if (doing == IDLE) {
    sway = 7 * wave(1100);
    if (!Screen.touched() && millis() - lastTouch > 1500) {
      aimX = wave(1700);
      aimY = 0;
    }
    if (joyful) {
      arms = 1;
    }
  } else if (doing == PLAYING) {
    jump = fabsf(sinf(progress * PI * 4));
    arms = jump;
    if (jump < 0.15f) {
      squash = 0.13f;
    }
  } else if (doing == EATING) {
    aimX = 0;
    aimY = progress < 0.3f ? -1 : 0;
    open = progress < 0.35f ? min(progress * 4, 1.0f) : max(0.0f, 0.45f * wave(70));
    arms = 0.8f;
  }
  lookX += (aimX - lookX) * 0.25f;
  lookY += (aimY - lookY) * 0.25f;
  squashSpeed = (squashSpeed - squash * 0.35f) * 0.8f;
  squash += squashSpeed;

  const float GROWTH[] = {0.98f, 1.1f, 1.2f};
  float breath = 0.018f * wave(night ? 750 : 420);
  float stretch = squash + breath - 0.06f * jump;
  petX = 180 + sway;
  petY = 254 - 34 * jump;
  wide = GROWTH[age()] * (1 + stretch);
  tall = GROWTH[age()] * (1 - stretch);

  oval(petX, 255, 58 - 20 * jump, 8, night ? Screen.color565(84, 82, 124) : Screen.color565(224, 194, 150));
  bool happy = wish() < 0 || doing != IDLE;
  drawPet(closed, joyful, open, happy, arms);

  if (cracks == 4 && millis() - doingSince < 700 && care == 0 && doing == IDLE) {
    drawSparkles((millis() - doingSince) / 700.0f);
  }
  if (doing == EATING && progress < 0.75f) {
    float eaten = max(progress - 0.35f, 0.0f) * 2.5f;
    berry(180, min(20 + progress * 420, atY(66)), 20 * (1 - eaten) + 2);
  } else if (doing == PLAYING) {
    ball(180 + 26 * sinf(progress * PI * 4), 48 - 22 * fabsf(cosf(progress * PI * 4)), 19, progress * 9);
  } else if (night) {
    float bubble = 7 + 6 * wave(750);
    oval(atX(16), atY(66), bubble + 1.5f, bubble + 1.5f, COLOR_WHITE);
    oval(atX(16), atY(66), bubble, bubble, GLOW);
    Screen.setTextColor(COLOR_WHITE);
    for (int i = 0; i < 3; i++) {
      float rise = fmodf(millis() / 26.0f + i * 34, 102);
      Screen.setTextSize(1 + rise / 34);
      Screen.setCursor(258 + rise / 4, 118 - rise * 0.8f);
      Screen.print("z");
    }
  }
  if (hearts > 0) {
    for (int i = -1; i <= 1; i++) {
      heart(petX + i * (46 + 24 * (1 - hearts)), 26 + 52 * hearts + 14 * abs(i), 6 + 10 * sinf(hearts * PI), GILL);
    }
    hearts -= 0.045f;
  }
  if (doing == IDLE && hearts <= 0 && wish() >= 0) {
    drawThought(wish());
  }
  drawIcons();
  if ((doing == EATING || doing == PLAYING) && progress >= 1) {
    finishDoing();
  }
  delay(20);
}
