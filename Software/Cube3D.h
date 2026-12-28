#pragma once
#include <Arduino.h>
#include <math.h>
#include "ButtonDefinitions.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace Cube3D {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;

// ===================== GEOMETRY =====================
inline const float VERTICES[8][3] = {
  {-1,-1,-1}, { 1,-1,-1}, { 1, 1,-1}, {-1, 1,-1},
  {-1,-1, 1}, { 1,-1, 1}, { 1, 1, 1}, {-1, 1, 1}
};

inline const int EDGES[12][2] = {
  {0,1},{1,2},{2,3},{3,0},
  {4,5},{5,6},{6,7},{7,4},
  {0,4},{1,5},{2,6},{3,7}
};

inline const int FACES[6][4] = {
  {0,1,2,3}, {4,5,6,7}, {0,1,5,4},
  {2,3,7,6}, {0,3,7,4}, {1,2,6,5}
};

inline const uint16_t FACE_COLORS[6] = {
  TFT_RED, TFT_BLUE, TFT_GREEN, TFT_YELLOW, TFT_MAGENTA, TFT_CYAN
};

inline const float FACE_NORMALS[6][3] = {
  {0,0,-1}, {0,0,1}, {0,-1,0}, {0,1,0}, {-1,0,0}, {1,0,0}
};

inline const int NUM_STYLES = 7;
inline const char* STYLE_NAMES[NUM_STYLES] = {
  "NORMAL", "WOBBLE", "FLIP", "SHADED", "SCREENSAVER", "EXPLODE", "MANUAL"
};

// ===================== STATE =====================
inline float angleX = 0, angleY = 0, angleZ = 0;
inline int styleIdx = 0;
inline bool wireframeOnly = false;
inline int ssX = 0, ssY = 0, ssDX = 2, ssDY = 1;
inline float explodePhase = 0;
inline float vertOff[8];
inline int projX[8], projY[8];

inline bool onMenu = true;
inline bool paused = false;
inline bool quitConfirm = false;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline const unsigned long FRAME_MS = 28;
inline const unsigned long DEBOUNCE_MS = 150;

// ===================== INPUT =====================
inline void scanButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].pressed = !digitalRead(buttons[i].pin);
}
inline bool tapped(buttonName b) { return buttons[b].pressed && !buttons[b].lastPressed; }
inline void updateButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].lastPressed = buttons[i].pressed;
}

// ===================== 3D MATH =====================
inline void rotPt(float x, float y, float z, float& rx, float& ry, float& rz) {
  float cx = cosf(angleX), sx = sinf(angleX);
  float cy = cosf(angleY), sy = sinf(angleY);
  float cz = cosf(angleZ), sz = sinf(angleZ);
  float y1 = y * cx - z * sx;
  float z1 = y * sx + z * cx;
  float x2 = x * cy + z1 * sy;
  float z2 = -x * sy + z1 * cy;
  rx = x2 * cz - y1 * sz;
  ry = x2 * sz + y1 * cz;
  rz = z2;
}

inline void projectCube() {
  bool isExp = (styleIdx == 5);
  int ox = (styleIdx == 4) ? ssX : 0;
  int oy = (styleIdx == 4) ? ssY : 0;
  float sc = (styleIdx == 4) ? 38.0f : 56.0f;

  for (int i = 0; i < 8; i++) {
    float rx, ry, rz;
    float m = isExp ? (1.0f + vertOff[i]) : 1.0f;
    rotPt(VERTICES[i][0] * m, VERTICES[i][1] * m, VERTICES[i][2] * m, rx, ry, rz);
    float persp = 3.2f / (3.2f + rz);
    projX[i] = (int)(160 + ox + rx * sc * persp);
    projY[i] = (int)(120 + oy + ry * sc * persp);
  }
}

inline void drawCubeToSprite() {
  if (wireframeOnly) {
    for (int e = 0; e < 12; e++) {
      int a = EDGES[e][0], b = EDGES[e][1];
      animSprite.drawLine(projX[a], projY[a], projX[b], projY[b], TFT_CYAN);
    }
    for (int i = 0; i < 8; i++) animSprite.fillCircle(projX[i], projY[i], 2, TFT_YELLOW);
    return;
  }

  // Painter's algorithm with backface culling
  int order[6], cnt = 0;
  float depths[6];
  bool isExp = (styleIdx == 5);

  for (int f = 0; f < 6; f++) {
    float nx, ny, nz;
    rotPt(FACE_NORMALS[f][0], FACE_NORMALS[f][1], FACE_NORMALS[f][2], nx, ny, nz);
    if (nz <= 0) continue; // Facing away

    float avgZ = 0;
    for (int v = 0; v < 4; v++) {
      int vi = FACES[f][v];
      float rx, ry, rz;
      float m = isExp ? (1.0f + vertOff[vi]) : 1.0f;
      rotPt(VERTICES[vi][0] * m, VERTICES[vi][1] * m, VERTICES[vi][2] * m, rx, ry, rz);
      avgZ += rz;
    }
    avgZ *= 0.25f;

    int pos = cnt;
    while (pos > 0 && depths[pos - 1] < avgZ) {
      depths[pos] = depths[pos - 1];
      order[pos] = order[pos - 1];
      pos--;
    }
    depths[pos] = avgZ;
    order[pos] = f;
    cnt++;
  }

  for (int i = 0; i < cnt; i++) {
    int f = order[i];
    uint16_t col = FACE_COLORS[f];
    if (styleIdx == 3) {
      float nx, ny, nz;
      rotPt(FACE_NORMALS[f][0], FACE_NORMALS[f][1], FACE_NORMALS[f][2], nx, ny, nz);
      float intensity = nx * 0.577f + ny * 0.577f + nz * 0.577f;
      intensity = max(0.18f, min(1.0f, intensity * 0.7f + 0.35f));
      uint8_t b = (uint8_t)(intensity * 255.0f);
      col = menuTft.color565(b, b, b);
    }
    int v0 = FACES[f][0], v1 = FACES[f][1], v2 = FACES[f][2], v3 = FACES[f][3];
    animSprite.fillTriangle(projX[v0], projY[v0], projX[v1], projY[v1], projX[v2], projY[v2], col);
    animSprite.fillTriangle(projX[v0], projY[v0], projX[v2], projY[v2], projX[v3], projY[v3], col);
  }

  uint16_t edgeCol = (styleIdx == 3) ? 0x528A : TFT_WHITE;
  for (int e = 0; e < 12; e++) {
    int a = EDGES[e][0], b = EDGES[e][1];
    animSprite.drawLine(projX[a], projY[a], projX[b], projY[b], edgeCol);
  }
}

inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);

  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setTextSize(3);
  animSprite.setCursor(92, 26);
  animSprite.print("3D CUBE");

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(46, 86);  animSprite.print("LEFT/RIGHT : Switch Style (7 modes)");
  animSprite.setCursor(46, 104); animSprite.print("A          : Toggle Wireframe");
  animSprite.setCursor(46, 122); animSprite.print("D-PAD      : Rotate (in MANUAL mode)");
  animSprite.setCursor(46, 140); animSprite.print("START      : Pause   B: Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
  animSprite.setCursor(68, 192);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderScene() {
  animSprite.fillSprite(TFT_BLACK);
  projectCube();
  drawCubeToSprite();

  // Top & bottom HUD
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setCursor(6, 6);
  animSprite.print("3D CUBE");
  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(156, 6);
  animSprite.print("A:Wire ST:Pause B:Quit");

  animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
  animSprite.setCursor(6, 226);
  animSprite.print("STYLE: ");
  animSprite.print(STYLE_NAMES[styleIdx]);
  animSprite.setTextColor(TFT_DARKGREY, TFT_BLACK);
  animSprite.setCursor(184, 226);
  animSprite.print(styleIdx == 6 ? "D-PAD:Spin ENT:Next" : "L/R:Style");

  if (paused) {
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

  if (quitConfirm) {
    animSprite.fillRect(54, 76, 212, 88, TFT_BLACK);
    animSprite.drawRect(52, 74, 216, 92, TFT_YELLOW);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(104, 92);
    animSprite.print("QUIT?");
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
  paused = false;
  quitConfirm = false;
  wireframeOnly = false;
  styleIdx = 0;
  angleX = 0; angleY = 0; angleZ = 0;
  ssX = 0; ssY = 0; ssDX = 2; ssDY = 1;
  explodePhase = 0;
  for (int i = 0; i < 8; i++) vertOff[i] = 0;
  lastFrameMs = millis();
  lastDebounceMs = millis();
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
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderScene(); }
    updateButtons();
    delay(6);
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
    renderScene();
    updateButtons();
    delay(6);
    return;
  }

  if (onMenu) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onMenu = false;
      SoundManager::play(SoundManager::SOUND_GAME_START);
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; drawMenu(); }
    updateButtons();
    delay(8);
    return;
  }

  if (tapped(Start) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    paused = !paused;
    SoundManager::play(paused ? SoundManager::SOUND_MENU_BACK : SoundManager::SOUND_MENU_SELECT);
  }

  if (tapped(A) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    wireframeOnly = !wireframeOnly;
    SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
  }

  // Style switching (Enter always cycles; L/R cycle when not in MANUAL mode)
  if (tapped(Enter) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    styleIdx = (styleIdx + 1) % NUM_STYLES;
    ssX = 0; ssY = 0; explodePhase = 0;
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
  }
  if (styleIdx != 6) {
    if ((tapped(Left) || tapped(Up)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      styleIdx = (styleIdx + NUM_STYLES - 1) % NUM_STYLES;
      ssX = 0; ssY = 0; explodePhase = 0;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if ((tapped(Right) || tapped(Down)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      styleIdx = (styleIdx + 1) % NUM_STYLES;
      ssX = 0; ssY = 0; explodePhase = 0;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    if (!paused) {
      switch (styleIdx) {
        case 0: angleX += 0.025f; angleY += 0.035f; angleZ += 0.012f; break;
        case 1:
          angleX = sinf(now * 0.0012f) * 2.0f;
          angleY = cosf(now * 0.0015f) * 2.0f;
          angleZ = sinf(now * 0.0008f) * 1.5f;
          break;
        case 2: {
          float ph = fmodf(now * 0.001f, 3.5f);
          if (ph < 1.8f) { angleX += 0.09f; angleY += 0.05f; }
          angleZ += 0.012f;
          break;
        }
        case 3: angleX += 0.025f; angleY += 0.035f; angleZ += 0.012f; break;
        case 4:
          angleX += 0.02f; angleY += 0.025f; angleZ += 0.01f;
          ssX += ssDX; ssY += ssDY;
          if (ssX > 96 || ssX < -96) ssDX = -ssDX;
          if (ssY > 56 || ssY < -56) ssDY = -ssDY;
          break;
        case 5:
          angleX += 0.018f; angleY += 0.022f; angleZ += 0.01f;
          explodePhase += 0.06f;
          for (int i = 0; i < 8; i++) vertOff[i] = sinf(explodePhase + i * 0.8f) * 0.35f;
          break;
        case 6:
          if (buttons[Up].pressed)    angleX -= 0.06f;
          if (buttons[Down].pressed)  angleX += 0.06f;
          if (buttons[Left].pressed)  angleY -= 0.06f;
          if (buttons[Right].pressed) angleY += 0.06f;
          break;
      }
    }
    renderScene();
  }

  updateButtons();
  delay(6);
}

} // namespace Cube3D
