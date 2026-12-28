#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace DinoGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int GROUND_Y = 198;
inline const int DINO_X = 46;

// ===================== OBSTACLES =====================
enum ObsType { CACTUS_SMALL, CACTUS_TALL, CACTUS_DOUBLE, PTERO_LOW, PTERO_MID };

struct Obstacle {
  float x;
  int y, w, h;
  ObsType type;
  bool active;
};

inline const int MAX_OBS = 3;
inline Obstacle obs[MAX_OBS];

// ===================== STATE =====================
inline float dinoY = GROUND_Y - 34;
inline float dinoV = 0;
inline bool isJumping = false;
inline bool isDucking = false;
inline int groundOffset = 0;
inline int cloudOffset = 0;

inline int score = 0;
inline int distAccum = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;
inline float runSpeed = 4.2f;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline const unsigned long FRAME_MS = 33;
inline const unsigned long DEBOUNCE_MS = 140;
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
  int cnt = HighScoreManager::loadScores("dino", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void spawnObstacle(int slot, float xPos) {
  int roll = random(0, score >= 120 ? 10 : 7);
  Obstacle& o = obs[slot];
  o.active = true;
  o.x = xPos;
  if (roll < 3) {
    o.type = CACTUS_SMALL; o.w = 14; o.h = 26; o.y = GROUND_Y - o.h;
  } else if (roll < 5) {
    o.type = CACTUS_TALL;  o.w = 16; o.h = 36; o.y = GROUND_Y - o.h;
  } else if (roll < 7) {
    o.type = CACTUS_DOUBLE; o.w = 28; o.h = 28; o.y = GROUND_Y - o.h;
  } else if (roll < 9) {
    o.type = PTERO_MID;    o.w = 26; o.h = 16; o.y = GROUND_Y - 40; // Duck under!
  } else {
    o.type = PTERO_LOW;    o.w = 26; o.h = 16; o.y = GROUND_Y - 22; // Jump over!
  }
}

inline void resetGame() {
  dinoY = GROUND_Y - 34;
  dinoV = 0;
  isJumping = false;
  isDucking = false;
  score = 0;
  distAccum = 0;
  savedRank = 0;
  runSpeed = 4.2f;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  for (int i = 0; i < MAX_OBS; i++) obs[i].active = false;
  spawnObstacle(0, 340);
  spawnObstacle(1, 520);
  loadBestScore();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

// ===================== DRAWING =====================
inline void drawDino(int x, int y, bool duck, bool dead) {
  uint16_t bodyCol = 0x2E80;
  uint16_t bellyCol = TFT_YELLOW;
  uint16_t darkCol = 0x1B60;

  if (duck && !isJumping) {
    // Low crouched dino (34w x 20h, feet at GROUND_Y)
    int dy = GROUND_Y - 20;
    // Tail
    animSprite.fillTriangle(x - 6, dy + 6, x + 4, dy + 4, x + 4, dy + 12, bodyCol);
    // Horizontal body
    animSprite.fillRoundRect(x + 2, dy + 2, 22, 12, 3, bodyCol);
    animSprite.fillRect(x + 6, dy + 10, 14, 3, bellyCol);
    // Head forward
    animSprite.fillRoundRect(x + 22, dy, 13, 11, 2, bodyCol);
    animSprite.fillRect(x + 27, dy + 2, 3, 3, TFT_WHITE);
    animSprite.drawPixel(x + 29, dy + 3, TFT_BLACK);
    // Legs
    int step = ((animTick / 4) % 2 == 0) ? 0 : 4;
    animSprite.fillRect(x + 7 + step, dy + 14, 4, 6, darkCol);
    animSprite.fillRect(x + 17 - step, dy + 14, 4, 6, darkCol);
    return;
  }

  // Standing / Running / Jumping dino (26w x 34h)
  // Tail
  animSprite.fillTriangle(x - 4, y + 18, x + 6, y + 14, x + 6, y + 24, bodyCol);
  // Torso
  animSprite.fillRoundRect(x + 4, y + 10, 14, 16, 4, bodyCol);
  animSprite.fillRect(x + 11, y + 14, 6, 10, bellyCol);
  // Head
  animSprite.fillRoundRect(x + 10, y, 15, 12, 3, bodyCol);
  animSprite.fillRect(x + 18, y + 8, 7, 2, darkCol); // Mouth line
  // Eye
  if (dead) {
    animSprite.drawLine(x + 14, y + 2, x + 17, y + 5, TFT_RED);
    animSprite.drawLine(x + 17, y + 2, x + 14, y + 5, TFT_RED);
  } else {
    animSprite.fillRect(x + 14, y + 2, 3, 3, TFT_WHITE);
    animSprite.drawPixel(x + 16, y + 3, TFT_BLACK);
  }
  // Tiny arm
  animSprite.fillRect(x + 18, y + 15, 5, 3, darkCol);
  // Legs
  if (isJumping) {
    animSprite.fillRect(x + 6, y + 26, 4, 8, darkCol);
    animSprite.fillRect(x + 13, y + 26, 4, 8, darkCol);
  } else {
    int leg = (animTick / 4) % 2;
    animSprite.fillRect(x + 6, y + 26, 4, leg == 0 ? 8 : 5, darkCol);
    animSprite.fillRect(x + 13, y + 26, 4, leg == 1 ? 8 : 5, darkCol);
  }
}

inline void drawCactusUnit(int x, int bottomY, int h) {
  uint16_t c = 0x2580;
  uint16_t hi = 0x3F20;
  int topY = bottomY - h;
  animSprite.fillRoundRect(x + 4, topY, 6, h, 2, c);
  animSprite.drawFastVLine(x + 6, topY + 2, h - 4, hi);
  // Left arm
  animSprite.fillRect(x, topY + h / 3, 4, 4, c);
  animSprite.fillRect(x, topY + h / 3 - 6, 3, 8, c);
  // Right arm
  animSprite.fillRect(x + 10, topY + h / 2, 4, 4, c);
  animSprite.fillRect(x + 11, topY + h / 2 - 7, 3, 9, c);
}

inline void drawObstacle(const Obstacle& o) {
  int ox = (int)o.x;
  if (o.type == CACTUS_SMALL || o.type == CACTUS_TALL) {
    drawCactusUnit(ox, GROUND_Y, o.h);
  } else if (o.type == CACTUS_DOUBLE) {
    drawCactusUnit(ox, GROUND_Y, 28);
    drawCactusUnit(ox + 13, GROUND_Y, 22);
  } else {
    // Pterodactyl
    int flap = ((animTick / 5) % 2 == 0) ? -7 : 7;
    animSprite.fillTriangle(ox, o.y + 8, ox + 10, o.y + 4, ox + 10, o.y + 11, TFT_ORANGE); // Beak
    animSprite.fillEllipse(ox + 16, o.y + 8, 8, 4, 0xD320); // Body
    animSprite.fillTriangle(ox + 10, o.y + 7, ox + 20, o.y + 7, ox + 15, o.y + 7 + flap, TFT_YELLOW); // Wing
    animSprite.drawPixel(ox + 10, o.y + 6, TFT_BLACK);
  }
}

inline void drawMenu() {
  animSprite.fillSprite(0x0842);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_YELLOW);

  animSprite.setTextColor(TFT_YELLOW, 0x0842);
  animSprite.setTextSize(3);
  animSprite.setCursor(86, 28);
  animSprite.print("DINO RUN");

  drawDino(146, 68, false, false);

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x0842);
  animSprite.setCursor(54, 118);
  animSprite.print("UP / A / ENTER : Jump");
  animSprite.setCursor(54, 134);
  animSprite.print("DOWN           : Duck / Fast-Drop");
  animSprite.setCursor(54, 150);
  animSprite.print("START          : Pause   B: Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_GREEN, 0x0842);
  animSprite.setCursor(68, 194);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame() {
  bool night = ((score / 400) % 2 == 1);
  uint16_t skyCol = night ? 0x0842 : 0x665F;
  uint16_t gndCol = night ? 0x4208 : 0xCE08;
  uint16_t txtCol = night ? TFT_WHITE : TFT_BLACK;

  animSprite.fillSprite(skyCol);

  // Sun / Moon & clouds
  if (night) {
    animSprite.fillCircle(266, 36, 10, TFT_LIGHTGREY);
    animSprite.fillCircle(270, 34, 8, skyCol);
  } else {
    animSprite.fillCircle(266, 36, 10, TFT_YELLOW);
  }
  for (int i = 0; i < 3; i++) {
    int cx = ((i * 120 - cloudOffset) % 360 + 360) % 360 - 20;
    animSprite.fillRoundRect(cx, 32 + (i % 2) * 24, 32, 10, 4, night ? 0x3186 : TFT_WHITE);
  }

  // Ground
  animSprite.fillRect(0, GROUND_Y, SCREEN_W, SCREEN_H - GROUND_Y, gndCol);
  animSprite.drawFastHLine(0, GROUND_Y, SCREEN_W, txtCol);
  for (int x = -(groundOffset % 24); x < SCREEN_W; x += 24) {
    animSprite.fillRect(x, GROUND_Y + 6, 8, 2, night ? TFT_DARKGREY : 0x9B20);
    animSprite.fillRect(x + 14, GROUND_Y + 14, 4, 2, night ? TFT_DARKGREY : 0x9B20);
  }

  // Obstacles
  for (int i = 0; i < MAX_OBS; i++) {
    if (obs[i].active) drawObstacle(obs[i]);
  }

  // Dino
  drawDino(DINO_X, (int)dinoY, isDucking, gameOver);

  // Score HUD
  animSprite.setTextSize(2);
  animSprite.setTextColor(txtCol, skyCol);
  animSprite.setCursor(10, 8);
  animSprite.print(score);

  if (bestScore > 0) {
    animSprite.setTextSize(1);
    animSprite.setCursor(180, 12);
    animSprite.print("HI ");
    animSprite.print(bestScore);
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
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; animTick++; drawMenu(); }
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

  // Jump (Up, A, or Enter) & Duck (Down)
  isDucking = buttons[Down].pressed;
  if ((buttons[Up].pressed || buttons[A].pressed || buttons[Enter].pressed) && !isJumping && !isDucking) {
    dinoV = -10.8f;
    isJumping = true;
    SoundManager::play(SoundManager::SOUND_MENU_SELECT);
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    animTick++;

    runSpeed = min(9.0f, 4.2f + score * 0.004f);
    groundOffset += (int)runSpeed;
    if (animTick % 3 == 0) cloudOffset++;

    distAccum += (int)runSpeed;
    if (distAccum >= 10) {
      int pts = distAccum / 10;
      distAccum %= 10;
      int oldMilestone = score / 100;
      score += pts;
      if ((unsigned long)score > bestScore) bestScore = score;
      if (score / 100 > oldMilestone) SoundManager::play(SoundManager::SOUND_COIN);
    }

    // Dino physics
    if (isJumping) {
      dinoV += isDucking ? 1.8f : 0.78f;
      dinoY += dinoV;
      if (dinoY >= GROUND_Y - 34) {
        dinoY = GROUND_Y - 34;
        dinoV = 0;
        isJumping = false;
      }
    }

    // Dino hitbox (forgiving inner box)
    int dLeft = DINO_X + 5;
    int dRight = (isDucking && !isJumping) ? (DINO_X + 32) : (DINO_X + 21);
    int dTop = (isDucking && !isJumping) ? (GROUND_Y - 18) : ((int)dinoY + 4);
    int dBot = (isDucking && !isJumping) ? (GROUND_Y - 2) : ((int)dinoY + 31);

    // Move obstacles & check collisions
    float rightmost = 0;
    for (int i = 0; i < MAX_OBS; i++) {
      if (obs[i].active && obs[i].x > rightmost) rightmost = obs[i].x;
    }

    for (int i = 0; i < MAX_OBS; i++) {
      if (!obs[i].active) continue;
      obs[i].x -= runSpeed;
      if (obs[i].x + obs[i].w < -10) {
        float gap = random(155, 250) + runSpeed * 8.0f;
        float nx = max((float)SCREEN_W + 20.0f, rightmost + gap);
        rightmost = nx;
        spawnObstacle(i, nx);
      }
      // Collision
      int oL = (int)obs[i].x + 3;
      int oR = (int)obs[i].x + obs[i].w - 3;
      int oT = obs[i].y + 3;
      int oB = obs[i].y + obs[i].h - 2;
      if (dRight > oL && dLeft < oR && dBot > oT && dTop < oB) {
        gameOver = true;
        savedRank = HighScoreManager::saveScore("dino", score);
        loadBestScore();
        SoundManager::play(SoundManager::SOUND_GAME_OVER);
        break;
      }
    }

    renderGame();
  }

  updateButtons();
  delay(6);
}

} // namespace DinoGame
