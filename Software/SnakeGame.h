#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace SnakeGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;

// 30x19 grid of 10x10px cells -> 300x190px
inline const int GRID_COLS = 30;
inline const int GRID_ROWS = 19;
inline const int CELL_SIZE = 10;
inline const int BOARD_X = 10;
inline const int BOARD_Y = 40;
inline const int MAX_LEN = GRID_COLS * GRID_ROWS;

struct Point { int col, row; };

enum FoodType { FOOD_APPLE = 0, FOOD_BERRY = 1, FOOD_PEPPER = 2, FOOD_GOLD = 3 };

inline const char* FOOD_NAMES[4] = { "APPLE", "BERRY", "PEPPER", "GOLD" };
inline const uint16_t FOOD_COLORS[4] = { TFT_RED, TFT_MAGENTA, TFT_ORANGE, TFT_YELLOW };
inline const int FOOD_GROWTH[4] = { 1, 2, 1, 3 };
inline const int FOOD_POINTS[4] = { 10, 25, 15, 50 };

inline const int COLOR_COUNT = 8;
inline const uint16_t SNAKE_COLORS[COLOR_COUNT] = {
  TFT_GREEN, TFT_CYAN, TFT_BLUE, TFT_MAGENTA, TFT_RED, TFT_ORANGE, TFT_YELLOW, TFT_WHITE
};
inline const char* SNAKE_COLOR_NAMES[COLOR_COUNT] = {
  "GREEN", "CYAN", "BLUE", "PURPLE", "RED", "ORANGE", "YELLOW", "WHITE"
};

// Menu options: 0=Snake Color, 1=Food Mode (0=MIXED, 1..4=specific)
inline int selectedMenuRow = 0;
inline int snakeColorIdx = 0;
inline int foodModeIdx = 0; // 0=MIXED, 1=APPLE, 2=BERRY, 3=PEPPER, 4=GOLD

inline Point snake[MAX_LEN];
inline int snakeLen = 4;
inline int dirX = 1, dirY = 0;
// 2-slot turn input buffer so quick double-turns never self-collide
inline int turnQ[2][2];
inline int turnQCount = 0;
inline int pendingGrowth = 0;

inline Point foodPos;
inline FoodType foodType = FOOD_APPLE;

inline int score = 0;
inline int foodsEaten = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;

inline unsigned long lastMoveMs = 0;
inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline unsigned long moveDelayMs = 175;
inline const unsigned long MIN_MOVE_MS = 70;
inline const unsigned long FRAME_MS = 33;
inline const unsigned long DEBOUNCE_MS = 140;

// ===================== INPUT =====================
inline void scanButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].pressed = !digitalRead(buttons[i].pin);
}
inline bool tapped(buttonName b) { return buttons[b].pressed && !buttons[b].lastPressed; }
inline void updateButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].lastPressed = buttons[i].pressed;
}

// ===================== HELPERS =====================
inline void loadBestScore() {
  unsigned long scores[HighScoreManager::MAX_SCORES];
  int cnt = HighScoreManager::loadScores("snake", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline bool snakeContains(int col, int row, bool includeTail) {
  int limit = includeTail ? snakeLen : snakeLen - 1;
  for (int i = 0; i < limit; i++) {
    if (snake[i].col == col && snake[i].row == row) return true;
  }
  return false;
}

inline void spawnFood() {
  int tries = 0;
  do {
    foodPos.col = random(0, GRID_COLS);
    foodPos.row = random(0, GRID_ROWS);
    tries++;
  } while (snakeContains(foodPos.col, foodPos.row, true) && tries < 600);

  if (foodModeIdx == 0) {
    int r = random(0, 100);
    if (r < 55) foodType = FOOD_APPLE;
    else if (r < 80) foodType = FOOD_BERRY;
    else if (r < 93) foodType = FOOD_PEPPER;
    else foodType = FOOD_GOLD;
  } else {
    foodType = (FoodType)(foodModeIdx - 1);
  }
}

inline void resetGame() {
  score = 0;
  foodsEaten = 0;
  savedRank = 0;
  moveDelayMs = 175;
  dirX = 1; dirY = 0;
  turnQCount = 0;
  pendingGrowth = 0;
  snakeLen = 4;
  int sc = GRID_COLS / 2, sr = GRID_ROWS / 2;
  for (int i = 0; i < snakeLen; i++) {
    snake[i] = { sc - i, sr };
  }
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  loadBestScore();
  spawnFood();
  lastMoveMs = millis();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline void queueTurn(int nx, int ny) {
  int lastDX = (turnQCount > 0) ? turnQ[turnQCount - 1][0] : dirX;
  int lastDY = (turnQCount > 0) ? turnQ[turnQCount - 1][1] : dirY;
  // Ignore same direction or 180-degree reversal
  if ((nx == lastDX && ny == lastDY) || (nx == -lastDX && ny == -lastDY)) return;
  if (turnQCount < 2) {
    turnQ[turnQCount][0] = nx;
    turnQ[turnQCount][1] = ny;
    turnQCount++;
  }
}

// ===================== RENDERING =====================
inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);

  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setTextSize(3);
  animSprite.setCursor(114, 22);
  animSprite.print("SNAKE");
  animSprite.drawFastHLine(32, 54, 256, TFT_DARKGREY);

  // Row 0: Snake Color
  animSprite.setTextSize(1);
  animSprite.setTextColor(selectedMenuRow == 0 ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(26, 70);
  animSprite.print(selectedMenuRow == 0 ? "> COLOR: " : "  COLOR: ");
  animSprite.setTextColor(SNAKE_COLORS[snakeColorIdx], TFT_BLACK);
  animSprite.print(SNAKE_COLOR_NAMES[snakeColorIdx]);

  for (int i = 0; i < COLOR_COUNT; i++) {
    int bx = 30 + i * 32;
    animSprite.fillRoundRect(bx, 86, 22, 16, 3, SNAKE_COLORS[i]);
    if (i == snakeColorIdx) {
      animSprite.drawRoundRect(bx - 2, 84, 26, 20, 4, TFT_WHITE);
    }
  }

  // Row 1: Food Mode
  animSprite.setTextColor(selectedMenuRow == 1 ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(26, 118);
  animSprite.print(selectedMenuRow == 1 ? "> FOOD:  " : "  FOOD:  ");
  const char* modeLabel = (foodModeIdx == 0) ? "MIXED" : FOOD_NAMES[foodModeIdx - 1];
  uint16_t modeCol = (foodModeIdx == 0) ? TFT_CYAN : FOOD_COLORS[foodModeIdx - 1];
  animSprite.setTextColor(modeCol, TFT_BLACK);
  animSprite.print(modeLabel);

  const char* optShort[5] = { "MIX", "APL", "BRY", "PPR", "GLD" };
  for (int i = 0; i < 5; i++) {
    int bx = 30 + i * 52;
    bool sel = (i == foodModeIdx);
    uint16_t bg = sel ? TFT_YELLOW : 0x2104;
    uint16_t fg = sel ? TFT_BLACK : TFT_WHITE;
    animSprite.fillRoundRect(bx, 134, 44, 18, 3, bg);
    animSprite.setTextColor(fg, bg);
    animSprite.setCursor(bx + 12, 139);
    animSprite.print(optShort[i]);
  }

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(44, 168);
  animSprite.print("UP/DN: Row  L/R: Change  START: Play");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
  animSprite.setCursor(68, 194);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame() {
  animSprite.fillSprite(TFT_BLACK);

  // Top HUD
  animSprite.fillRect(0, 0, SCREEN_W, 34, 0x0841);
  animSprite.drawFastHLine(0, 34, SCREEN_W, TFT_DARKGREY);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(10, 6);
  animSprite.print("SCORE: ");
  animSprite.setTextColor(TFT_YELLOW, 0x0841);
  animSprite.print(score);

  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(10, 20);
  animSprite.print("BEST:  ");
  animSprite.setTextColor(TFT_CYAN, 0x0841);
  animSprite.print(bestScore);

  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(180, 6);
  animSprite.print("FOOD: ");
  animSprite.setTextColor(FOOD_COLORS[foodType], 0x0841);
  animSprite.print(FOOD_NAMES[foodType]);

  animSprite.setTextColor(TFT_LIGHTGREY, 0x0841);
  animSprite.setCursor(180, 20);
  animSprite.print("START:Pause B:Quit");

  // Playfield border + subtle grid background
  animSprite.fillRect(BOARD_X, BOARD_Y, GRID_COLS * CELL_SIZE, GRID_ROWS * CELL_SIZE, 0x0821);
  animSprite.drawRect(BOARD_X - 2, BOARD_Y - 2, GRID_COLS * CELL_SIZE + 4, GRID_ROWS * CELL_SIZE + 4, TFT_WHITE);

  // Food
  int fx = BOARD_X + foodPos.col * CELL_SIZE;
  int fy = BOARD_Y + foodPos.row * CELL_SIZE;
  uint16_t fc = FOOD_COLORS[foodType];
  if (foodType == FOOD_APPLE) {
    animSprite.fillCircle(fx + 5, fy + 5, 4, fc);
    animSprite.drawPixel(fx + 5, fy + 1, TFT_GREEN);
  } else if (foodType == FOOD_BERRY) {
    animSprite.fillCircle(fx + 3, fy + 4, 3, fc);
    animSprite.fillCircle(fx + 7, fy + 6, 3, fc);
  } else if (foodType == FOOD_PEPPER) {
    animSprite.fillTriangle(fx + 1, fy + 8, fx + 9, fy + 4, fx + 3, fy + 1, fc);
  } else {
    animSprite.fillRoundRect(fx + 1, fy + 1, 8, 8, 2, fc);
    animSprite.drawRoundRect(fx + 1, fy + 1, 8, 8, 2, TFT_WHITE);
  }

  // Snake body
  uint16_t sCol = SNAKE_COLORS[snakeColorIdx];
  for (int i = snakeLen - 1; i >= 0; i--) {
    int sx = BOARD_X + snake[i].col * CELL_SIZE;
    int sy = BOARD_Y + snake[i].row * CELL_SIZE;
    if (i == 0) {
      animSprite.fillRoundRect(sx, sy, CELL_SIZE, CELL_SIZE, 3, TFT_WHITE);
      animSprite.fillRoundRect(sx + 1, sy + 1, CELL_SIZE - 2, CELL_SIZE - 2, 2, sCol);
      // Eyes based on direction
      int ex1 = sx + 3, ey1 = sy + 3, ex2 = sx + 6, ey2 = sy + 3;
      if (dirX > 0)      { ex1 = sx + 6; ey1 = sy + 2; ex2 = sx + 6; ey2 = sy + 6; }
      else if (dirX < 0) { ex1 = sx + 2; ey1 = sy + 2; ex2 = sx + 2; ey2 = sy + 6; }
      else if (dirY > 0) { ex1 = sx + 2; ey1 = sy + 6; ex2 = sx + 6; ey2 = sy + 6; }
      else               { ex1 = sx + 2; ey1 = sy + 2; ex2 = sx + 6; ey2 = sy + 2; }
      animSprite.fillRect(ex1, ey1, 2, 2, TFT_BLACK);
      animSprite.fillRect(ex2, ey2, 2, 2, TFT_BLACK);
    } else {
      animSprite.fillRoundRect(sx + 1, sy + 1, CELL_SIZE - 2, CELL_SIZE - 2, 2, sCol);
    }
  }

  // Overlays
  if (gamePaused) {
    animSprite.fillRect(88, 92, 144, 56, TFT_BLACK);
    animSprite.drawRect(86, 90, 148, 60, TFT_WHITE);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(124, 102);
    animSprite.print("PAUSED");
    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setTextSize(1);
    animSprite.setCursor(102, 128);
    animSprite.print("START to Resume");
  }

  if (resumeCountdownActive) {
    animSprite.fillRect(102, 76, 116, 86, TFT_BLACK);
    animSprite.drawRect(100, 74, 120, 90, TFT_WHITE);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(124, 84);
    animSprite.print("RESUME");
    animSprite.setTextSize(4);
    animSprite.setCursor(148, 114);
    animSprite.print(resumeCountdownVal);
  }

  if (gameOver) {
    animSprite.fillRect(58, 56, 204, 128, TFT_BLACK);
    animSprite.drawRect(56, 54, 208, 132, TFT_RED);
    animSprite.setTextColor(TFT_RED, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(106, 66);
    animSprite.print("GAME OVER");
    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setCursor(88, 96);
    animSprite.print("SCORE: ");
    animSprite.print(score);
    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(88, 114);
    animSprite.print("BEST:  ");
    animSprite.print(bestScore);
    if (savedRank > 0 && savedRank <= HighScoreManager::MAX_SCORES) {
      animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
      animSprite.setCursor(88, 132);
      animSprite.print("RANK:  #");
      animSprite.print(savedRank);
    }
    animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
    animSprite.setCursor(88, 158);
    animSprite.print("START: Play Again");
  }

  if (quitConfirm) {
    animSprite.fillRect(54, 76, 212, 88, TFT_BLACK);
    animSprite.drawRect(52, 74, 216, 92, TFT_YELLOW);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(104, 92);
    animSprite.print("QUIT GAME?");
    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setTextSize(1);
    animSprite.setCursor(74, 130);
    animSprite.print("ENTER: Quit   B: Cancel");
  }

  animSprite.pushSprite(0, 0);
}

// ===================== LIFECYCLE =====================
inline void setupGame() {
  launcherExit = false;
  menuTft.setRotation(3);
  menuTft.fillScreen(TFT_BLACK);
  onMenu = true;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  lastFrameMs = millis();
  lastDebounceMs = millis();
  loadBestScore();
}

inline void loopGame() {
  scanButtons();
  unsigned long now = millis();

  if (quitConfirm) {
    if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      quitConfirm = false;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if (tapped(Enter) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      launcherExit = true;
      updateButtons();
      return;
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(8);
    return;
  }

  if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    if (onMenu) {
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
      launcherExit = true;
      updateButtons();
      return;
    }
    quitConfirm = true;
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    renderGame();
    updateButtons();
    delay(8);
    return;
  }

  if (onMenu) {
    if ((tapped(Up) || tapped(Down)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      selectedMenuRow = 1 - selectedMenuRow;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if (tapped(Left) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (selectedMenuRow == 0) snakeColorIdx = (snakeColorIdx + COLOR_COUNT - 1) % COLOR_COUNT;
      else foodModeIdx = (foodModeIdx + 4) % 5;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if (tapped(Right) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (selectedMenuRow == 0) snakeColorIdx = (snakeColorIdx + 1) % COLOR_COUNT;
      else foodModeIdx = (foodModeIdx + 1) % 5;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onMenu = false;
      resetGame();
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; drawMenu(); }
    updateButtons();
    delay(8);
    return;
  }

  if (gameOver) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      resetGame();
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(8);
    return;
  }

  if (tapped(Start) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    if (resumeCountdownActive) {
      resumeCountdownActive = false;
      gamePaused = true;
    } else {
      gamePaused = !gamePaused;
      if (!gamePaused) {
        resumeCountdownActive = true;
        resumeCountdownVal = 3;
        resumeCountdownMs = now;
        SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
      } else {
        SoundManager::play(SoundManager::SOUND_MENU_BACK);
      }
    }
  }

  if (resumeCountdownActive) {
    if (now - resumeCountdownMs >= 1000) {
      resumeCountdownMs = now;
      resumeCountdownVal--;
      if (resumeCountdownVal <= 0) {
        resumeCountdownActive = false;
        lastMoveMs = now;
      } else {
        SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
      }
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(8);
    return;
  }

  if (gamePaused) {
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(8);
    return;
  }

  // Buffered turn inputs
  if (tapped(Up))    queueTurn(0, -1);
  if (tapped(Down))  queueTurn(0, 1);
  if (tapped(Left))  queueTurn(-1, 0);
  if (tapped(Right)) queueTurn(1, 0);

  // Step snake
  if (now - lastMoveMs >= moveDelayMs) {
    lastMoveMs = now;
    if (turnQCount > 0) {
      dirX = turnQ[0][0];
      dirY = turnQ[0][1];
      turnQ[0][0] = turnQ[1][0];
      turnQ[0][1] = turnQ[1][1];
      turnQCount--;
    }

    Point oldTail = snake[snakeLen - 1];
    Point nextHead = { snake[0].col + dirX, snake[0].row + dirY };

    if (nextHead.col < 0 || nextHead.col >= GRID_COLS || nextHead.row < 0 || nextHead.row >= GRID_ROWS ||
        snakeContains(nextHead.col, nextHead.row, false)) {
      gameOver = true;
      savedRank = HighScoreManager::saveScore("snake", score);
      loadBestScore();
      SoundManager::play(SoundManager::SOUND_GAME_OVER);
    } else {
      for (int i = snakeLen - 1; i > 0; i--) snake[i] = snake[i - 1];
      snake[0] = nextHead;

      if (nextHead.col == foodPos.col && nextHead.row == foodPos.row) {
        pendingGrowth += FOOD_GROWTH[foodType];
        score += FOOD_POINTS[foodType];
        if ((unsigned long)score > bestScore) bestScore = score;
        foodsEaten++;
        if (foodType == FOOD_PEPPER && moveDelayMs > MIN_MOVE_MS + 15) moveDelayMs -= 15;
        unsigned long target = (175UL > (unsigned long)foodsEaten * 3UL + MIN_MOVE_MS)
                                 ? (175UL - foodsEaten * 3UL) : MIN_MOVE_MS;
        if (target < moveDelayMs) moveDelayMs = target;
        spawnFood();
        SoundManager::play(SoundManager::SOUND_COIN);
      }

      if (pendingGrowth > 0 && snakeLen < MAX_LEN) {
        snake[snakeLen++] = oldTail;
        pendingGrowth--;
      }
    }
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    renderGame();
  }

  updateButtons();
  delay(6);
}

} // namespace SnakeGame
