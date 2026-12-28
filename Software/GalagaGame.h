#pragma once
#include <Arduino.h>
#include <math.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace GalagaGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int HUD_H = 16;
inline const int SHIP_Y = 218;

// ===================== ENTITIES =====================
inline const int FORM_COLS = 6;
inline const int FORM_ROWS = 4;
inline const int TOTAL_ENEMIES = FORM_COLS * FORM_ROWS;

struct Enemy {
  float x, y;
  float homeX, homeY;
  int type;   // 0=bee (green, 1hp), 1=butterfly (yellow, 1hp), 2=boss (red, 2hp)
  int hp;
  bool alive;
  bool diving;
  float divePhase;
  float diveTargetX;
  float diveSpeed;
};

struct Bullet {
  float x, y, vx, vy;
  bool active;
};

struct Particle {
  float x, y, vx, vy;
  uint16_t color;
  int life;
};

struct Star {
  int x, y, spd;
  uint16_t color;
};

inline Enemy enemies[TOTAL_ENEMIES];
inline const int MAX_PLAYER_BULLETS = 3;
inline const int MAX_ENEMY_BULLETS = 6;
inline const int MAX_PARTICLES = 30;
inline const int NUM_STARS = 48;

inline Bullet pBullets[MAX_PLAYER_BULLETS];
inline Bullet eBullets[MAX_ENEMY_BULLETS];
inline Particle particles[MAX_PARTICLES];
inline Star stars[NUM_STARS];
inline int particleCount = 0;

// ===================== STATE =====================
inline float shipX = 160;
inline int score = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;
inline int lives = 3;
inline int wave = 1;
inline float formOffsetX = 0;
inline float formDir = 1.0f;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;
inline unsigned long invulnUntil = 0;
inline unsigned long waveBannerUntil = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline unsigned long lastShotMs = 0;
inline unsigned long lastEnemyShotMs = 0;
inline unsigned long lastDiveMs = 0;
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
  int cnt = HighScoreManager::loadScores("galaga", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void initStars() {
  for (int i = 0; i < NUM_STARS; i++) {
    stars[i].x = random(0, SCREEN_W);
    stars[i].y = random(HUD_H, SCREEN_H);
    stars[i].spd = random(1, 4);
    int c = random(0, 4);
    stars[i].color = (c == 0) ? TFT_WHITE : (c == 1) ? TFT_CYAN : (c == 2) ? TFT_YELLOW : TFT_DARKGREY;
  }
}

inline void spawnExplosion(float x, float y, uint16_t c1, uint16_t c2) {
  for (int i = 0; i < 10 && particleCount < MAX_PARTICLES; i++) {
    float a = random(0, 360) * 0.0174533f;
    float s = 1.0f + random(0, 22) / 10.0f;
    particles[particleCount++] = { x, y, cosf(a) * s, sinf(a) * s, (i % 2 == 0) ? c1 : c2, (int)random(8, 18) };
  }
}

inline void initWave() {
  formOffsetX = 0;
  formDir = 1.0f;
  for (int r = 0; r < FORM_ROWS; r++) {
    for (int c = 0; c < FORM_COLS; c++) {
      int idx = r * FORM_COLS + c;
      int type = (r == 0) ? 2 : (r == 1) ? 1 : 0;
      enemies[idx].homeX = 65.0f + c * 38.0f;
      enemies[idx].homeY = 36.0f + r * 24.0f;
      enemies[idx].x = enemies[idx].homeX;
      enemies[idx].y = enemies[idx].homeY;
      enemies[idx].type = type;
      enemies[idx].hp = (type == 2) ? 2 : 1;
      enemies[idx].alive = true;
      enemies[idx].diving = false;
      enemies[idx].divePhase = 0;
      enemies[idx].diveTargetX = 160;
      enemies[idx].diveSpeed = 2.6f + min(wave, 8) * 0.25f;
    }
  }
  for (int i = 0; i < MAX_ENEMY_BULLETS; i++) eBullets[i].active = false;
  waveBannerUntil = millis() + 1400;
}

inline void resetGame() {
  score = 0;
  savedRank = 0;
  lives = 3;
  wave = 1;
  shipX = 160;
  particleCount = 0;
  for (int i = 0; i < MAX_PLAYER_BULLETS; i++) pBullets[i].active = false;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  invulnUntil = millis() + 1800;
  lastEnemyShotMs = millis();
  lastDiveMs = millis();
  loadBestScore();
  initStars();
  initWave();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

// ===================== RENDERING =====================
inline void drawShip(int x, int y) {
  animSprite.fillTriangle(x, y - 10, x - 7, y + 3, x + 7, y + 3, TFT_WHITE);
  animSprite.fillTriangle(x - 6, y - 1, x - 13, y + 5, x - 6, y + 5, TFT_CYAN);
  animSprite.fillTriangle(x + 6, y - 1, x + 13, y + 5, x + 6, y + 5, TFT_CYAN);
  animSprite.fillRect(x - 13, y + 4, 3, 3, TFT_RED);
  animSprite.fillRect(x + 11, y + 4, 3, 3, TFT_RED);
  animSprite.fillCircle(x, y - 3, 2, TFT_BLUE);
  animSprite.fillRect(x - 2, y + 3, 5, 3, (animTick % 2 == 0) ? TFT_YELLOW : TFT_ORANGE);
}

inline void drawEnemy(const Enemy& e) {
  int x = (int)e.x;
  int y = (int)e.y;
  uint16_t col;
  if (e.type == 2) col = (e.hp == 2) ? TFT_RED : TFT_MAGENTA;
  else if (e.type == 1) col = TFT_YELLOW;
  else col = TFT_GREEN;

  int wingFlap = ((animTick / 6) % 2 == 0) ? 0 : 2;
  animSprite.fillRoundRect(x - 6, y - 5, 12, 10, 3, col);
  animSprite.fillTriangle(x - 6, y - 1, x - 11, y + 3 - wingFlap, x - 6, y + 4, col);
  animSprite.fillTriangle(x + 6, y - 1, x + 11, y + 3 - wingFlap, x + 6, y + 4, col);
  animSprite.fillRect(x - 4, y - 2, 2, 2, TFT_WHITE);
  animSprite.fillRect(x + 2, y - 2, 2, 2, TFT_WHITE);
  animSprite.drawPixel(x - 3, y - 1, TFT_BLACK);
  animSprite.drawPixel(x + 3, y - 1, TFT_BLACK);
  if (e.type == 2) {
    animSprite.drawFastHLine(x - 4, y - 6, 9, TFT_YELLOW);
  }
}

inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  for (int i = 0; i < NUM_STARS; i++) animSprite.drawPixel(stars[i].x, stars[i].y, stars[i].color);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);

  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setTextSize(3);
  animSprite.setCursor(104, 28);
  animSprite.print("GALAGA");

  drawShip(160, 82);

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(64, 110);
  animSprite.print("LEFT/RIGHT : Move Fighter");
  animSprite.setCursor(64, 126);
  animSprite.print("A / ENTER  : Fire Laser");
  animSprite.setCursor(64, 142);
  animSprite.print("START      : Pause   B: Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
  animSprite.setCursor(68, 194);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame(unsigned long now) {
  animSprite.fillSprite(TFT_BLACK);
  for (int i = 0; i < NUM_STARS; i++) animSprite.drawPixel(stars[i].x, stars[i].y, stars[i].color);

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
  animSprite.print("STAGE ");
  animSprite.print(wave);

  for (int i = 0; i < lives; i++) {
    int lx = 266 + i * 16;
    animSprite.fillTriangle(lx, 3, lx - 4, 13, lx + 4, 13, TFT_WHITE);
  }

  for (int i = 0; i < TOTAL_ENEMIES; i++) {
    if (enemies[i].alive) drawEnemy(enemies[i]);
  }

  for (int i = 0; i < MAX_PLAYER_BULLETS; i++) {
    if (pBullets[i].active) animSprite.fillRect((int)pBullets[i].x - 1, (int)pBullets[i].y, 3, 8, TFT_YELLOW);
  }
  for (int i = 0; i < MAX_ENEMY_BULLETS; i++) {
    if (eBullets[i].active) animSprite.fillCircle((int)eBullets[i].x, (int)eBullets[i].y, 2, TFT_RED);
  }

  if (!gameOver && (now >= invulnUntil || ((now / 90) % 2 == 0))) {
    drawShip((int)shipX, SHIP_Y);
  }

  for (int i = 0; i < particleCount; i++) {
    animSprite.fillRect((int)particles[i].x, (int)particles[i].y, 2, 2, particles[i].color);
  }

  if (now < waveBannerUntil && !gameOver && !gamePaused && !quitConfirm) {
    animSprite.fillRect(102, 108, 116, 24, TFT_BLACK);
    animSprite.drawRect(102, 108, 116, 24, TFT_CYAN);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setTextSize(1);
    animSprite.setCursor(132, 116);
    animSprite.print("STAGE ");
    animSprite.print(wave);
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
  initStars();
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
    if (now - lastFrameMs >= FRAME_MS) {
      lastFrameMs = now;
      for (int i = 0; i < NUM_STARS; i++) {
        stars[i].y += stars[i].spd;
        if (stars[i].y >= SCREEN_H) { stars[i].y = HUD_H; stars[i].x = random(0, SCREEN_W); }
      }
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
  if ((buttons[A].pressed || buttons[Enter].pressed) && now - lastShotMs >= 180) {
    for (int i = 0; i < MAX_PLAYER_BULLETS; i++) {
      if (!pBullets[i].active) {
        pBullets[i] = { shipX, (float)(SHIP_Y - 12), 0, -7.5f, true };
        lastShotMs = now;
        SoundManager::play(SoundManager::SOUND_LASER);
        break;
      }
    }
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    animTick++;

    // Stars
    for (int i = 0; i < NUM_STARS; i++) {
      stars[i].y += stars[i].spd;
      if (stars[i].y >= SCREEN_H) { stars[i].y = HUD_H; stars[i].x = random(0, SCREEN_W); }
    }

    // Player move
    if (buttons[Left].pressed)  shipX = max(16.0f, shipX - 4.5f);
    if (buttons[Right].pressed) shipX = min((float)(SCREEN_W - 16), shipX + 4.5f);

    // Formation sway
    formOffsetX += formDir * (0.9f + min(wave, 6) * 0.15f);
    if (formOffsetX > 36.0f) formDir = -1.0f;
    if (formOffsetX < -36.0f) formDir = 1.0f;

    // Trigger swoop dives
    unsigned long diveInterval = max(650UL, 1800UL - (unsigned long)wave * 150UL);
    if (now > waveBannerUntil && now - lastDiveMs >= diveInterval) {
      lastDiveMs = now;
      int cand[TOTAL_ENEMIES], cc = 0;
      for (int i = 0; i < TOTAL_ENEMIES; i++) {
        if (enemies[i].alive && !enemies[i].diving) cand[cc++] = i;
      }
      if (cc > 0) {
        int pick = cand[random(0, cc)];
        enemies[pick].diving = true;
        enemies[pick].divePhase = 0;
        enemies[pick].diveTargetX = shipX;
      }
    }

    // Enemy shooting
    unsigned long shotInterval = max(450UL, 1150UL - (unsigned long)wave * 90UL);
    if (now > waveBannerUntil && now - lastEnemyShotMs >= shotInterval) {
      lastEnemyShotMs = now;
      int cand[TOTAL_ENEMIES], cc = 0;
      for (int i = 0; i < TOTAL_ENEMIES; i++) {
        if (enemies[i].alive) cand[cc++] = i;
      }
      if (cc > 0) {
        int pick = cand[random(0, cc)];
        for (int b = 0; b < MAX_ENEMY_BULLETS; b++) {
          if (!eBullets[b].active) {
            float dx = shipX - enemies[pick].x;
            float dy = SHIP_Y - enemies[pick].y;
            float len = sqrtf(dx * dx + dy * dy);
            float spd = 3.2f + min(wave, 6) * 0.25f;
            eBullets[b] = { enemies[pick].x, enemies[pick].y + 6, (len > 1 ? dx / len * spd * 0.45f : 0), spd, true };
            break;
          }
        }
      }
    }

    // Update enemies
    bool anyAlive = false;
    for (int i = 0; i < TOTAL_ENEMIES; i++) {
      if (!enemies[i].alive) continue;
      anyAlive = true;
      if (!enemies[i].diving) {
        enemies[i].x = enemies[i].homeX + formOffsetX;
        enemies[i].y = enemies[i].homeY + sinf(animTick * 0.08f + i * 0.4f) * 2.0f;
      } else {
        enemies[i].divePhase += 0.09f;
        enemies[i].y += enemies[i].diveSpeed;
        float steer = (enemies[i].diveTargetX - enemies[i].x) * 0.03f;
        enemies[i].x += steer + sinf(enemies[i].divePhase * 2.2f) * 2.4f;
        enemies[i].x = constrain(enemies[i].x, 12.0f, (float)(SCREEN_W - 12));
        if (enemies[i].y > SCREEN_H + 10) {
          enemies[i].diving = false;
          enemies[i].x = enemies[i].homeX + formOffsetX;
          enemies[i].y = HUD_H + 8;
        }
      }
    }

    // Update player bullets
    for (int b = 0; b < MAX_PLAYER_BULLETS; b++) {
      if (!pBullets[b].active) continue;
      pBullets[b].y += pBullets[b].vy;
      if (pBullets[b].y < HUD_H) { pBullets[b].active = false; continue; }
      for (int i = 0; i < TOTAL_ENEMIES; i++) {
        if (!enemies[i].alive) continue;
        if (fabsf(pBullets[b].x - enemies[i].x) < 11.0f && fabsf(pBullets[b].y - enemies[i].y) < 9.0f) {
          pBullets[b].active = false;
          enemies[i].hp--;
          if (enemies[i].hp <= 0) {
            enemies[i].alive = false;
            int pts = (enemies[i].type == 0) ? 50 : (enemies[i].type == 1) ? 100 : 200;
            if (enemies[i].diving) pts *= 2;
            score += pts;
            if ((unsigned long)score > bestScore) bestScore = score;
            spawnExplosion(enemies[i].x, enemies[i].y, TFT_ORANGE, TFT_YELLOW);
            SoundManager::play(SoundManager::SOUND_EXPLOSION);
          } else {
            SoundManager::play(SoundManager::SOUND_SHIELD_HIT);
          }
          break;
        }
      }
    }

    // Update enemy bullets & player collision
    auto hitPlayer = [&]() {
      spawnExplosion(shipX, SHIP_Y, TFT_RED, TFT_YELLOW);
      lives--;
      shipX = 160;
      invulnUntil = now + 2200;
      if (lives <= 0) {
        gameOver = true;
        savedRank = HighScoreManager::saveScore("galaga", score);
        loadBestScore();
        SoundManager::play(SoundManager::SOUND_GAME_OVER);
      } else {
        SoundManager::play(SoundManager::SOUND_PLAYER_HURT);
      }
    };

    for (int b = 0; b < MAX_ENEMY_BULLETS; b++) {
      if (!eBullets[b].active) continue;
      eBullets[b].x += eBullets[b].vx;
      eBullets[b].y += eBullets[b].vy;
      if (eBullets[b].y > SCREEN_H || eBullets[b].x < 0 || eBullets[b].x > SCREEN_W) {
        eBullets[b].active = false;
        continue;
      }
      if (now >= invulnUntil && fabsf(eBullets[b].x - shipX) < 11.0f && fabsf(eBullets[b].y - SHIP_Y) < 9.0f) {
        eBullets[b].active = false;
        hitPlayer();
      }
    }

    if (now >= invulnUntil && !gameOver) {
      for (int i = 0; i < TOTAL_ENEMIES; i++) {
        if (enemies[i].alive && enemies[i].diving &&
            fabsf(enemies[i].x - shipX) < 14.0f && fabsf(enemies[i].y - SHIP_Y) < 12.0f) {
          enemies[i].alive = false;
          hitPlayer();
          break;
        }
      }
    }

    if (!anyAlive && !gameOver) {
      wave++;
      SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
      initWave();
    }

    int w = 0;
    for (int i = 0; i < particleCount; i++) {
      particles[i].x += particles[i].vx;
      particles[i].y += particles[i].vy;
      if (--particles[i].life > 0) particles[w++] = particles[i];
    }
    particleCount = w;

    renderGame(now);
  }

  updateButtons();
  delay(6);
}

} // namespace GalagaGame
