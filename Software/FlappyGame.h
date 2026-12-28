#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace FlappyGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int GROUND_Y = 216;
inline const int BIRD_X = 76;
inline const int PIPE_W = 34;
inline const int PIPE_GAP = 66;
inline const int NUM_PIPES = 2;

inline const uint16_t COL_SKY    = 0x665F;
inline const uint16_t COL_GROUND = 0xD5E9;
inline const uint16_t COL_GRASS  = 0x3666;
inline const uint16_t COL_PIPE   = 0x2664;
inline const uint16_t COL_PIPE_H = 0x57EA;

struct Pipe {
  float x;
  int gapY;
  bool scored;
};

inline Pipe pipes[NUM_PIPES];
inline float birdY = 110.0f;
inline float birdV = 0.0f;
inline int groundScroll = 0;
inline int cloudScroll = 0;
inline int score = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;

inline bool onMenu = true;
inline bool waitingForFlap = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline unsigned long lastFlapMs = 0;
inline const unsigned long FRAME_MS = 33;
inline const unsigned long DEBOUNCE_MS = 150;
inline int animTick = 0;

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
  int cnt = HighScoreManager::loadScores("flappy", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void resetGame() {
  birdY = 108.0f;
  birdV = 0.0f;
  score = 0;
  savedRank = 0;
  waitingForFlap = true;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  for (int i = 0; i < NUM_PIPES; i++) {
    pipes[i].x = SCREEN_W + 40 + i * 175;
    pipes[i].gapY = random(38, GROUND_Y - PIPE_GAP - 36);
    pipes[i].scored = false;
  }
  loadBestScore();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

// ===================== RENDERING =====================
inline void drawCloud(int x, int y) {
  animSprite.fillCircle(x, y, 10, TFT_WHITE);
  animSprite.fillCircle(x + 12, y - 3, 12, TFT_WHITE);
  animSprite.fillCircle(x + 24, y, 9, TFT_WHITE);
  animSprite.fillRect(x, y, 24, 10, TFT_WHITE);
}

inline void drawBird(int x, int y, float vy) {
  // Body
  animSprite.fillCircle(x, y, 8, TFT_YELLOW);
  animSprite.drawCircle(x, y, 8, TFT_BLACK);
  // Belly
  animSprite.fillCircle(x - 1, y + 3, 4, 0xFFE8);
  // Wing (flaps up/down)
  int wingY = (vy < 0) ? (y + 2) : (y - 1);
  animSprite.fillEllipse(x - 3, wingY, 5, 3, TFT_WHITE);
  animSprite.drawEllipse(x - 3, wingY, 5, 3, TFT_BLACK);
  // Eye
  animSprite.fillCircle(x + 3, y - 3, 3, TFT_WHITE);
  animSprite.drawCircle(x + 3, y - 3, 3, TFT_BLACK);
  animSprite.fillRect(x + 4, y - 4, 2, 2, TFT_BLACK);
  // Beak
  animSprite.fillTriangle(x + 7, y - 1, x + 13, y + 1, x + 7, y + 4, TFT_ORANGE);
  animSprite.drawLine(x + 7, y + 1, x + 12, y + 1, TFT_RED);
}

inline void drawPipe(const Pipe& p) {
  int px = (int)p.x;
  int topH = p.gapY;
  int botY = p.gapY + PIPE_GAP;
  int botH = GROUND_Y - botY;

  // Top pipe
  if (topH > 0) {
    animSprite.fillRect(px, 0, PIPE_W, topH, COL_PIPE);
    animSprite.fillRect(px + 4, 0, 5, topH, COL_PIPE_H);
    animSprite.drawRect(px, 0, PIPE_W, topH, TFT_BLACK);
    animSprite.fillRect(px - 3, topH - 12, PIPE_W + 6, 12, COL_PIPE);
    animSprite.fillRect(px + 1, topH - 11, 5, 10, COL_PIPE_H);
    animSprite.drawRect(px - 3, topH - 12, PIPE_W + 6, 12, TFT_BLACK);
  }
  // Bottom pipe
  if (botH > 0) {
    animSprite.fillRect(px, botY, PIPE_W, botH, COL_PIPE);
    animSprite.fillRect(px + 4, botY, 5, botH, COL_PIPE_H);
    animSprite.drawRect(px, botY, PIPE_W, botH, TFT_BLACK);
    animSprite.fillRect(px - 3, botY, PIPE_W + 6, 12, COL_PIPE);
    animSprite.fillRect(px + 1, botY + 1, 5, 10, COL_PIPE_H);
    animSprite.drawRect(px - 3, botY, PIPE_W + 6, 12, TFT_BLACK);
  }
}

inline void drawBackground() {
  animSprite.fillSprite(COL_SKY);
  // Soft clouds
  for (int i = 0; i < 3; i++) {
    int cx = ((i * 125 - cloudScroll) % 380 + 380) % 380 - 30;
    drawCloud(cx, 38 + (i % 2) * 26);
  }
  // Ground
  animSprite.fillRect(0, GROUND_Y, SCREEN_W, 6, COL_GRASS);
  animSprite.fillRect(0, GROUND_Y + 6, SCREEN_W, SCREEN_H - GROUND_Y - 6, COL_GROUND);
  animSprite.drawFastHLine(0, GROUND_Y, SCREEN_W, TFT_BLACK);
  for (int x = -(groundScroll % 16); x < SCREEN_W; x += 16) {
    animSprite.drawLine(x, GROUND_Y + 1, x + 6, GROUND_Y + 5, 0x1D02);
  }
}

inline void drawMenu() {
  drawBackground();
  animSprite.setTextColor(TFT_YELLOW, COL_SKY);
  animSprite.setTextSize(3);
  animSprite.setCursor(62, 34);
  animSprite.print("FLAPPY BIRD");

  int bob = (int)(sinf(animTick * 0.14f) * 6.0f);
  drawBird(160, 92 + bob, (bob < 0) ? -2 : 2);

  animSprite.fillRect(46, 122, 228, 60, TFT_BLACK);
  animSprite.drawRect(46, 122, 228, 60, TFT_WHITE);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(62, 132);
  animSprite.print("A / UP / ENTER : Flap Wings");
  animSprite.setCursor(62, 148);
  animSprite.print("START          : Pause / Resume");
  animSprite.setCursor(62, 164);
  animSprite.print("B              : Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_YELLOW, COL_SKY);
  animSprite.setCursor(74, 192);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame() {
  drawBackground();

  for (int i = 0; i < NUM_PIPES; i++) drawPipe(pipes[i]);
  drawBird(BIRD_X, (int)birdY, birdV);

  // Score at top center
  animSprite.setTextSize(3);
  animSprite.setTextColor(TFT_BLACK);
  animSprite.setCursor(150, 12);
  animSprite.print(score);
  animSprite.setTextColor(TFT_WHITE);
  animSprite.setCursor(148, 10);
  animSprite.print(score);

  if (waitingForFlap && !gameOver && !quitConfirm) {
    animSprite.fillRect(88, 148, 144, 24, TFT_BLACK);
    animSprite.drawRect(88, 148, 144, 24, TFT_YELLOW);
    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setCursor(100, 156);
    animSprite.print("PRESS A/UP TO FLAP!");
  }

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
    animSprite.fillRect(58, 52, 204, 134, TFT_BLACK);
    animSprite.drawRect(56, 50, 208, 138, TFT_RED);
    animSprite.setTextColor(TFT_RED, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(106, 62);
    animSprite.print("GAME OVER");

    // Medal
    if (score >= 10) {
      uint16_t mCol = (score >= 30) ? TFT_YELLOW : (score >= 20) ? TFT_LIGHTGREY : 0xCA00;
      animSprite.fillCircle(80, 112, 12, mCol);
      animSprite.drawCircle(80, 112, 12, TFT_WHITE);
    }

    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setCursor(106, 94);
    animSprite.print("SCORE: ");
    animSprite.print(score);
    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(106, 112);
    animSprite.print("BEST:  ");
    animSprite.print(bestScore);
    if (savedRank > 0 && savedRank <= HighScoreManager::MAX_SCORES) {
      animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
      animSprite.setCursor(106, 130);
      animSprite.print("RANK:  #");
      animSprite.print(savedRank);
    }
    animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
    animSprite.setCursor(88, 160);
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
  animTick = 0;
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
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onMenu = false;
      resetGame();
    }
    if (now - lastFrameMs >= FRAME_MS) {
      lastFrameMs = now;
      animTick++;
      groundScroll += 2;
      if (animTick % 2 == 0) cloudScroll++;
      drawMenu();
    }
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

  // Pause (START)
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

  // Flap (A, Up, or Enter — zero conflict with Start pause!)
  if ((tapped(A) || tapped(Up) || tapped(Enter)) && now - lastFlapMs > 70) {
    lastFlapMs = now;
    waitingForFlap = false;
    birdV = -5.8f;
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    animTick++;

    if (waitingForFlap) {
      birdY = 108.0f + sinf(animTick * 0.14f) * 5.0f;
      groundScroll += 2;
    } else {
      float speed = 3.0f + min(score / 8, 5) * 0.25f;
      groundScroll += (int)speed;
      if (animTick % 2 == 0) cloudScroll++;

      birdV += 0.45f;
      if (birdV > 7.5f) birdV = 7.5f;
      birdY += birdV;

      auto triggerCrash = [&]() {
        gameOver = true;
        savedRank = HighScoreManager::saveScore("flappy", score);
        loadBestScore();
        SoundManager::play(SoundManager::SOUND_PLAYER_DEATH);
      };

      if (birdY + 7 >= GROUND_Y || birdY - 7 < 0) {
        triggerCrash();
      }

      for (int i = 0; i < NUM_PIPES && !gameOver; i++) {
        pipes[i].x -= speed;
        if (!pipes[i].scored && pipes[i].x + PIPE_W < BIRD_X) {
          pipes[i].scored = true;
          score++;
          if ((unsigned long)score > bestScore) bestScore = score;
          SoundManager::play(SoundManager::SOUND_COIN);
        }
        if (pipes[i].x < -PIPE_W - 6) {
          float maxX = 0;
          for (int j = 0; j < NUM_PIPES; j++) if (pipes[j].x > maxX) maxX = pipes[j].x;
          pipes[i].x = maxX + 175.0f;
          pipes[i].gapY = random(36, GROUND_Y - PIPE_GAP - 36);
          pipes[i].scored = false;
        }
        // Collision
        if (BIRD_X + 6 > pipes[i].x && BIRD_X - 6 < pipes[i].x + PIPE_W) {
          if (birdY - 6 < pipes[i].gapY || birdY + 6 > pipes[i].gapY + PIPE_GAP) {
            triggerCrash();
          }
        }
      }
    }

    renderGame();
  }

  updateButtons();
  delay(6);
}

} // namespace FlappyGame
