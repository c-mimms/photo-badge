// Find your phone by hot and cold. Needs the Photo Badge app on the phone. Tap to make the phone ring.

const char *WORDS[] = {"FREEZING", "COLD", "COOL", "WARM", "HOT", "BURNING"};
const uint16_t COLORS[] = {Screen.color565(50, 80, 230), Screen.color565(40, 130, 220), Screen.color565(0, 150, 150),
                           Screen.color565(190, 130, 0), Screen.color565(230, 90, 0), Screen.color565(225, 20, 20)};
const int NEAR = -45, FAR = -90;

float strength = FAR, before = FAR;
bool heard = false, wantRing = false, wasTouched = false;
unsigned long lastAsk = 0, lastAnswer = 0, lastCompare = 0;
const char *change = "";

// The phone answers with the signal strength, for example -63. It adds an F after someone taps Found on it.
void readAnswer() {
  String answer = Serial.readStringUntil('\n');
  int signal = answer.toInt();
  if (answer.indexOf("F") >= 0) {
    wantRing = false;
  }
  if (signal >= 0) {
    return;
  }
  strength = heard ? strength + (signal - strength) * 0.3 : signal;
  if (!heard) {
    before = strength;
    change = "";
  }
  heard = true;
  lastAnswer = millis();
}

void compare() {
  if (strength > before + 3) {
    change = "Warmer";
  } else if (strength < before - 3) {
    change = "Colder";
  } else {
    change = "";
  }
  before = strength;
  lastCompare = millis();
}

void drawRing(float heat, uint16_t color) {
  for (int i = 0; i < 40; i++) {
    float angle = (i + 0.5) * TWO_PI / 40 + HALF_PI;
    bool lit = i < heat * 40;
    Screen.fillCircle(180 + 163 * cos(angle), 180 + 163 * sin(angle), lit ? 9 : 4, lit ? color : COLOR_GRAY);
  }
}

void setup() {
}

void loop() {
  if (Serial.available()) {
    readAnswer();
  }
  if (millis() - lastAnswer > 4000) {
    heard = false;
  }
  if (millis() - lastAsk > 300) {
    Serial.println(wantRing ? "FIND RING" : "FIND");
    lastAsk = millis();
  }
  if (millis() - lastCompare > 2500) {
    compare();
  }

  bool touched = Screen.touched();
  if (touched && !wasTouched) {
    wantRing = !wantRing;
  }
  wasTouched = touched;

  Screen.fillScreen(COLOR_BLACK);
  if (heard) {
    float heat = constrain((strength - FAR) / (NEAR - FAR), 0, 1);
    int step = min(int(heat * 6), 5);
    uint16_t color = COLORS[step];
    drawRing(heat, color);
    Screen.fillCircle(180, 180, 60 + 80 * heat, color);
    Screen.setTextSize(4);
    Screen.printCentered(WORDS[step], 150);
    Screen.setTextSize(3);
    Screen.printCentered(change, 196);
  } else {
    drawRing(0, COLOR_GRAY);
    Screen.setTextSize(3);
    Screen.printCentered("No phone yet", 130);
    Screen.setTextSize(2);
    Screen.printCentered("Walk around. The app", 180);
    Screen.printCentered("must be connected.", 204);
  }
  Screen.setTextSize(2);
  Screen.printCentered(wantRing ? "Ringing. Tap to stop." : "Tap to ring it", 268);
  delay(60);
}
