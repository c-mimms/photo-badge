// A game. Move the basket with a finger and catch the falling balls. Three misses end it.

const int BASKET_Y = 290;
float ballX, ballY, speed;
int basketX = 180, score, misses;
uint16_t ballColor;

void newBall() {
  ballX = random(90, 271);
  ballY = 20;
  ballColor = Screen.color565(random(120, 256), random(120, 256), random(120, 256));
}

void newGame() {
  score = 0;
  misses = 0;
  speed = 3;
  newBall();
}

void gameOver() {
  Screen.setTextSize(4);
  Screen.printCentered("GAME OVER", 140);
  Screen.setTextSize(2);
  Screen.printCentered("Tap to play again", 200);
  delay(700);
  while (!Screen.touched()) {
    delay(20);
  }
  newGame();
}

void setup() {
  randomSeed(micros());
  newGame();
}

void loop() {
  if (Screen.touched()) {
    basketX = constrain(Screen.touchX(), 95, 265);
  }

  ballY += speed;
  if (ballY > BASKET_Y && ballY < BASKET_Y + 25 && abs(ballX - basketX) < 42) {
    score++;
    speed = min(speed + 0.3, 12.0);
    newBall();
  } else if (ballY > 370) {
    misses++;
    newBall();
  }

  Screen.fillScreen(COLOR_BLACK);
  Screen.fillCircle(ballX, ballY, 12, ballColor);
  Screen.fillRoundRect(basketX - 36, BASKET_Y, 72, 24, 8, COLOR_ORANGE);
  Screen.setTextSize(4);
  Screen.printCentered(String(score), 40);
  for (int i = 0; i < 3; i++) {
    Screen.fillCircle(156 + i * 24, 90, 6, i < misses ? COLOR_RED : COLOR_GRAY);
  }
  if (misses == 3) {
    gameOver();
  }
}
