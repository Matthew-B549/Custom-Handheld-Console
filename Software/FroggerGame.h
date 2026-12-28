#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace FroggerGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int HUD_H = 16;

// 12 rows of 18px each from y=18..234:
// row 0 (y=18): Home pads (5 lily pads)
// rows 1..4 (y=36..90): River with logs
// row 5 (y=108): Safe grass median
// rows 6..10 (y=126..198): 5 highway lanes with vehicles
// row 11 (y=216): Start grass bank
inline const int ROW_H = 18;
inline const int TOP_Y = 18;
inline const int NUM_ROWS = 12;

struct LaneObj {
  float x;
  int w;
  uint16_t color;
};

struct Lane {
  int row;
  bool isRiver;
  float speed;
  int count;
  LaneObj objs[3];
};

inline Lane lanes[9]; // 4 river + 5 road
inline bool homeFilled[5];
inline const int HOME_X[5] = { 28, 92, 156, 220, 284 };

// ===================== STATE =====================
inline float frogX = 160;
inline int frogRow = 11;
inline int highestRowReached = 11;
inline int score = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;
inline int lives = 3;
inline int level = 1;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline unsigned long lastHopMs = 0;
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
  int cnt = HighScoreManager::loadScores("frogger", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void resetFrog() {
  frogX = 160;
  frogRow = 11;
  highestRowReached = 11;
}

inline void initLanes() {
  float mult = 1.0f + min(level - 1, 6) * 0.16f;
  // River lanes (rows 1..4)
  const float riverSpds[4] = { 1.3f, -1.7f, 1.1f, -1.5f };
  const int logLens[4]     = { 68, 52, 76, 56 };
  const int logCnts[4]     = { 2, 3, 2, 3 };
  for (int i = 0; i < 4; i++) {
    lanes[i].row = 1 + i;
    lanes[i].isRiver = true;
    lanes[i].speed = riverSpds[i] * mult;
    lanes[i].count = logCnts[i];
    int spacing = SCREEN_W / logCnts[i];
    for (int k = 0; k < logCnts[i]; k++) {
      lanes[i].objs[k] = { (float)(k * spacing + random(0, 20)), logLens[i], 0x8200 }; // Wood brown
    }
  }
  // Road lanes (rows 6..10)
  const float roadSpds[5]  = { -2.2f, 1.6f, -1.9f, 2.5f, -1.4f };
  const int carLens[5]     = { 38, 24, 28, 22, 42 };
  const int carCnts[5]     = { 2, 3, 2, 2, 2 };
  const uint16_t carCols[5]= { TFT_CYAN, TFT_RED, TFT_YELLOW, TFT_MAGENTA, TFT_ORANGE };
  for (int i = 0; i < 5; i++) {
    lanes[4 + i].row = 6 + i;
    lanes[4 + i].isRiver = false;
    lanes[4 + i].speed = roadSpds[i] * mult;
    lanes[4 + i].count = carCnts[i];
    int spacing = SCREEN_W / carCnts[i];
    for (int k = 0; k < carCnts[i]; k++) {
      lanes[4 + i].objs[k] = { (float)(k * spacing + random(0, 20)), carLens[i], carCols[i] };
    }
  }
}

inline void resetGame() {
  score = 0;
  savedRank = 0;
  lives = 3;
  level = 1;
  for (int i = 0; i < 5; i++) homeFilled[i] = false;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  loadBestScore();
  initLanes();
  resetFrog();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline void killFrog() {
  lives--;
  SoundManager::play(SoundManager::SOUND_PLAYER_HURT);
  if (lives <= 0) {
    gameOver = true;
    savedRank = HighScoreManager::saveScore("frogger", score);
    loadBestScore();
    SoundManager::play(SoundManager::SOUND_GAME_OVER);
  } else {
    resetFrog();
  }
}

// ===================== RENDERING =====================
inline void drawFrog(int cx, int cy) {
  // Body
  animSprite.fillRoundRect(cx - 6, cy - 6, 12, 12, 3, TFT_GREEN);
  // Legs
  animSprite.fillRect(cx - 8, cy - 5, 2, 4, 0x05E0);
  animSprite.fillRect(cx + 6, cy - 5, 2, 4, 0x05E0);
  animSprite.fillRect(cx - 8, cy + 2, 2, 4, 0x05E0);
  animSprite.fillRect(cx + 6, cy + 2, 2, 4, 0x05E0);
  // Eyes
  animSprite.fillRect(cx - 4, cy - 5, 2, 2, TFT_YELLOW);
  animSprite.fillRect(cx + 2, cy - 5, 2, 2, TFT_YELLOW);
}

inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_GREEN);

  animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
  animSprite.setTextSize(3);
  animSprite.setCursor(92, 28);
  animSprite.print("FROGGER");

  drawFrog(160, 82);

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(54, 110);
  animSprite.print("D-PAD : Hop Across Road & River");
  animSprite.setCursor(54, 126);
  animSprite.print("Fill all 5 lily pads to advance!");
  animSprite.setCursor(54, 144);
  animSprite.print("START : Pause   B: Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
  animSprite.setCursor(68, 194);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame() {
  animSprite.fillSprite(TFT_BLACK);

  // HUD
  animSprite.fillRect(0, 0, SCREEN_W, HUD_H, 0x0841);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(6, 4);
  animSprite.print("SCORE:");
  animSprite.setTextColor(TFT_YELLOW, 0x0841);
  animSprite.print(score);

  animSprite.setTextColor(TFT_CYAN, 0x0841);
  animSprite.setCursor(136, 4);
  animSprite.print("LVL ");
  animSprite.print(level);

  animSprite.setTextColor(TFT_GREEN, 0x0841);
  animSprite.setCursor(246, 4);
  animSprite.print("LIVES:");
  animSprite.print(lives);

  // Home bank (row 0)
  animSprite.fillRect(0, TOP_Y, SCREEN_W, ROW_H, 0x0320);
  for (int i = 0; i < 5; i++) {
    int hx = HOME_X[i];
    animSprite.fillRect(hx - 14, TOP_Y + 2, 28, ROW_H - 3, 0x0015); // Water alcove
    if (homeFilled[i]) {
      drawFrog(hx, TOP_Y + ROW_H / 2);
    } else {
      animSprite.fillCircle(hx, TOP_Y + ROW_H / 2, 6, 0x04A0);
    }
  }

  // River (rows 1..4)
  animSprite.fillRect(0, TOP_Y + ROW_H, SCREEN_W, ROW_H * 4, 0x0015);

  // Safe median (row 5)
  animSprite.fillRect(0, TOP_Y + ROW_H * 5, SCREEN_W, ROW_H, 0x3A26);

  // Highway (rows 6..10)
  animSprite.fillRect(0, TOP_Y + ROW_H * 6, SCREEN_W, ROW_H * 5, 0x2104);
  for (int r = 7; r <= 10; r++) {
    int ly = TOP_Y + r * ROW_H;
    for (int x = 0; x < SCREEN_W; x += 24) {
      animSprite.drawFastHLine(x, ly, 10, 0x6B4D);
    }
  }

  // Start bank (row 11)
  animSprite.fillRect(0, TOP_Y + ROW_H * 11, SCREEN_W, SCREEN_H - (TOP_Y + ROW_H * 11), 0x0320);

  // Draw logs & vehicles
  for (int l = 0; l < 9; l++) {
    int ly = TOP_Y + lanes[l].row * ROW_H;
    for (int k = 0; k < lanes[l].count; k++) {
      int ox = (int)lanes[l].objs[k].x;
      int ow = lanes[l].objs[k].w;
      if (lanes[l].isRiver) {
        animSprite.fillRoundRect(ox, ly + 2, ow, ROW_H - 4, 4, lanes[l].objs[k].color);
        animSprite.drawFastHLine(ox + 4, ly + 5, ow - 8, 0xA300);
      } else {
        animSprite.fillRoundRect(ox, ly + 3, ow, ROW_H - 6, 3, lanes[l].objs[k].color);
        // Windshield & headlights
        if (lanes[l].speed > 0) {
          animSprite.fillRect(ox + ow - 7, ly + 5, 4, ROW_H - 10, TFT_CYAN);
          animSprite.fillRect(ox + ow - 2, ly + 4, 2, 3, TFT_YELLOW);
          animSprite.fillRect(ox + ow - 2, ly + ROW_H - 7, 2, 3, TFT_YELLOW);
        } else {
          animSprite.fillRect(ox + 3, ly + 5, 4, ROW_H - 10, TFT_CYAN);
          animSprite.fillRect(ox, ly + 4, 2, 3, TFT_YELLOW);
          animSprite.fillRect(ox, ly + ROW_H - 7, 2, 3, TFT_YELLOW);
        }
      }
    }
  }

  // Draw frog
  if (!gameOver) {
    drawFrog((int)frogX, TOP_Y + frogRow * ROW_H + ROW_H / 2);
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
  lastHopMs = millis();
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
      if (resumeCountdownVal <= 0) resumeCountdownActive = false;
      else SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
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

  // Responsive hopping
  if (now - lastHopMs >= 105) {
    bool hopped = false;
    if (tapped(Up) && frogRow > 0) {
      frogRow--;
      if (frogRow < highestRowReached) {
        highestRowReached = frogRow;
        score += 10;
        if ((unsigned long)score > bestScore) bestScore = score;
      }
      hopped = true;
    } else if (tapped(Down) && frogRow < 11) {
      frogRow++;
      hopped = true;
    } else if (tapped(Left)) {
      frogX = max(12.0f, frogX - 18.0f);
      hopped = true;
    } else if (tapped(Right)) {
      frogX = min((float)(SCREEN_W - 12), frogX + 18.0f);
      hopped = true;
    }
    if (hopped) {
      lastHopMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;

    // Move lanes
    for (int l = 0; l < 9; l++) {
      for (int k = 0; k < lanes[l].count; k++) {
        lanes[l].objs[k].x += lanes[l].speed;
        int ow = lanes[l].objs[k].w;
        if (lanes[l].speed > 0 && lanes[l].objs[k].x > SCREEN_W) {
          lanes[l].objs[k].x = -ow;
        } else if (lanes[l].speed < 0 && lanes[l].objs[k].x + ow < 0) {
          lanes[l].objs[k].x = SCREEN_W;
        }
      }
    }

    // Check home row
    if (frogRow == 0) {
      bool landed = false;
      for (int i = 0; i < 5; i++) {
        if (!homeFilled[i] && fabsf(frogX - HOME_X[i]) < 16.0f) {
          homeFilled[i] = true;
          landed = true;
          score += 100;
          if ((unsigned long)score > bestScore) bestScore = score;
          SoundManager::play(SoundManager::SOUND_COIN);
          break;
        }
      }
      if (!landed) {
        killFrog();
      } else {
        bool allFull = true;
        for (int i = 0; i < 5; i++) if (!homeFilled[i]) allFull = false;
        if (allFull) {
          level++;
          score += 250;
          if ((unsigned long)score > bestScore) bestScore = score;
          for (int i = 0; i < 5; i++) homeFilled[i] = false;
          initLanes();
          SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
        }
        resetFrog();
      }
    } else if (frogRow >= 1 && frogRow <= 4) {
      // River: must be on a log
      Lane& lane = lanes[frogRow - 1];
      bool onLog = false;
      for (int k = 0; k < lane.count; k++) {
        if (frogX >= lane.objs[k].x - 2 && frogX <= lane.objs[k].x + lane.objs[k].w + 2) {
          onLog = true;
          frogX += lane.speed;
          break;
        }
      }
      if (!onLog || frogX < 4 || frogX > SCREEN_W - 4) {
        killFrog();
      }
    } else if (frogRow >= 6 && frogRow <= 10) {
      // Highway: avoid cars
      Lane& lane = lanes[4 + (frogRow - 6)];
      for (int k = 0; k < lane.count; k++) {
        if (frogX + 5 > lane.objs[k].x && frogX - 5 < lane.objs[k].x + lane.objs[k].w) {
          killFrog();
          break;
        }
      }
    }

    renderGame();
  }

  updateButtons();
  delay(6);
}

} // namespace FroggerGame
