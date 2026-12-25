// The snake game. Tap the side you want it to turn to. Stay off the edge and off your own tail.

const int CELL = 20, CELLS = 18, LONGEST = CELLS * CELLS;
byte snakeX[LONGEST], snakeY[LONGEST];
int length, dx, dy, foodX, foodY;

bool inside(int x, int y) {
  return sq(x * CELL + CELL / 2 - 180) + sq(y * CELL + CELL / 2 - 180) < sq(166);
}

bool onSnake(int x, int y) {
  for (int i = 0; i < length; i++) {
    if (snakeX[i] == x && snakeY[i] == y) {
      return true;
    }
  }
  return false;
}

void drawCell(int x, int y, uint16_t color) {
  Screen.fillRoundRect(x * CELL + 1, y * CELL + 1, CELL - 2, CELL - 2, 5, color);
}

void newFood() {
  do {
    foodX = random(CELLS);
    foodY = random(CELLS);
  } while (!inside(foodX, foodY) || onSnake(foodX, foodY));
  drawCell(foodX, foodY, COLOR_RED);
}

void newGame() {
  Screen.fillScreen(Screen.color565(40, 40, 60));
  for (int y = 0; y < CELLS; y++) {
    for (int x = 0; x < CELLS; x++) {
      if (inside(x, y)) {
        Screen.fillRect(x * CELL, y * CELL, CELL, CELL, COLOR_BLACK);
      }
    }
  }
  length = 3;
  for (int i = 0; i < length; i++) {
    snakeX[i] = 9 - i;
    snakeY[i] = 9;
    drawCell(snakeX[i], snakeY[i], COLOR_GREEN);
  }
  dx = 1;
  dy = 0;
  newFood();
}

void gameOver() {
  Screen.setTextSize(4);
  Screen.printCentered("SCORE " + String(length - 3), 140);
  Screen.setTextSize(2);
  Screen.printCentered("Tap to play again", 200);
  delay(700);
  while (!Screen.touched()) {
    delay(20);
  }
  while (Screen.touched()) {
    delay(20);
  }
  newGame();
}

void setup() {
  randomSeed(micros());
  newGame();
}

void loop() {
  int turnX = dx, turnY = dy;
  unsigned long started = millis();
  while (millis() - started < 220) {
    if (Screen.touched()) {
      int awayX = Screen.touchX() - (snakeX[0] * CELL + CELL / 2);
      int awayY = Screen.touchY() - (snakeY[0] * CELL + CELL / 2);
      if (dx == 0) {
        turnX = awayX < 0 ? -1 : 1;
        turnY = 0;
      } else {
        turnX = 0;
        turnY = awayY < 0 ? -1 : 1;
      }
    }
    delay(10);
  }
  dx = turnX;
  dy = turnY;

  int x = snakeX[0] + dx, y = snakeY[0] + dy;
  if (!inside(x, y) || onSnake(x, y)) {
    gameOver();
    return;
  }
  bool ate = x == foodX && y == foodY;
  if (ate) {
    length++;
  } else {
    Screen.fillRect(snakeX[length - 1] * CELL, snakeY[length - 1] * CELL, CELL, CELL, COLOR_BLACK);
  }
  for (int i = length - 1; i > 0; i--) {
    snakeX[i] = snakeX[i - 1];
    snakeY[i] = snakeY[i - 1];
  }
  snakeX[0] = x;
  snakeY[0] = y;
  drawCell(x, y, COLOR_GREEN);
  if (ate) {
    newFood();
  }
}
