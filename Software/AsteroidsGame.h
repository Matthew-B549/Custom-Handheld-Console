#pragma once
#include <Arduino.h>
#include <math.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace AsteroidsGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int HUD_H = 18;

// ===================== ENTITIES =====================
struct Bullet {
  float x, y, vx, vy;
  int life;
  bool active;
};

struct Asteroid {
  float x, y, vx, vy;
  float angle, rotSpeed;
  int size; // 3=large, 2=medium, 1=small
  float shape[8];
  bool alive;
};

struct Particle {
  float x, y, vx, vy;
  uint16_t color;
  int life;
};

struct Star {
  int x, y;
  uint16_t color;
};

inline const int MAX_BULLETS = 5;
inline const int MAX_ROCKS = 24;
inline const int MAX_PARTICLES = 36;
inline const int NUM_STARS = 36;

inline Bullet bullets[MAX_BULLETS];
inline Asteroid rocks[MAX_ROCKS];
inline Particle particles[MAX_PARTICLES];
inline Star stars[NUM_STARS];
inline int particleCount = 0;

// ===================== GAME STATE =====================
inline float shipX = 160, shipY = 120, shipVX = 0, shipVY = 0;
inline float shipAngle = -1.5708f; // Facing up
inline int score = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;
inline int lives = 3;
inline int wave = 1;
inline unsigned long invulnUntil = 0;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline unsigned long lastShotMs = 0;
inline const unsigned long FRAME_MS = 33;
inline const unsigned long DEBOUNCE_MS = 150;
inline const unsigned long SHOT_COOLDOWN_MS = 180;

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
  int cnt = HighScoreManager::loadScores("asteroids", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void initStars() {
  for (int i = 0; i < NUM_STARS; i++) {
    stars[i].x = random(0, SCREEN_W);
    stars[i].y = random(HUD_H, SCREEN_H);
    int c = random(0, 3);
    stars[i].color = (c == 0) ? TFT_DARKGREY : (c == 1) ? TFT_LIGHTGREY : TFT_CYAN;
  }
}

inline float rockRadius(int size) {
  if (size == 3) return 15.0f;
  if (size == 2) return 10.0f;
  return 6.0f;
}

inline void spawnRock(float x, float y, int size, float baseSpeed) {
  for (int i = 0; i < MAX_ROCKS; i++) {
    if (!rocks[i].alive) {
      rocks[i].alive = true;
      rocks[i].x = x;
      rocks[i].y = y;
      rocks[i].size = size;
      float ang = random(0, 360) * 0.0174533f;
      float spd = baseSpeed * (0.7f + random(0, 60) / 100.0f);
      rocks[i].vx = cosf(ang) * spd;
      rocks[i].vy = sinf(ang) * spd;
      rocks[i].angle = 0;
      rocks[i].rotSpeed = (random(-8, 9)) * 0.01f;
      for (int v = 0; v < 8; v++) {
        rocks[i].shape[v] = 0.78f + random(0, 42) / 100.0f;
      }
      return;
    }
  }
}

inline void spawnWave() {
  for (int i = 0; i < MAX_ROCKS; i++) rocks[i].alive = false;
  int count = min(3 + wave, 8);
  float spd = 1.1f + min(wave, 8) * 0.15f;
  for (int i = 0; i < count; i++) {
    float rx, ry;
    // Keep away from ship center
    do {
      rx = random(10, SCREEN_W - 10);
      ry = random(HUD_H + 10, SCREEN_H - 10);
    } while ((rx - shipX) * (rx - shipX) + (ry - shipY) * (ry - shipY) < 4200.0f);
    spawnRock(rx, ry, 3, spd);
  }
}

inline void spawnExplosion(float x, float y, uint16_t c1, uint16_t c2, int count) {
  for (int i = 0; i < count && particleCount < MAX_PARTICLES; i++) {
    float ang = random(0, 360) * 0.0174533f;
    float spd = 0.8f + random(0, 26) / 10.0f;
    particles[particleCount++] = {
      x, y, cosf(ang) * spd, sinf(ang) * spd,
      (random(0, 2) == 0) ? c1 : c2,
      (int)random(10, 22)
    };
  }
}

inline void resetGame() {
  score = 0;
  savedRank = 0;
  lives = 3;
  wave = 1;
  shipX = SCREEN_W * 0.5f;
  shipY = (SCREEN_H + HUD_H) * 0.5f;
  shipVX = 0;
  shipVY = 0;
  shipAngle = -1.5708f;
  invulnUntil = millis() + 2000;
  particleCount = 0;
  for (int i = 0; i < MAX_BULLETS; i++) bullets[i].active = false;
  gameOver = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  loadBestScore();
  initStars();
  spawnWave();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

// ===================== RENDERING =====================
inline void drawShip(float x, float y, float ang, bool thrusting) {
  float ca = cosf(ang), sa = sinf(ang);
  float px = -sa, py = ca;

  int nx = (int)(x + ca * 11);
  int ny = (int)(y + sa * 11);
  int lx = (int)(x - ca * 7 + px * 7);
  int ly = (int)(y - sa * 7 + py * 7);
  int rx = (int)(x - ca * 7 - px * 7);
  int ry = (int)(y - sa * 7 - py * 7);
  int bx = (int)(x - ca * 4);
  int by = (int)(y - sa * 4);

  if (thrusting) {
    float flen = 10.0f + random(0, 6);
    int fx = (int)(x - ca * flen);
    int fy = (int)(y - sa * flen);
    int flx = (int)(x - ca * 5 + px * 3);
    int fly = (int)(y - sa * 5 + py * 3);
    int frx = (int)(x - ca * 5 - px * 3);
    int fry = (int)(y - sa * 5 - py * 3);
    animSprite.fillTriangle(flx, fly, frx, fry, fx, fy, (random(0, 2) == 0) ? TFT_ORANGE : TFT_YELLOW);
  }

  animSprite.fillTriangle(nx, ny, lx, ly, bx, by, 0x05BF);
  animSprite.fillTriangle(nx, ny, rx, ry, bx, by, TFT_CYAN);
  animSprite.drawLine(nx, ny, lx, ly, TFT_WHITE);
  animSprite.drawLine(nx, ny, rx, ry, TFT_WHITE);
  animSprite.drawLine(lx, ly, bx, by, TFT_WHITE);
  animSprite.drawLine(rx, ry, bx, by, TFT_WHITE);
}

inline void drawRock(const Asteroid& r) {
  float rad = rockRadius(r.size);
  int vx[8], vy[8];
  for (int i = 0; i < 8; i++) {
    float a = r.angle + i * 0.785398f;
    float d = rad * r.shape[i];
    vx[i] = (int)(r.x + cosf(a) * d);
    vy[i] = (int)(r.y + sinf(a) * d);
  }
  uint16_t fill = (r.size == 3) ? 0x4208 : (r.size == 2) ? 0x528A : 0x6B4D;
  for (int i = 1; i < 7; i++) {
    animSprite.fillTriangle(vx[0], vy[0], vx[i], vy[i], vx[i + 1], vy[i + 1], fill);
  }
  for (int i = 0; i < 8; i++) {
    int n = (i + 1) % 8;
    animSprite.drawLine(vx[i], vy[i], vx[n], vy[n], TFT_LIGHTGREY);
  }
}

inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  for (int i = 0; i < NUM_STARS; i++) animSprite.drawPixel(stars[i].x, stars[i].y, stars[i].color);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);

  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setTextSize(3);
  animSprite.setCursor(74, 28);
  animSprite.print("ASTEROIDS");

  drawShip(160, 82, -1.5708f, true);

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(58, 110);
  animSprite.print("LEFT/RIGHT : Rotate Ship");
  animSprite.setCursor(58, 126);
  animSprite.print("UP         : Thrust");
  animSprite.setCursor(58, 142);
  animSprite.print("A / ENTER  : Fire Laser");
  animSprite.setCursor(58, 158);
  animSprite.print("START      : Pause   B: Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
  animSprite.setCursor(68, 194);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame(unsigned long now) {
  animSprite.fillSprite(TFT_BLACK);

  for (int i = 0; i < NUM_STARS; i++) {
    animSprite.drawPixel(stars[i].x, stars[i].y, stars[i].color);
  }

  // HUD bar
  animSprite.fillRect(0, 0, SCREEN_W, HUD_H, 0x0841);
  animSprite.drawFastHLine(0, HUD_H, SCREEN_W, TFT_DARKGREY);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(6, 5);
  animSprite.print("SCORE:");
  animSprite.setTextColor(TFT_YELLOW, 0x0841);
  animSprite.print(score);

  animSprite.setTextColor(TFT_CYAN, 0x0841);
  animSprite.setCursor(132, 5);
  animSprite.print("WAVE ");
  animSprite.print(wave);

  // Mini lives icons
  for (int i = 0; i < lives; i++) {
    int lx = 264 + i * 16;
    animSprite.fillTriangle(lx, 4, lx - 4, 14, lx + 4, 14, TFT_CYAN);
  }

  // Asteroids
  for (int i = 0; i < MAX_ROCKS; i++) {
    if (rocks[i].alive) drawRock(rocks[i]);
  }

  // Bullets
  for (int i = 0; i < MAX_BULLETS; i++) {
    if (bullets[i].active) {
      animSprite.fillCircle((int)bullets[i].x, (int)bullets[i].y, 2, TFT_YELLOW);
      animSprite.drawPixel((int)bullets[i].x, (int)bullets[i].y, TFT_WHITE);
    }
  }

  // Ship (blink when invulnerable)
  if (!gameOver && (now >= invulnUntil || ((now / 90) % 2 == 0))) {
    drawShip(shipX, shipY, shipAngle, buttons[Up].pressed && !gamePaused && !quitConfirm);
  }

  // Particles
  for (int i = 0; i < particleCount; i++) {
    animSprite.fillRect((int)particles[i].x, (int)particles[i].y, 2, 2, particles[i].color);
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
  if ((buttons[A].pressed || buttons[Enter].pressed) && now - lastShotMs >= SHOT_COOLDOWN_MS) {
    for (int i = 0; i < MAX_BULLETS; i++) {
      if (!bullets[i].active) {
        bullets[i].active = true;
        bullets[i].x = shipX + cosf(shipAngle) * 11.0f;
        bullets[i].y = shipY + sinf(shipAngle) * 11.0f;
        bullets[i].vx = cosf(shipAngle) * 6.5f + shipVX * 0.3f;
        bullets[i].vy = sinf(shipAngle) * 6.5f + shipVY * 0.3f;
        bullets[i].life = 36;
        lastShotMs = now;
        SoundManager::play(SoundManager::SOUND_LASER);
        break;
      }
    }
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;

    // Smooth ship rotation & thrust
    if (buttons[Left].pressed)  shipAngle -= 0.13f;
    if (buttons[Right].pressed) shipAngle += 0.13f;
    if (buttons[Up].pressed) {
      shipVX += cosf(shipAngle) * 0.28f;
      shipVY += sinf(shipAngle) * 0.28f;
      float spd = sqrtf(shipVX * shipVX + shipVY * shipVY);
      if (spd > 5.0f) { shipVX = shipVX * 5.0f / spd; shipVY = shipVY * 5.0f / spd; }
    }

    shipX += shipVX;
    shipY += shipVY;
    shipVX *= 0.985f;
    shipVY *= 0.985f;
    if (shipX < 0) shipX += SCREEN_W;
    if (shipX >= SCREEN_W) shipX -= SCREEN_W;
    if (shipY < HUD_H) shipY = SCREEN_H - 1;
    if (shipY >= SCREEN_H) shipY = HUD_H;

    // Update bullets
    for (int i = 0; i < MAX_BULLETS; i++) {
      if (!bullets[i].active) continue;
      bullets[i].x += bullets[i].vx;
      bullets[i].y += bullets[i].vy;
      if (bullets[i].x < 0) bullets[i].x += SCREEN_W;
      if (bullets[i].x >= SCREEN_W) bullets[i].x -= SCREEN_W;
      if (bullets[i].y < HUD_H) bullets[i].y = SCREEN_H - 1;
      if (bullets[i].y >= SCREEN_H) bullets[i].y = HUD_H;
      if (--bullets[i].life <= 0) bullets[i].active = false;
    }

    // Update asteroids & collisions
    bool anyAlive = false;
    for (int i = 0; i < MAX_ROCKS; i++) {
      if (!rocks[i].alive) continue;
      anyAlive = true;
      rocks[i].x += rocks[i].vx;
      rocks[i].y += rocks[i].vy;
      rocks[i].angle += rocks[i].rotSpeed;
      if (rocks[i].x < 0) rocks[i].x += SCREEN_W;
      if (rocks[i].x >= SCREEN_W) rocks[i].x -= SCREEN_W;
      if (rocks[i].y < HUD_H) rocks[i].y = SCREEN_H - 1;
      if (rocks[i].y >= SCREEN_H) rocks[i].y = HUD_H;

      float rad = rockRadius(rocks[i].size);

      // Bullet vs rock
      for (int b = 0; b < MAX_BULLETS; b++) {
        if (!bullets[b].active) continue;
        float dx = bullets[b].x - rocks[i].x;
        float dy = bullets[b].y - rocks[i].y;
        if (dx * dx + dy * dy <= (rad + 3.0f) * (rad + 3.0f)) {
          bullets[b].active = false;
          rocks[i].alive = false;
          int sz = rocks[i].size;
          float rx = rocks[i].x, ry = rocks[i].y;
          score += (sz == 3) ? 20 : (sz == 2) ? 50 : 100;
          if ((unsigned long)score > bestScore) bestScore = score;
          spawnExplosion(rx, ry, TFT_ORANGE, TFT_YELLOW, 10);
          SoundManager::play(SoundManager::SOUND_EXPLOSION);
          if (sz > 1) {
            float spd = 1.4f + (3 - sz) * 0.5f + wave * 0.1f;
            spawnRock(rx, ry, sz - 1, spd);
            spawnRock(rx, ry, sz - 1, spd);
          }
          break;
        }
      }

      if (!rocks[i].alive) continue;

      // Ship vs rock
      if (now >= invulnUntil) {
        float dx = shipX - rocks[i].x;
        float dy = shipY - rocks[i].y;
        if (dx * dx + dy * dy <= (rad + 7.0f) * (rad + 7.0f)) {
          spawnExplosion(shipX, shipY, TFT_RED, TFT_ORANGE, 16);
          rocks[i].alive = false;
          lives--;
          shipX = SCREEN_W * 0.5f;
          shipY = (SCREEN_H + HUD_H) * 0.5f;
          shipVX = 0;
          shipVY = 0;
          invulnUntil = now + 2200;
          if (lives <= 0) {
            gameOver = true;
            savedRank = HighScoreManager::saveScore("asteroids", score);
            loadBestScore();
            SoundManager::play(SoundManager::SOUND_GAME_OVER);
          } else {
            SoundManager::play(SoundManager::SOUND_PLAYER_HURT);
          }
        }
      }
    }

    if (!anyAlive && !gameOver) {
      wave++;
      SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
      spawnWave();
    }

    // Update particles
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

} // namespace AsteroidsGame
