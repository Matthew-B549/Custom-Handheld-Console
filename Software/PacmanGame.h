#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace PacmanGame {

inline bool launcherExit = false;

inline bool shouldExitToLauncher() {
  return launcherExit;
}

// ===================== CONSTANTS & LAYOUT =====================
inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;

// 21x21 classic arcade-proportioned maze, 10px cells -> 210x210px
inline const int MAZE_COLS = 21;
inline const int MAZE_ROWS = 21;
inline const int CELL_SIZE = 10;
inline const int MAZE_X = 12;
inline const int MAZE_Y = 15;
inline const int HUD_X = MAZE_X + MAZE_COLS * CELL_SIZE + 8; // 230

// Colors (RGB565)
inline const uint16_t COL_BG          = TFT_BLACK;
inline const uint16_t COL_WALL_FILL   = 0x0010; // Deep navy
inline const uint16_t COL_WALL_EDGE   = 0x22DF; // Neon arcade blue
inline const uint16_t COL_GATE        = 0xF81F; // Pink ghost gate
inline const uint16_t COL_PELLET      = 0xFDE8; // Warm cream
inline const uint16_t COL_BLINKY      = TFT_RED;
inline const uint16_t COL_PINKY       = 0xFC9F; // Pink
inline const uint16_t COL_INKY        = TFT_CYAN;
inline const uint16_t COL_CLYDE       = 0xFD20; // Orange
inline const uint16_t COL_FRIGHT_BLUE = 0x10DF;
inline const uint16_t COL_PANEL_BG    = 0x0842;

// Symmetric 21x21 maze (row 9 is warp tunnel, ghost house rows 8..10 cols 8..12)
inline const char LEVEL_MAP[MAZE_ROWS][MAZE_COLS + 1] = {
  "#####################",
  "#.........#.........#",
  "#o###.###.#.###.###o#",
  "#...................#",
  "#.#.#.#########.#.#.#",
  "#...#.....#.....#...#",
  "#####.### # ###.#####",
  "    #.#       #.#    ",
  "#####.# ##-## #.#####",
  "     .  #   #  .     ",
  "#####.# ##### #.#####",
  "    #.#       #.#    ",
  "#####.# ##### #.#####",
  "#.........#.........#",
  "#.##.###..#..###.##.#",
  "#o.#...... ......#.o#",
  "##.#.#.#######.#.#.##",
  "#....#....#....#....#",
  "#.#######.#.#######.#",
  "#...................#",
  "#####################"
};

inline char maze[MAZE_ROWS][MAZE_COLS];

// ===================== ENTITIES =====================
enum GhostName { BLINKY = 0, PINKY = 1, INKY = 2, CLYDE = 3 };
enum GhostMode { SCATTER, CHASE, FRIGHTENED, EATEN, IN_HOUSE, LEAVING_HOUSE };

struct PacEntity {
  float x, y;     // Center in maze-local pixels (col * CELL_SIZE + CELL_SIZE/2)
  int dirX, dirY;
  int nextDirX, nextDirY;
};

struct GhostEntity {
  float x, y;
  int dirX, dirY;
  uint16_t color;
  GhostMode mode;
  GhostMode prevMode;
  unsigned long releaseAt;
};

struct ScorePopup {
  int x, y;
  int points;
  unsigned long expiresAt;
  bool active;
};

inline PacEntity pac;
inline GhostEntity ghosts[4];
inline ScorePopup popups[4];

inline const int SCATTER_TARGETS[4][2] = {
  { MAZE_COLS - 2, 1 },
  { 1, 1 },
  { MAZE_COLS - 2, MAZE_ROWS - 2 },
  { 1, MAZE_ROWS - 2 }
};

inline const int HOUSE_EXIT_COL = 10;
inline const int HOUSE_EXIT_ROW = 7;
inline const int HOUSE_CENTER_COL = 10;
inline const int HOUSE_CENTER_ROW = 9;
inline const int TUNNEL_ROW = 9;

// ===================== GAME STATE =====================
inline int score = 0;
inline unsigned long bestScore = 0;
inline int lives = 3;
inline int level = 1;
inline int pelletsLeft = 0;
inline int totalPellets = 0;
inline int ghostCombo = 0;

inline bool fruitActive = false;
inline bool fruitSpawned1 = false;
inline bool fruitSpawned2 = false;
inline unsigned long fruitUntil = 0;

inline bool onMenu = true;
inline bool gameOver = false;
inline bool endScreenDrawn = false;
inline bool quitConfirm = false;
inline bool gamePaused = false;
inline bool readyBanner = false;
inline unsigned long readyUntil = 0;
inline bool levelClearPause = false;
inline unsigned long levelClearUntil = 0;

inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;

inline unsigned long frightenedUntil = 0;
inline unsigned long wavePhaseStart = 0;
inline int wavePhase = 0;

inline unsigned long lastFrameMs = 0;
inline unsigned long lastDebounceMs = 0;
inline const unsigned long FRAME_MS = 33; // ~30 FPS
inline const unsigned long DEBOUNCE_MS = 150;
inline int animTick = 0;

inline int savedRank = 0;

// ===================== INPUT HELPERS =====================
inline void scanButtons() {
  for (int i = 0; i < buttonCount; i++) {
    buttons[i].pressed = !digitalRead(buttons[i].pin);
  }
}

inline bool tapped(buttonName b) {
  return buttons[b].pressed && !buttons[b].lastPressed;
}

inline void updateButtons() {
  for (int i = 0; i < buttonCount; i++) {
    buttons[i].lastPressed = buttons[i].pressed;
  }
}

// ===================== MAZE HELPERS =====================
inline float tileCenterX(int col) { return col * CELL_SIZE + CELL_SIZE * 0.5f; }
inline float tileCenterY(int row) { return row * CELL_SIZE + CELL_SIZE * 0.5f; }

inline int pixelToCol(float px) { return (int)floorf(px / CELL_SIZE); }
inline int pixelToRow(float py) { return (int)floorf(py / CELL_SIZE); }

inline bool isWall(int col, int row) {
  if (row < 0 || row >= MAZE_ROWS) return true;
  if (col < 0 || col >= MAZE_COLS) return (row != TUNNEL_ROW);
  return maze[row][col] == '#';
}

inline bool isWalkable(int col, int row, bool canUseGate) {
  if (row == TUNNEL_ROW && (col < 0 || col >= MAZE_COLS)) return true;
  if (col < 0 || col >= MAZE_COLS || row < 0 || row >= MAZE_ROWS) return false;
  char ch = maze[row][col];
  if (ch == '#') return false;
  if (ch == '-' && !canUseGate) return false;
  return true;
}

inline void loadBestScore() {
  unsigned long scores[HighScoreManager::MAX_SCORES];
  int cnt = HighScoreManager::loadScores("pacman", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void initMaze() {
  pelletsLeft = 0;
  for (int r = 0; r < MAZE_ROWS; r++) {
    for (int c = 0; c < MAZE_COLS; c++) {
      maze[r][c] = LEVEL_MAP[r][c];
      if (maze[r][c] == '.' || maze[r][c] == 'o') {
        pelletsLeft++;
      }
    }
  }
  totalPellets = pelletsLeft;
  fruitActive = false;
  fruitSpawned1 = false;
  fruitSpawned2 = false;
}

inline void resetActors() {
  pac.x = tileCenterX(10);
  pac.y = tileCenterY(15);
  pac.dirX = -1;
  pac.dirY = 0;
  pac.nextDirX = -1;
  pac.nextDirY = 0;

  unsigned long now = millis();
  unsigned long releaseScale = (level >= 4) ? 500 : (2000 - (level - 1) * 400);

  ghosts[BLINKY] = { tileCenterX(10), tileCenterY(7), -1, 0, COL_BLINKY, SCATTER, SCATTER, now };
  ghosts[PINKY]  = { tileCenterX(10), tileCenterY(9),  0, -1, COL_PINKY,  IN_HOUSE, SCATTER, now + releaseScale };
  ghosts[INKY]   = { tileCenterX(9),  tileCenterY(9),  0,  1, COL_INKY,   IN_HOUSE, SCATTER, now + releaseScale * 2 };
  ghosts[CLYDE]  = { tileCenterX(11), tileCenterY(9),  0, -1, COL_CLYDE,  IN_HOUSE, SCATTER, now + releaseScale * 3 };

  frightenedUntil = 0;
  ghostCombo = 0;
  for (int i = 0; i < 4; i++) popups[i].active = false;

  readyBanner = true;
  readyUntil = now + 1300;
}

inline void resetGame() {
  score = 0;
  lives = 3;
  level = 1;
  gameOver = false;
  endScreenDrawn = false;
  quitConfirm = false;
  gamePaused = false;
  levelClearPause = false;
  resumeCountdownActive = false;
  savedRank = 0;
  wavePhase = 0;
  wavePhaseStart = millis();
  loadBestScore();
  initMaze();
  resetActors();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline void startNextLevel() {
  level++;
  wavePhase = 0;
  wavePhaseStart = millis();
  initMaze();
  resetActors();
  SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
}

// ===================== GHOST AI =====================
inline int distSq(int c1, int r1, int c2, int r2) {
  int dc = c1 - c2;
  int dr = r1 - r2;
  return dc * dc + dr * dr;
}

inline void triggerFrightened() {
  unsigned long dur = (level >= 6) ? 2500 : (6500 - (level - 1) * 700);
  frightenedUntil = millis() + dur;
  ghostCombo = 0;
  for (int i = 0; i < 4; i++) {
    if (ghosts[i].mode == SCATTER || ghosts[i].mode == CHASE) {
      ghosts[i].prevMode = ghosts[i].mode;
      ghosts[i].mode = FRIGHTENED;
      ghosts[i].dirX = -ghosts[i].dirX;
      ghosts[i].dirY = -ghosts[i].dirY;
    }
  }
}

inline void updateWaveModes(unsigned long now) {
  if (frightenedUntil > 0 && now >= frightenedUntil) {
    frightenedUntil = 0;
    for (int i = 0; i < 4; i++) {
      if (ghosts[i].mode == FRIGHTENED) {
        ghosts[i].mode = ghosts[i].prevMode;
      }
    }
    return;
  }
  if (frightenedUntil > 0) return;

  const unsigned long phaseDurs[] = { 7000, 20000, 7000, 20000, 5000, 20000, 5000 };
  if (wavePhase < 7 && now - wavePhaseStart >= phaseDurs[wavePhase]) {
    wavePhase++;
    wavePhaseStart = now;
    GhostMode nextM = (wavePhase % 2 == 0) ? SCATTER : CHASE;
    for (int i = 0; i < 4; i++) {
      if (ghosts[i].mode == SCATTER || ghosts[i].mode == CHASE) {
        ghosts[i].mode = nextM;
        ghosts[i].dirX = -ghosts[i].dirX;
        ghosts[i].dirY = -ghosts[i].dirY;
      }
    }
  }
}

inline void chooseGhostDir(int idx) {
  GhostEntity& g = ghosts[idx];
  int gc = pixelToCol(g.x);
  int gr = pixelToRow(g.y);

  // Order: Up, Left, Down, Right (classic Pac-Man tie-break order)
  const int dirs[4][2] = { {0,-1}, {-1,0}, {0,1}, {1,0} };
  bool canGate = (g.mode == EATEN || g.mode == LEAVING_HOUSE);

  if (g.mode == FRIGHTENED) {
    int valid[4], vc = 0;
    for (int d = 0; d < 4; d++) {
      if (dirs[d][0] == -g.dirX && dirs[d][1] == -g.dirY) continue;
      if (isWalkable(gc + dirs[d][0], gr + dirs[d][1], false)) valid[vc++] = d;
    }
    if (vc > 0) {
      int pick = valid[random(0, vc)];
      g.dirX = dirs[pick][0];
      g.dirY = dirs[pick][1];
    } else {
      g.dirX = -g.dirX;
      g.dirY = -g.dirY;
    }
    return;
  }

  int targetC = HOUSE_CENTER_COL;
  int targetR = HOUSE_CENTER_ROW;
  int pc = pixelToCol(pac.x);
  int pr = pixelToRow(pac.y);

  if (g.mode == EATEN) {
    targetC = HOUSE_CENTER_COL;
    targetR = HOUSE_CENTER_ROW;
  } else if (g.mode == SCATTER) {
    targetC = SCATTER_TARGETS[idx][0];
    targetR = SCATTER_TARGETS[idx][1];
  } else {
    switch (idx) {
      case BLINKY:
        targetC = pc;
        targetR = pr;
        break;
      case PINKY:
        targetC = pc + pac.dirX * 4;
        targetR = pr + pac.dirY * 4;
        break;
      case INKY: {
        int pivC = pc + pac.dirX * 2;
        int pivR = pr + pac.dirY * 2;
        int bc = pixelToCol(ghosts[BLINKY].x);
        int br = pixelToRow(ghosts[BLINKY].y);
        targetC = pivC + (pivC - bc);
        targetR = pivR + (pivR - br);
        break;
      }
      case CLYDE: {
        if (distSq(gc, gr, pc, pr) > 36) {
          targetC = pc;
          targetR = pr;
        } else {
          targetC = SCATTER_TARGETS[CLYDE][0];
          targetR = SCATTER_TARGETS[CLYDE][1];
        }
        break;
      }
    }
  }

  int bestD = -1;
  int bestDist = 999999;
  for (int d = 0; d < 4; d++) {
    if (dirs[d][0] == -g.dirX && dirs[d][1] == -g.dirY) continue;
    int nc = gc + dirs[d][0];
    int nr = gr + dirs[d][1];
    if (!isWalkable(nc, nr, canGate)) continue;
    int ds = distSq(nc, nr, targetC, targetR);
    if (ds < bestDist) {
      bestDist = ds;
      bestD = d;
    }
  }

  if (bestD != -1) {
    g.dirX = dirs[bestD][0];
    g.dirY = dirs[bestD][1];
  } else {
    g.dirX = -g.dirX;
    g.dirY = -g.dirY;
  }
}

// ===================== MOVEMENT =====================
inline void updatePacman() {
  float speed = 1.65f + min(level - 1, 5) * 0.08f;

  // Immediate reverse allowed anywhere
  if (pac.nextDirX == -pac.dirX && pac.nextDirY == -pac.dirY && (pac.nextDirX != 0 || pac.nextDirY != 0)) {
    pac.dirX = pac.nextDirX;
    pac.dirY = pac.nextDirY;
  }

  int col = pixelToCol(pac.x);
  int row = pixelToRow(pac.y);
  float cx = tileCenterX(col);
  float cy = tileCenterY(row);

  // Snap & turn near tile center
  if (fabsf(pac.x - cx) <= speed && fabsf(pac.y - cy) <= speed) {
    if (pac.nextDirX != pac.dirX || pac.nextDirY != pac.dirY) {
      if (isWalkable(col + pac.nextDirX, row + pac.nextDirY, false)) {
        pac.x = cx;
        pac.y = cy;
        pac.dirX = pac.nextDirX;
        pac.dirY = pac.nextDirY;
      }
    }
    if (!isWalkable(col + pac.dirX, row + pac.dirY, false)) {
      pac.x = cx;
      pac.y = cy;
      return;
    }
  }

  pac.x += pac.dirX * speed;
  pac.y += pac.dirY * speed;

  // Wrap tunnel
  if (pac.x < 0) pac.x += MAZE_COLS * CELL_SIZE;
  else if (pac.x >= MAZE_COLS * CELL_SIZE) pac.x -= MAZE_COLS * CELL_SIZE;

  // Eat pellets & fruit
  int nc = constrain(pixelToCol(pac.x), 0, MAZE_COLS - 1);
  int nr = constrain(pixelToRow(pac.y), 0, MAZE_ROWS - 1);
  char ch = maze[nr][nc];
  if (ch == '.' || ch == 'o') {
    maze[nr][nc] = ' ';
    pelletsLeft--;
    if (ch == '.') {
      score += 10;
      if (pelletsLeft % 2 == 0) SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else {
      score += 50;
      triggerFrightened();
      SoundManager::play(SoundManager::SOUND_POWERUP);
    }
    if ((unsigned long)score > bestScore) bestScore = score;

    int eaten = totalPellets - pelletsLeft;
    if (!fruitSpawned1 && eaten >= totalPellets / 3) {
      fruitSpawned1 = true;
      fruitActive = true;
      fruitUntil = millis() + 9000;
    } else if (!fruitSpawned2 && eaten >= (totalPellets * 2) / 3) {
      fruitSpawned2 = true;
      fruitActive = true;
      fruitUntil = millis() + 9000;
    }

    if (pelletsLeft <= 0) {
      levelClearPause = true;
      levelClearUntil = millis() + 1400;
      SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
    }
  }

  if (fruitActive) {
    if (millis() > fruitUntil) {
      fruitActive = false;
    } else if (nc == 10 && nr == 11) {
      fruitActive = false;
      int bonus = 100 * level;
      score += bonus;
      if ((unsigned long)score > bestScore) bestScore = score;
      popups[0] = { (int)tileCenterX(10), (int)tileCenterY(11), bonus, millis() + 1200, true };
      SoundManager::play(SoundManager::SOUND_COIN);
    }
  }
}

inline void updateGhosts(unsigned long now) {
  updateWaveModes(now);

  for (int i = 0; i < 4; i++) {
    GhostEntity& g = ghosts[i];

    if (g.mode == IN_HOUSE) {
      if (now >= g.releaseAt) {
        g.mode = LEAVING_HOUSE;
      } else {
        g.y += g.dirY * 0.6f;
        if (g.y < tileCenterY(9) - 2.5f) g.dirY = 1;
        if (g.y > tileCenterY(9) + 2.5f) g.dirY = -1;
        continue;
      }
    }

    if (g.mode == LEAVING_HOUSE) {
      float exitX = tileCenterX(HOUSE_EXIT_COL);
      float exitY = tileCenterY(HOUSE_EXIT_ROW);
      if (fabsf(g.x - exitX) > 1.2f) {
        g.x += (g.x < exitX) ? 1.2f : -1.2f;
      } else {
        g.x = exitX;
        if (g.y > exitY + 1.2f) {
          g.y -= 1.2f;
        } else {
          g.y = exitY;
          g.mode = (frightenedUntil > now) ? FRIGHTENED : ((wavePhase % 2 == 0) ? SCATTER : CHASE);
          g.prevMode = (wavePhase % 2 == 0) ? SCATTER : CHASE;
          g.dirX = (i % 2 == 0) ? -1 : 1;
          g.dirY = 0;
        }
      }
      continue;
    }

    float speed = 1.45f + min(level - 1, 5) * 0.09f;
    if (g.mode == FRIGHTENED) speed *= 0.65f;
    else if (g.mode == EATEN) speed = 2.6f;

    int col = pixelToCol(g.x);
    int row = pixelToRow(g.y);
    float cx = tileCenterX(col);
    float cy = tileCenterY(row);

    if (g.mode == EATEN && col == HOUSE_CENTER_COL && row == HOUSE_CENTER_ROW) {
      g.x = cx;
      g.y = cy;
      g.mode = LEAVING_HOUSE;
      continue;
    }

    if (fabsf(g.x - cx) <= speed && fabsf(g.y - cy) <= speed) {
      // Only make a decision once when crossing the tile center
      float nextX = g.x + g.dirX * speed;
      float nextY = g.y + g.dirY * speed;
      bool crossingX = (g.dirX > 0 && g.x <= cx && nextX >= cx) || (g.dirX < 0 && g.x >= cx && nextX <= cx);
      bool crossingY = (g.dirY > 0 && g.y <= cy && nextY >= cy) || (g.dirY < 0 && g.y >= cy && nextY <= cy);
      if (crossingX || crossingY || !isWalkable(col + g.dirX, row + g.dirY, g.mode == EATEN)) {
        g.x = cx;
        g.y = cy;
        chooseGhostDir(i);
      }
    }

    g.x += g.dirX * speed;
    g.y += g.dirY * speed;

    if (g.x < 0) g.x += MAZE_COLS * CELL_SIZE;
    else if (g.x >= MAZE_COLS * CELL_SIZE) g.x -= MAZE_COLS * CELL_SIZE;
  }
}

inline void checkCollisions(unsigned long now) {
  for (int i = 0; i < 4; i++) {
    GhostEntity& g = ghosts[i];
    if (g.mode == IN_HOUSE || g.mode == LEAVING_HOUSE || g.mode == EATEN) continue;
    float dx = pac.x - g.x;
    float dy = pac.y - g.y;
    if (dx * dx + dy * dy < 49.0f) { // within 7px
      if (g.mode == FRIGHTENED) {
        g.mode = EATEN;
        int pts = 200 * (1 << ghostCombo);
        score += pts;
        if ((unsigned long)score > bestScore) bestScore = score;
        if (ghostCombo < 3) ghostCombo++;
        popups[i] = { (int)g.x, (int)g.y, pts, now + 1100, true };
        SoundManager::play(SoundManager::SOUND_COIN);
      } else {
        lives--;
        SoundManager::play(SoundManager::SOUND_PLAYER_DEATH);
        if (lives <= 0) {
          gameOver = true;
          savedRank = HighScoreManager::saveScore("pacman", score);
          loadBestScore();
        } else {
          resetActors();
        }
        return;
      }
    }
  }
}

// ===================== RENDERING (SPRITE DOUBLE-BUFFERED) =====================
inline void drawMazeToSprite() {
  for (int r = 0; r < MAZE_ROWS; r++) {
    for (int c = 0; c < MAZE_COLS; c++) {
      int x = MAZE_X + c * CELL_SIZE;
      int y = MAZE_Y + r * CELL_SIZE;
      char ch = maze[r][c];

      if (ch == '#') {
        animSprite.fillRect(x, y, CELL_SIZE, CELL_SIZE, COL_WALL_FILL);
        // Draw neon edges only where adjacent to non-wall
        if (!isWall(c, r - 1)) animSprite.drawFastHLine(x, y, CELL_SIZE, COL_WALL_EDGE);
        if (!isWall(c, r + 1)) animSprite.drawFastHLine(x, y + CELL_SIZE - 1, CELL_SIZE, COL_WALL_EDGE);
        if (!isWall(c - 1, r)) animSprite.drawFastVLine(x, y, CELL_SIZE, COL_WALL_EDGE);
        if (!isWall(c + 1, r)) animSprite.drawFastVLine(x + CELL_SIZE - 1, y, CELL_SIZE, COL_WALL_EDGE);
      } else if (ch == '-') {
        animSprite.fillRect(x, y + 4, CELL_SIZE, 2, COL_GATE);
      } else if (ch == '.') {
        animSprite.fillRect(x + 4, y + 4, 2, 2, COL_PELLET);
      } else if (ch == 'o') {
        if ((animTick / 6) % 2 == 0) {
          animSprite.fillCircle(x + 5, y + 5, 3, COL_PELLET);
        } else {
          animSprite.fillCircle(x + 5, y + 5, 2, TFT_YELLOW);
        }
      }
    }
  }

  // Bonus cherry fruit
  if (fruitActive) {
    int fx = MAZE_X + (int)tileCenterX(10);
    int fy = MAZE_Y + (int)tileCenterY(11);
    animSprite.drawLine(fx - 2, fy + 1, fx + 1, fy - 4, TFT_GREEN);
    animSprite.drawLine(fx + 2, fy + 1, fx + 1, fy - 4, TFT_GREEN);
    animSprite.fillCircle(fx - 2, fy + 2, 2, TFT_RED);
    animSprite.fillCircle(fx + 2, fy + 2, 2, TFT_RED);
  }
}

inline void drawPacmanIcon(int cx, int cy, int r, int dx, int dy, bool mouthOpen) {
  animSprite.fillCircle(cx, cy, r, TFT_YELLOW);
  if (!mouthOpen) return;

  int m = r;
  if (dx > 0) {
    animSprite.fillTriangle(cx, cy, cx + m + 1, cy - m, cx + m + 1, cy + m, COL_BG);
  } else if (dx < 0) {
    animSprite.fillTriangle(cx, cy, cx - m - 1, cy - m, cx - m - 1, cy + m, COL_BG);
  } else if (dy < 0) {
    animSprite.fillTriangle(cx, cy, cx - m, cy - m - 1, cx + m, cy - m - 1, COL_BG);
  } else {
    animSprite.fillTriangle(cx, cy, cx - m, cy + m + 1, cx + m, cy + m + 1, COL_BG);
  }
}

inline void drawGhostSprite(const GhostEntity& g, unsigned long now) {
  int cx = MAZE_X + (int)g.x;
  int cy = MAZE_Y + (int)g.y;

  if (g.mode == EATEN) {
    animSprite.fillCircle(cx - 2, cy - 1, 2, TFT_WHITE);
    animSprite.fillCircle(cx + 2, cy - 1, 2, TFT_WHITE);
    animSprite.drawPixel(cx - 2 + g.dirX, cy - 1 + g.dirY, TFT_BLUE);
    animSprite.drawPixel(cx + 2 + g.dirX, cy - 1 + g.dirY, TFT_BLUE);
    return;
  }

  uint16_t body = g.color;
  if (g.mode == FRIGHTENED) {
    bool flashing = (frightenedUntil > now && frightenedUntil - now < 2000 && ((animTick / 4) % 2 == 0));
    body = flashing ? TFT_WHITE : COL_FRIGHT_BLUE;
  }

  // Dome + body
  animSprite.fillCircle(cx, cy - 1, 4, body);
  animSprite.fillRect(cx - 4, cy - 1, 9, 4, body);

  // Animated wavy skirt
  int phase = (animTick / 4) % 2;
  for (int i = -4; i <= 4; i += 2) {
    if (((i + 4) / 2 + phase) % 2 == 0) {
      animSprite.fillRect(cx + i, cy + 3, 2, 2, body);
    }
  }

  // Eyes
  if (g.mode == FRIGHTENED) {
    uint16_t face = (body == TFT_WHITE) ? TFT_RED : TFT_WHITE;
    animSprite.drawPixel(cx - 2, cy - 1, face);
    animSprite.drawPixel(cx + 2, cy - 1, face);
    animSprite.drawFastHLine(cx - 2, cy + 1, 5, face);
  } else {
    animSprite.fillRect(cx - 3, cy - 2, 2, 3, TFT_WHITE);
    animSprite.fillRect(cx + 1, cy - 2, 2, 3, TFT_WHITE);
    animSprite.drawPixel(cx - 2 + (g.dirX < 0 ? -1 : 0), cy - 1 + g.dirY, TFT_BLUE);
    animSprite.drawPixel(cx + 2 + (g.dirX < 0 ? -1 : 0), cy - 1 + g.dirY, TFT_BLUE);
  }
}

inline void drawSidebar(unsigned long now) {
  animSprite.fillRect(HUD_X - 2, 10, SCREEN_W - HUD_X - 2, 220, COL_PANEL_BG);
  animSprite.drawRect(HUD_X - 2, 10, SCREEN_W - HUD_X - 2, 220, COL_WALL_EDGE);

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_YELLOW, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 16, 18);
  animSprite.print("PAC-MAN");
  animSprite.drawFastHLine(HUD_X + 2, 30, 80, COL_WALL_EDGE);

  animSprite.setTextColor(TFT_CYAN, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 4, 38);
  animSprite.print("SCORE");
  animSprite.setTextColor(TFT_WHITE, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 4, 50);
  animSprite.print(score);

  animSprite.setTextColor(TFT_CYAN, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 4, 70);
  animSprite.print("BEST");
  animSprite.setTextColor(TFT_YELLOW, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 4, 82);
  animSprite.print(bestScore);

  animSprite.setTextColor(TFT_CYAN, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 4, 102);
  animSprite.print("LEVEL");
  animSprite.setTextColor(TFT_GREEN, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 44, 102);
  animSprite.print(level);

  animSprite.setTextColor(TFT_CYAN, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 4, 122);
  animSprite.print("LIVES");
  for (int i = 0; i < lives && i < 4; i++) {
    drawPacmanIcon(HUD_X + 12 + i * 18, 140, 5, 1, 0, true);
  }

  // Power pellet bar
  if (frightenedUntil > now) {
    animSprite.setTextColor(TFT_MAGENTA, COL_PANEL_BG);
    animSprite.setCursor(HUD_X + 4, 160);
    animSprite.print("POWER!");
    int barW = (int)(((frightenedUntil - now) * 74UL) / 6500UL);
    barW = constrain(barW, 0, 74);
    animSprite.drawRect(HUD_X + 4, 172, 76, 8, TFT_WHITE);
    animSprite.fillRect(HUD_X + 5, 173, barW, 6, TFT_CYAN);
  }

  animSprite.setTextColor(TFT_LIGHTGREY, COL_PANEL_BG);
  animSprite.setCursor(HUD_X + 4, 198);
  animSprite.print("START:Pause");
  animSprite.setCursor(HUD_X + 4, 212);
  animSprite.print("B:Quit");
}

inline void drawMenuScreen() {
  animSprite.fillSprite(COL_BG);
  animSprite.drawRect(8, 8, SCREEN_W - 16, SCREEN_H - 16, COL_WALL_EDGE);
  animSprite.drawRect(11, 11, SCREEN_W - 22, SCREEN_H - 22, COL_WALL_FILL);

  animSprite.setTextColor(TFT_YELLOW, COL_BG);
  animSprite.setTextSize(3);
  animSprite.setCursor(96, 26);
  animSprite.print("PAC-MAN");

  // Showcase Pac-Man chasing ghosts
  drawPacmanIcon(86, 78, 10, 1, 0, ((animTick / 5) % 2 == 0));
  for (int i = 0; i < 4; i++) {
    int gx = 138 + i * 32;
    uint16_t cols[4] = { COL_BLINKY, COL_PINKY, COL_INKY, COL_CLYDE };
    animSprite.fillCircle(gx, 76, 7, cols[i]);
    animSprite.fillRect(gx - 7, 76, 15, 7, cols[i]);
    animSprite.fillRect(gx - 5, 74, 3, 4, TFT_WHITE);
    animSprite.fillRect(gx + 2, 74, 3, 4, TFT_WHITE);
    animSprite.drawPixel(gx - 4, 75, TFT_BLUE);
    animSprite.drawPixel(gx + 3, 75, TFT_BLUE);
  }

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, COL_BG);
  animSprite.setCursor(74, 112);
  animSprite.print("D-PAD      : Steer Pac-Man");
  animSprite.setCursor(74, 128);
  animSprite.print("START      : Pause / Resume");
  animSprite.setCursor(74, 144);
  animSprite.print("B          : Quit to Launcher");

  if (bestScore > 0) {
    animSprite.setTextColor(TFT_CYAN, COL_BG);
    animSprite.setCursor(108, 168);
    animSprite.print("HIGH SCORE: ");
    animSprite.print(bestScore);
  }

  animSprite.setTextSize(2);
  animSprite.setTextColor(((animTick / 12) % 2 == 0) ? TFT_GREEN : TFT_YELLOW, COL_BG);
  animSprite.setCursor(68, 196);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void drawOverlays(unsigned long now) {
  if (readyBanner && now < readyUntil) {
    animSprite.fillRect(MAZE_X + 64, MAZE_Y + 112, 82, 18, COL_BG);
    animSprite.drawRect(MAZE_X + 64, MAZE_Y + 112, 82, 18, TFT_YELLOW);
    animSprite.setTextColor(TFT_YELLOW, COL_BG);
    animSprite.setTextSize(1);
    animSprite.setCursor(MAZE_X + 84, MAZE_Y + 117);
    animSprite.print("READY!");
  } else if (levelClearPause) {
    animSprite.fillRect(MAZE_X + 46, MAZE_Y + 94, 118, 24, COL_BG);
    animSprite.drawRect(MAZE_X + 46, MAZE_Y + 94, 118, 24, TFT_GREEN);
    animSprite.setTextColor(TFT_GREEN, COL_BG);
    animSprite.setTextSize(1);
    animSprite.setCursor(MAZE_X + 64, MAZE_Y + 102);
    animSprite.print("STAGE CLEAR!");
  }

  if (gamePaused) {
    animSprite.fillRect(88, 92, 144, 56, COL_BG);
    animSprite.drawRect(86, 90, 148, 60, TFT_WHITE);
    animSprite.setTextColor(TFT_YELLOW, COL_BG);
    animSprite.setTextSize(2);
    animSprite.setCursor(124, 102);
    animSprite.print("PAUSED");
    animSprite.setTextColor(TFT_WHITE, COL_BG);
    animSprite.setTextSize(1);
    animSprite.setCursor(102, 128);
    animSprite.print("START to Resume");
  }

  if (resumeCountdownActive) {
    animSprite.fillRect(102, 76, 116, 86, COL_BG);
    animSprite.drawRect(100, 74, 120, 90, TFT_WHITE);
    animSprite.setTextColor(TFT_YELLOW, COL_BG);
    animSprite.setTextSize(2);
    animSprite.setCursor(124, 84);
    animSprite.print("RESUME");
    animSprite.setTextSize(4);
    animSprite.setCursor(148, 114);
    animSprite.print(resumeCountdownVal);
  }

  if (quitConfirm) {
    animSprite.fillRect(54, 76, 212, 88, COL_BG);
    animSprite.drawRect(52, 74, 216, 92, TFT_YELLOW);
    animSprite.setTextColor(TFT_YELLOW, COL_BG);
    animSprite.setTextSize(2);
    animSprite.setCursor(104, 92);
    animSprite.print("QUIT GAME?");
    animSprite.setTextColor(TFT_WHITE, COL_BG);
    animSprite.setTextSize(1);
    animSprite.setCursor(74, 130);
    animSprite.print("ENTER: Quit   B: Cancel");
  }

  if (gameOver) {
    animSprite.fillRect(58, 56, 204, 128, COL_BG);
    animSprite.drawRect(56, 54, 208, 132, TFT_RED);
    animSprite.setTextColor(TFT_RED, COL_BG);
    animSprite.setTextSize(2);
    animSprite.setCursor(106, 66);
    animSprite.print("GAME OVER");

    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, COL_BG);
    animSprite.setCursor(86, 96);
    animSprite.print("FINAL SCORE: ");
    animSprite.print(score);

    animSprite.setTextColor(TFT_WHITE, COL_BG);
    animSprite.setCursor(86, 114);
    animSprite.print("ALL-TIME BEST: ");
    animSprite.print(bestScore);

    if (savedRank > 0 && savedRank <= HighScoreManager::MAX_SCORES) {
      animSprite.setTextColor(TFT_GREEN, COL_BG);
      animSprite.setCursor(86, 132);
      animSprite.print("NEW RANK: #");
      animSprite.print(savedRank);
    }

    animSprite.setTextColor(TFT_CYAN, COL_BG);
    animSprite.setCursor(88, 158);
    animSprite.print("START: Play Again");
  }
}

inline void renderGameFrame(unsigned long now) {
  animSprite.fillSprite(COL_BG);
  drawMazeToSprite();
  drawSidebar(now);

  // Draw Pac-Man
  bool mouthOpen = ((animTick / 3) % 2 == 0);
  drawPacmanIcon(MAZE_X + (int)pac.x, MAZE_Y + (int)pac.y, 4, pac.dirX, pac.dirY, mouthOpen);

  // Draw Ghosts
  for (int i = 0; i < 4; i++) {
    drawGhostSprite(ghosts[i], now);
  }

  // Draw Score Popups
  for (int i = 0; i < 4; i++) {
    if (popups[i].active) {
      if (now >= popups[i].expiresAt) {
        popups[i].active = false;
      } else {
        animSprite.setTextColor(TFT_CYAN, COL_BG);
        animSprite.setTextSize(1);
        animSprite.setCursor(MAZE_X + popups[i].x - 8, MAZE_Y + popups[i].y - 4);
        animSprite.print(popups[i].points);
      }
    }
  }

  drawOverlays(now);
  animSprite.pushSprite(0, 0);
}

// ===================== LIFECYCLE =====================
inline void setupGame() {
  launcherExit = false;
  menuTft.setRotation(3);
  menuTft.fillScreen(COL_BG);
  onMenu = true;
  gameOver = false;
  endScreenDrawn = false;
  quitConfirm = false;
  gamePaused = false;
  resumeCountdownActive = false;
  levelClearPause = false;
  readyBanner = false;
  animTick = 0;
  lastFrameMs = millis();
  lastDebounceMs = millis();
  loadBestScore();
}

inline void loopGame() {
  scanButtons();
  unsigned long now = millis();

  // Quit confirmation modal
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
    if (now - lastFrameMs >= FRAME_MS) {
      lastFrameMs = now;
      renderGameFrame(now);
    }
    updateButtons();
    delay(8);
    return;
  }

  // B initiates quit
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
    renderGameFrame(now);
    updateButtons();
    delay(8);
    return;
  }

  // Menu screen
  if (onMenu) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onMenu = false;
      resetGame();
    }
    if (now - lastFrameMs >= FRAME_MS) {
      lastFrameMs = now;
      animTick++;
      drawMenuScreen();
    }
    updateButtons();
    delay(8);
    return;
  }

  // Game Over screen
  if (gameOver) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      resetGame();
    }
    if (now - lastFrameMs >= FRAME_MS) {
      lastFrameMs = now;
      renderGameFrame(now);
    }
    updateButtons();
    delay(8);
    return;
  }

  // Pause toggle (START)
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
      } else {
        SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
      }
    }
    if (now - lastFrameMs >= FRAME_MS) {
      lastFrameMs = now;
      renderGameFrame(now);
    }
    updateButtons();
    delay(8);
    return;
  }

  if (gamePaused) {
    if (now - lastFrameMs >= FRAME_MS) {
      lastFrameMs = now;
      renderGameFrame(now);
    }
    updateButtons();
    delay(8);
    return;
  }

  // Steering input (buffered continuously)
  if (buttons[Up].pressed)    { pac.nextDirX = 0;  pac.nextDirY = -1; }
  if (buttons[Down].pressed)  { pac.nextDirX = 0;  pac.nextDirY = 1;  }
  if (buttons[Left].pressed)  { pac.nextDirX = -1; pac.nextDirY = 0;  }
  if (buttons[Right].pressed) { pac.nextDirX = 1;  pac.nextDirY = 0;  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    animTick++;

    if (levelClearPause) {
      if (now >= levelClearUntil) {
        levelClearPause = false;
        startNextLevel();
      }
    } else if (readyBanner) {
      if (now >= readyUntil) readyBanner = false;
    } else {
      updatePacman();
      if (!levelClearPause) {
        updateGhosts(now);
        checkCollisions(now);
      }
    }

    renderGameFrame(now);
  }

  updateButtons();
  delay(6);
}

} // namespace PacmanGame
