#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace InvadersGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int HUD_H = 16;
inline const int SHIP_Y = 222;

// ===================== ENTITIES =====================
inline const int ALIEN_ROWS = 4;
inline const int ALIEN_COLS = 7;
inline const int TOTAL_ALIENS = ALIEN_ROWS * ALIEN_COLS;

struct Alien {
  int x, y;
  int tier; // 2=top (30pts), 1=mid (20pts), 0=bot (10pts)
  bool alive;
};

struct Shot {
  int x, y;
  bool active;
};

// 4 destructible bunkers (each 8x4 blocks of 4x4px = 32x16px)
inline const int NUM_BUNKERS = 4;
inline const int BUNKER_W = 8;
inline const int BUNKER_H = 4;
inline const int BUNKER_Y = 186;
inline uint8_t bunkers[NUM_BUNKERS][BUNKER_H][BUNKER_W];

inline Alien aliens[TOTAL_ALIENS];
inline Shot pShot;
inline const int MAX_ESHOTS = 4;
inline Shot eShots[MAX_ESHOTS];

// Mystery UFO
inline bool ufoActive = false;
inline int ufoX = 0;
inline int ufoDir = 1;
inline unsigned long nextUfoMs = 0;

// ===================== STATE =====================
inline int shipX = 160;
inline int alienDir = 1;
inline int alienAnimFrame = 0;
inline int score = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;
inline int lives = 3;
inline int wave = 1;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;
inline unsigned long invulnUntil = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastAlienStepMs = 0;
inline unsigned long lastEnemyShotMs = 0;
inline unsigned long lastDebounceMs = 0;
inline const unsigned long FRAME_MS = 33;
inline const unsigned long DEBOUNCE_MS = 150;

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
  int cnt = HighScoreManager::loadScores("invaders", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline int bunkerLeftX(int idx) {
  return 32 + idx * 74;
}

inline void initBunkers() {
  const uint8_t tpl[BUNKER_H][BUNKER_W] = {
    {0,1,1,1,1,1,1,0},
    {1,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1},
    {1,1,0,0,0,0,1,1}
  };
  for (int b = 0; b < NUM_BUNKERS; b++) {
    for (int r = 0; r < BUNKER_H; r++) {
      for (int c = 0; c < BUNKER_W; c++) {
        bunkers[b][r][c] = tpl[r][c];
      }
    }
  }
}

inline void initWave() {
  alienDir = 1;
  alienAnimFrame = 0;
  int startY = 38 + min(wave - 1, 4) * 6;
  for (int r = 0; r < ALIEN_ROWS; r++) {
    for (int c = 0; c < ALIEN_COLS; c++) {
      int idx = r * ALIEN_COLS + c;
      aliens[idx].x = 46 + c * 36;
      aliens[idx].y = startY + r * 22;
      aliens[idx].tier = (r == 0) ? 2 : (r == 1) ? 1 : 0;
      aliens[idx].alive = true;
    }
  }
  pShot.active = false;
  for (int i = 0; i < MAX_ESHOTS; i++) eShots[i].active = false;
  ufoActive = false;
  nextUfoMs = millis() + random(8000, 14000);
  lastAlienStepMs = millis();
  lastEnemyShotMs = millis();
}

inline void resetGame() {
  score = 0;
  savedRank = 0;
  lives = 3;
  wave = 1;
  shipX = 160;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  invulnUntil = millis() + 1500;
  loadBestScore();
  initBunkers();
  initWave();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline bool hitBunker(int sx, int sy) {
  if (sy < BUNKER_Y || sy >= BUNKER_Y + BUNKER_H * 4) return false;
  for (int b = 0; b < NUM_BUNKERS; b++) {
    int bx = bunkerLeftX(b);
    if (sx >= bx && sx < bx + BUNKER_W * 4) {
      int c = (sx - bx) / 4;
      int r = (sy - BUNKER_Y) / 4;
      if (bunkers[b][r][c]) {
        bunkers[b][r][c] = 0;
        return true;
      }
    }
  }
  return false;
}

// ===================== RENDERING =====================
inline void drawAlien(const Alien& a) {
  int x = a.x, y = a.y;
  uint16_t col = (a.tier == 2) ? TFT_MAGENTA : (a.tier == 1) ? TFT_CYAN : TFT_GREEN;
  animSprite.fillRoundRect(x - 9, y - 6, 18, 11, 2, col);
  // Eyes
  animSprite.fillRect(x - 5, y - 3, 3, 3, TFT_BLACK);
  animSprite.fillRect(x + 2, y - 3, 3, 3, TFT_BLACK);
  // Animated legs/antennae
  if (alienAnimFrame == 0) {
    animSprite.drawFastVLine(x - 7, y + 5, 3, col);
    animSprite.drawFastVLine(x + 6, y + 5, 3, col);
    animSprite.drawFastVLine(x - 5, y - 8, 2, col);
    animSprite.drawFastVLine(x + 4, y - 8, 2, col);
  } else {
    animSprite.drawFastVLine(x - 4, y + 5, 3, col);
    animSprite.drawFastVLine(x + 3, y + 5, 3, col);
    animSprite.drawFastVLine(x - 7, y - 8, 2, col);
    animSprite.drawFastVLine(x + 6, y - 8, 2, col);
  }
}

inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_GREEN);

  animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
  animSprite.setTextSize(3);
  animSprite.setCursor(34, 28);
  animSprite.print("SPACE INVADERS");

  // Score legend
  Alien demo[3] = { {96, 76, 2, true}, {160, 76, 1, true}, {224, 76, 0, true} };
  for (int i = 0; i < 3; i++) drawAlien(demo[i]);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(86, 90);  animSprite.print("30");
  animSprite.setCursor(150, 90); animSprite.print("20");
  animSprite.setCursor(214, 90); animSprite.print("10");

  animSprite.setCursor(64, 114);
  animSprite.print("LEFT/RIGHT : Move Cannon");
  animSprite.setCursor(64, 130);
  animSprite.print("A / ENTER  : Fire Laser");
  animSprite.setCursor(64, 146);
  animSprite.print("START      : Pause   B: Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
  animSprite.setCursor(68, 194);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame(unsigned long now) {
  animSprite.fillSprite(TFT_BLACK);

  // HUD
  animSprite.fillRect(0, 0, SCREEN_W, HUD_H, 0x0841);
  animSprite.drawFastHLine(0, HUD_H, SCREEN_W, TFT_DARKGREY);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(6, 4);
  animSprite.print("SCORE:");
  animSprite.setTextColor(TFT_YELLOW, 0x0841);
  animSprite.print(score);

  animSprite.setTextColor(TFT_CYAN, 0x0841);
  animSprite.setCursor(136, 4);
  animSprite.print("WAVE ");
  animSprite.print(wave);

  for (int i = 0; i < lives; i++) {
    int lx = 260 + i * 18;
    animSprite.fillRect(lx - 5, 7, 11, 5, TFT_GREEN);
    animSprite.fillRect(lx - 1, 4, 3, 3, TFT_GREEN);
  }

  // UFO
  if (ufoActive) {
    animSprite.fillRoundRect(ufoX - 12, 21, 24, 8, 3, TFT_RED);
    animSprite.fillRect(ufoX - 6, 18, 12, 4, TFT_YELLOW);
  }

  // Aliens
  for (int i = 0; i < TOTAL_ALIENS; i++) {
    if (aliens[i].alive) drawAlien(aliens[i]);
  }

  // Bunkers
  for (int b = 0; b < NUM_BUNKERS; b++) {
    int bx = bunkerLeftX(b);
    for (int r = 0; r < BUNKER_H; r++) {
      for (int c = 0; c < BUNKER_W; c++) {
        if (bunkers[b][r][c]) {
          animSprite.fillRect(bx + c * 4, BUNKER_Y + r * 4, 4, 4, TFT_GREEN);
        }
      }
    }
  }

  // Ground line
  animSprite.drawFastHLine(0, 234, SCREEN_W, TFT_GREEN);

  // Player cannon
  if (!gameOver && (now >= invulnUntil || ((now / 90) % 2 == 0))) {
    animSprite.fillRect(shipX - 11, SHIP_Y, 22, 8, TFT_GREEN);
    animSprite.fillRect(shipX - 7, SHIP_Y - 3, 14, 3, TFT_GREEN);
    animSprite.fillRect(shipX - 1, SHIP_Y - 6, 3, 3, TFT_CYAN);
  }

  // Shots
  if (pShot.active) animSprite.fillRect(pShot.x - 1, pShot.y, 3, 8, TFT_YELLOW);
  for (int i = 0; i < MAX_ESHOTS; i++) {
    if (eShots[i].active) animSprite.fillRect(eShots[i].x - 1, eShots[i].y, 3, 7, TFT_RED);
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
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(now); }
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
    renderGame(now);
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
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(now); }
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
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(now); }
    updateButtons();
    delay(8);
    return;
  }

  if (gamePaused) {
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(now); }
    updateButtons();
    delay(8);
    return;
  }

  // Shoot (A or Enter)
  if ((buttons[A].pressed || buttons[Enter].pressed) && !pShot.active) {
    pShot = { shipX, SHIP_Y - 12, true };
    SoundManager::play(SoundManager::SOUND_LASER);
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;

    if (buttons[Left].pressed)  shipX = max(14, shipX - 5);
    if (buttons[Right].pressed) shipX = min(SCREEN_W - 14, shipX + 5);

    // UFO spawn/move
    if (!ufoActive && now >= nextUfoMs) {
      ufoActive = true;
      ufoDir = (random(0, 2) == 0) ? 1 : -1;
      ufoX = (ufoDir > 0) ? -14 : SCREEN_W + 14;
    } else if (ufoActive) {
      ufoX += ufoDir * 2;
      if (ufoX < -20 || ufoX > SCREEN_W + 20) {
        ufoActive = false;
        nextUfoMs = now + random(10000, 16000);
      }
    }

    // Player shot
    if (pShot.active) {
      pShot.y -= 8;
      if (pShot.y < HUD_H) {
        pShot.active = false;
      } else if (hitBunker(pShot.x, pShot.y)) {
        pShot.active = false;
      } else if (ufoActive && abs(pShot.x - ufoX) < 14 && abs(pShot.y - 23) < 8) {
        ufoActive = false;
        pShot.active = false;
        score += 150;
        if ((unsigned long)score > bestScore) bestScore = score;
        nextUfoMs = now + random(10000, 16000);
        SoundManager::play(SoundManager::SOUND_POWERUP);
      } else {
        for (int i = 0; i < TOTAL_ALIENS; i++) {
          if (aliens[i].alive && abs(pShot.x - aliens[i].x) < 11 && abs(pShot.y - aliens[i].y) < 9) {
            aliens[i].alive = false;
            pShot.active = false;
            score += (aliens[i].tier == 2) ? 30 : (aliens[i].tier == 1) ? 20 : 10;
            if ((unsigned long)score > bestScore) bestScore = score;
            SoundManager::play(SoundManager::SOUND_EXPLOSION);
            break;
          }
        }
      }
    }

    // Count remaining aliens for dynamic march speed
    int aliveCount = 0;
    for (int i = 0; i < TOTAL_ALIENS; i++) if (aliens[i].alive) aliveCount++;

    if (aliveCount == 0) {
      wave++;
      SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
      initWave();
    } else {
      unsigned long stepMs = max(90UL, (unsigned long)(140 + aliveCount * 14 - min(wave - 1, 6) * 20));
      if (now - lastAlienStepMs >= stepMs) {
        lastAlienStepMs = now;
        alienAnimFrame = 1 - alienAnimFrame;
        bool edge = false;
        for (int i = 0; i < TOTAL_ALIENS; i++) {
          if (aliens[i].alive) {
            int nx = aliens[i].x + alienDir * 8;
            if (nx < 16 || nx > SCREEN_W - 16) edge = true;
          }
        }
        if (edge) alienDir = -alienDir;
        for (int i = 0; i < TOTAL_ALIENS; i++) {
          if (aliens[i].alive) {
            if (edge) aliens[i].y += 10;
            else aliens[i].x += alienDir * 8;
            if (aliens[i].y >= BUNKER_Y - 4) {
              gameOver = true;
              savedRank = HighScoreManager::saveScore("invaders", score);
              loadBestScore();
              SoundManager::play(SoundManager::SOUND_GAME_OVER);
              break;
            }
          }
        }
      }

      // Enemy fire from bottom-most alien in random column
      unsigned long fireMs = max(450UL, 1100UL - (unsigned long)wave * 90UL);
      if (now - lastEnemyShotMs >= fireMs) {
        lastEnemyShotMs = now;
        int shooters[ALIEN_COLS], sc = 0;
        for (int c = 0; c < ALIEN_COLS; c++) {
          for (int r = ALIEN_ROWS - 1; r >= 0; r--) {
            int idx = r * ALIEN_COLS + c;
            if (aliens[idx].alive) { shooters[sc++] = idx; break; }
          }
        }
        if (sc > 0) {
          int pick = shooters[random(0, sc)];
          for (int s = 0; s < MAX_ESHOTS; s++) {
            if (!eShots[s].active) {
              eShots[s] = { aliens[pick].x, aliens[pick].y + 8, true };
              break;
            }
          }
        }
      }
    }

    // Update enemy shots
    for (int s = 0; s < MAX_ESHOTS; s++) {
      if (!eShots[s].active) continue;
      eShots[s].y += 4;
      if (eShots[s].y > 232) {
        eShots[s].active = false;
      } else if (hitBunker(eShots[s].x, eShots[s].y)) {
        eShots[s].active = false;
      } else if (now >= invulnUntil && abs(eShots[s].x - shipX) < 12 && abs(eShots[s].y - SHIP_Y) < 9) {
        eShots[s].active = false;
        lives--;
        shipX = 160;
        invulnUntil = now + 2000;
        if (lives <= 0) {
          gameOver = true;
          savedRank = HighScoreManager::saveScore("invaders", score);
          loadBestScore();
          SoundManager::play(SoundManager::SOUND_GAME_OVER);
        } else {
          SoundManager::play(SoundManager::SOUND_PLAYER_HURT);
        }
      }
    }

    renderGame(now);
  }

  updateButtons();
  delay(6);
}

} // namespace InvadersGame
