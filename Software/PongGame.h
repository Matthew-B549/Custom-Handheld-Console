#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace PongGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int PADDLE_W = 6;
inline const int PADDLE_H = 42;
inline const int PLAYER_X = 12;
inline const int CPU_X = SCREEN_W - 12 - PADDLE_W;
inline const int BALL_R = 4;

inline const uint16_t COL_COURT = 0x0385; // Rich tennis-table green

// ===================== SETTINGS =====================
inline int selectedMenuRow = 0;
inline int diffSetting = 1;      // 0=Easy, 1=Med, 2=Hard
inline int winScoreSetting = 5;  // 3..10
inline int ballSpeedSetting = 1; // 0=Slow, 1=Med, 2=Fast

inline const char* DIFF_LABELS[3]  = { "EASY", "MED", "HARD" };
inline const char* SPEED_LABELS[3] = { "SLOW", "MED", "FAST" };

// ===================== STATE =====================
inline float playerY = 99.0f;
inline float cpuY = 99.0f;
inline float cpuTargetY = 99.0f;
inline float ballX = 160.0f, ballY = 120.0f;
inline float ballVX = 3.0f, ballVY = 2.0f;
inline float trailX[4], trailY[4];

inline float cpuSpeed = 2.6f;
inline int cpuAimError = 24;
inline float maxBallSpeed = 7.0f;

inline int playerScore = 0;
inline int cpuScore = 0;
inline int rallyCount = 0;
inline int bestRally = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool servePending = false;
inline bool serveRight = true;
inline unsigned long serveStartMs = 0;

inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline const unsigned long FRAME_MS = 16; // Smooth 60 FPS!
inline const unsigned long DEBOUNCE_MS = 150;
inline int aiTick = 0;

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
  int cnt = HighScoreManager::loadScores("pong", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void applySettings() {
  if (diffSetting == 0)      { cpuSpeed = 1.9f; cpuAimError = 42; }
  else if (diffSetting == 1) { cpuSpeed = 2.8f; cpuAimError = 22; }
  else                       { cpuSpeed = 3.8f; cpuAimError = 8;  }

  if (ballSpeedSetting == 0)      maxBallSpeed = 5.5f;
  else if (ballSpeedSetting == 1) maxBallSpeed = 7.5f;
  else                            maxBallSpeed = 9.5f;
}

inline void resetBall(bool toRight) {
  ballX = SCREEN_W * 0.5f;
  ballY = SCREEN_H * 0.5f;
  float startSpd = (ballSpeedSetting == 0) ? 2.8f : (ballSpeedSetting == 1) ? 3.5f : 4.2f;
  ballVX = toRight ? startSpd : -startSpd;
  ballVY = (random(0, 2) == 0 ? 1.0f : -1.0f) * (1.2f + random(0, 15) / 10.0f);
  for (int i = 0; i < 4; i++) { trailX[i] = ballX; trailY[i] = ballY; }
  rallyCount = 0;
}

inline void startMatch() {
  applySettings();
  playerScore = 0;
  cpuScore = 0;
  rallyCount = 0;
  bestRally = 0;
  savedRank = 0;
  playerY = (SCREEN_H - PADDLE_H) * 0.5f;
  cpuY = playerY;
  cpuTargetY = playerY;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  servePending = true;
  serveRight = true;
  serveStartMs = millis();
  resetBall(true);
  loadBestScore();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline float predictBallY() {
  if (ballVX <= 0.05f) return SCREEN_H * 0.5f;
  float tx = ballX, ty = ballY, vy = ballVY;
  int guard = 0;
  while (tx < CPU_X && guard < 200) {
    tx += ballVX;
    ty += vy;
    if (ty <= BALL_R + 2) { ty = BALL_R + 2; vy = -vy; }
    else if (ty >= SCREEN_H - BALL_R - 2) { ty = SCREEN_H - BALL_R - 2; vy = -vy; }
    guard++;
  }
  return ty;
}

// ===================== RENDERING =====================
inline void drawSlider(int x, int y, int w, int val, int minV, int maxV, bool sel) {
  animSprite.fillRect(x, y, w, 12, sel ? 0x2104 : 0x1082);
  animSprite.drawRect(x, y, w, 12, sel ? TFT_YELLOW : TFT_DARKGREY);
  int fw = (maxV > minV) ? ((val - minV) * (w - 4)) / (maxV - minV) : (w - 4);
  if (fw > 0) animSprite.fillRect(x + 2, y + 2, fw, 8, sel ? TFT_YELLOW : TFT_CYAN);
}

inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_GREEN);

  animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
  animSprite.setTextSize(3);
  animSprite.setCursor(124, 20);
  animSprite.print("PONG");
  animSprite.drawFastHLine(28, 50, 264, TFT_DARKGREY);

  const char* labels[3] = { "DIFFICULTY", "WIN SCORE", "BALL SPEED" };
  for (int i = 0; i < 3; i++) {
    int y = 62 + i * 40;
    bool sel = (i == selectedMenuRow);
    animSprite.setTextSize(1);
    animSprite.setTextColor(sel ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(26, y);
    animSprite.print(sel ? "> " : "  ");
    animSprite.print(labels[i]);

    if (i == 0) {
      drawSlider(36, y + 12, 180, diffSetting, 0, 2, sel);
      animSprite.setCursor(228, y + 14);
      animSprite.print(DIFF_LABELS[diffSetting]);
    } else if (i == 1) {
      drawSlider(36, y + 12, 180, winScoreSetting, 3, 10, sel);
      animSprite.setCursor(228, y + 14);
      animSprite.print(winScoreSetting);
    } else {
      drawSlider(36, y + 12, 180, ballSpeedSetting, 0, 2, sel);
      animSprite.setCursor(228, y + 14);
      animSprite.print(SPEED_LABELS[ballSpeedSetting]);
    }
  }

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(32, 184);
  animSprite.print("UP/DN:Select  L/R:Adjust  B:Back");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
  animSprite.setCursor(68, 202);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame() {
  animSprite.fillSprite(COL_COURT);

  // Outer court border & center dashed line
  animSprite.drawRect(2, 2, SCREEN_W - 4, SCREEN_H - 4, TFT_WHITE);
  for (int y = 6; y < SCREEN_H - 6; y += 12) {
    animSprite.fillRect(SCREEN_W / 2 - 1, y, 2, 6, 0xAD55);
  }

  // Scores
  animSprite.setTextSize(3);
  animSprite.setTextColor(TFT_WHITE, COL_COURT);
  animSprite.setCursor(116, 12);
  animSprite.print(playerScore);
  animSprite.setCursor(186, 12);
  animSprite.print(cpuScore);

  // Subtle rally indicator
  if (rallyCount >= 3) {
    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, COL_COURT);
    animSprite.setCursor(134, 224);
    animSprite.print("RALLY ");
    animSprite.print(rallyCount);
  }

  // Paddles
  animSprite.fillRoundRect(PLAYER_X, (int)playerY, PADDLE_W, PADDLE_H, 2, TFT_CYAN);
  animSprite.drawRoundRect(PLAYER_X, (int)playerY, PADDLE_W, PADDLE_H, 2, TFT_WHITE);
  animSprite.fillRoundRect(CPU_X, (int)cpuY, PADDLE_W, PADDLE_H, 2, TFT_ORANGE);
  animSprite.drawRoundRect(CPU_X, (int)cpuY, PADDLE_W, PADDLE_H, 2, TFT_WHITE);

  // Ball & subtle trail
  if (!servePending && !gameOver) {
    for (int i = 3; i >= 1; i--) {
      animSprite.fillCircle((int)trailX[i], (int)trailY[i], max(1, BALL_R - i), 0x4E68);
    }
    animSprite.fillCircle((int)ballX, (int)ballY, BALL_R, TFT_YELLOW);
    animSprite.drawCircle((int)ballX, (int)ballY, BALL_R, TFT_WHITE);
  } else if (servePending && !gameOver) {
    animSprite.fillCircle(SCREEN_W / 2, SCREEN_H / 2, BALL_R, TFT_WHITE);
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
    bool won = (playerScore > cpuScore);
    animSprite.fillRect(54, 52, 212, 134, TFT_BLACK);
    animSprite.drawRect(52, 50, 216, 138, won ? TFT_GREEN : TFT_RED);
    animSprite.setTextColor(won ? TFT_GREEN : TFT_RED, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(won ? 106 : 100, 62);
    animSprite.print(won ? "YOU WIN!" : "CPU WINS");

    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setCursor(86, 92);
    animSprite.print("SCORE: ");
    animSprite.print(playerScore);
    animSprite.print(" - ");
    animSprite.print(cpuScore);

    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(86, 110);
    animSprite.print("BEST RALLY: ");
    animSprite.print(bestRally);

    if (bestScore > 0) {
      animSprite.setCursor(86, 126);
      animSprite.print("HIGH SCORE: ");
      animSprite.print(bestScore);
    }

    if (savedRank > 0 && savedRank <= HighScoreManager::MAX_SCORES) {
      animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
      animSprite.setCursor(86, 142);
      animSprite.print("RANK: #");
      animSprite.print(savedRank);
    }

    animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
    animSprite.setCursor(74, 162);
    animSprite.print("START: Rematch  B: Quit");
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
    delay(4);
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
    delay(4);
    return;
  }

  if (onMenu) {
    if (tapped(Up) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      selectedMenuRow = (selectedMenuRow + 2) % 3;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if (tapped(Down) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      selectedMenuRow = (selectedMenuRow + 1) % 3;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if (tapped(Left) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (selectedMenuRow == 0) diffSetting = max(0, diffSetting - 1);
      else if (selectedMenuRow == 1) winScoreSetting = max(3, winScoreSetting - 1);
      else ballSpeedSetting = max(0, ballSpeedSetting - 1);
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if (tapped(Right) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (selectedMenuRow == 0) diffSetting = min(2, diffSetting + 1);
      else if (selectedMenuRow == 1) winScoreSetting = min(10, winScoreSetting + 1);
      else ballSpeedSetting = min(2, ballSpeedSetting + 1);
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onMenu = false;
      startMatch();
    }
    if (now - lastFrameMs >= 33) { lastFrameMs = now; drawMenu(); }
    updateButtons();
    delay(6);
    return;
  }

  if (gameOver) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      startMatch();
    }
    if (now - lastFrameMs >= 33) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(6);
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
    if (now - lastFrameMs >= 33) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(6);
    return;
  }

  if (gamePaused) {
    if (now - lastFrameMs >= 33) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(6);
    return;
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;

    // Player paddle
    if (buttons[Up].pressed)   playerY = max(4.0f, playerY - 4.0f);
    if (buttons[Down].pressed) playerY = min((float)(SCREEN_H - PADDLE_H - 4), playerY + 4.0f);

    // CPU paddle
    aiTick++;
    if (aiTick % 8 == 0) {
      if (ballVX > 0 && ballX > SCREEN_W * 0.35f) {
        cpuTargetY = predictBallY() + random(-cpuAimError, cpuAimError + 1) - PADDLE_H * 0.5f;
      } else {
        cpuTargetY = (SCREEN_H - PADDLE_H) * 0.5f + random(-14, 15);
      }
    }
    float cpuCenter = cpuY + PADDLE_H * 0.5f;
    float tgtCenter = cpuTargetY + PADDLE_H * 0.5f;
    if (fabsf(cpuCenter - tgtCenter) > 3.0f) {
      cpuY += (cpuCenter < tgtCenter) ? cpuSpeed : -cpuSpeed;
      cpuY = constrain(cpuY, 4.0f, (float)(SCREEN_H - PADDLE_H - 4));
    }

    if (servePending) {
      if (now - serveStartMs >= 600) {
        servePending = false;
        resetBall(serveRight);
      }
    } else {
      for (int i = 3; i > 0; i--) { trailX[i] = trailX[i - 1]; trailY[i] = trailY[i - 1]; }
      trailX[0] = ballX; trailY[0] = ballY;

      ballX += ballVX;
      ballY += ballVY;

      // Top / bottom wall bounce
      if (ballY - BALL_R <= 3) {
        ballY = 3 + BALL_R;
        ballVY = fabsf(ballVY);
        SoundManager::play(SoundManager::SOUND_MENU_MOVE);
      } else if (ballY + BALL_R >= SCREEN_H - 3) {
        ballY = SCREEN_H - 3 - BALL_R;
        ballVY = -fabsf(ballVY);
        SoundManager::play(SoundManager::SOUND_MENU_MOVE);
      }

      // Player paddle hit
      if (ballVX < 0 && ballX - BALL_R <= PLAYER_X + PADDLE_W && ballX + BALL_R >= PLAYER_X &&
          ballY + BALL_R >= playerY && ballY - BALL_R <= playerY + PADDLE_H) {
        ballX = PLAYER_X + PADDLE_W + BALL_R + 1;
        float rel = ((ballY - (playerY + PADDLE_H * 0.5f)) / (PADDLE_H * 0.5f));
        ballVX = min(maxBallSpeed, fabsf(ballVX) + 0.35f);
        ballVY = constrain(rel * 4.5f, -4.5f, 4.5f);
        if (fabsf(ballVY) < 0.6f) ballVY = (ballVY >= 0 ? 0.8f : -0.8f);
        rallyCount++;
        if (rallyCount > bestRally) bestRally = rallyCount;
        SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
      }

      // CPU paddle hit
      if (ballVX > 0 && ballX + BALL_R >= CPU_X && ballX - BALL_R <= CPU_X + PADDLE_W &&
          ballY + BALL_R >= cpuY && ballY - BALL_R <= cpuY + PADDLE_H) {
        ballX = CPU_X - BALL_R - 1;
        float rel = ((ballY - (cpuY + PADDLE_H * 0.5f)) / (PADDLE_H * 0.5f));
        ballVX = -min(maxBallSpeed, fabsf(ballVX) + 0.35f);
        ballVY = constrain(rel * 4.5f, -4.5f, 4.5f);
        if (fabsf(ballVY) < 0.6f) ballVY = (ballVY >= 0 ? 0.8f : -0.8f);
        rallyCount++;
        if (rallyCount > bestRally) bestRally = rallyCount;
        SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
      }

      // Scoring
      auto checkMatchEnd = [&]() {
        if (playerScore >= winScoreSetting || cpuScore >= winScoreSetting) {
          gameOver = true;
          if (playerScore >= winScoreSetting) {
            unsigned long pts = (unsigned long)(playerScore - cpuScore) * 100UL + (unsigned long)bestRally * 25UL + (unsigned long)(diffSetting + 1) * 100UL;
            savedRank = HighScoreManager::saveScore("pong", pts);
            loadBestScore();
            SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
          } else {
            SoundManager::play(SoundManager::SOUND_GAME_OVER);
          }
        }
      };

      if (ballX < -BALL_R) {
        cpuScore++;
        SoundManager::play(SoundManager::SOUND_PLAYER_HURT);
        checkMatchEnd();
        if (!gameOver) { servePending = true; serveRight = true; serveStartMs = now; }
      } else if (ballX > SCREEN_W + BALL_R) {
        playerScore++;
        SoundManager::play(SoundManager::SOUND_COIN);
        checkMatchEnd();
        if (!gameOver) { servePending = true; serveRight = false; serveStartMs = now; }
      }
    }

    renderGame();
  }

  updateButtons();
  delay(4);
}

} // namespace PongGame
