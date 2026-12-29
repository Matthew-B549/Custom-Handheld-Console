#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace MinesweeperGame {

inline bool launcherExit = false;

inline bool shouldExitToLauncher() {
  return launcherExit;
}

// ===================== DIFFICULTY & GRID =====================
inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const int MAX_ROWS = 10;
inline const int MAX_COLS = 14;

struct DifficultyConfig {
  const char* name;
  int cols;
  int rows;
  int mines;
  int cellSize;
  int scoreBonus;
};

inline const DifficultyConfig DIFFS[3] = {
  { "EASY",   9,  9, 10, 20, 1000 },
  { "MEDIUM", 12, 9, 20, 20, 2500 },
  { "HARD",   14, 10, 32, 18, 5000 }
};

inline int selectedDiff = 0;
inline int gridCols = 9;
inline int gridRows = 9;
inline int totalMines = 10;
inline int cellSize = 20;
inline int gridOffsetX = 0;
inline int gridOffsetY = 0;

enum CellState { HIDDEN, REVEALED, FLAGGED };

struct Cell {
  bool mine;
  bool detonated;
  uint8_t adj;
  CellState state;
};

inline Cell grid[MAX_ROWS][MAX_COLS];

// ===================== STATE =====================
inline int cursorRow = 0;
inline int cursorCol = 0;
inline int revealedCount = 0;
inline int flagCount = 0;
inline bool firstClick = true;
inline bool gameOver = false;
inline bool gameWon = false;
inline bool onMenu = true;
inline bool quitConfirm = false;
inline bool gamePaused = false;

inline unsigned long gameStartMs = 0;
inline unsigned long pauseStartMs = 0;
inline unsigned long totalPausedMs = 0;
inline unsigned long timeElapsed = 0;
inline unsigned long finalScore = 0;
inline unsigned long bestScore = 0;
inline int savedRank = 0;

inline unsigned long lastDebounceMs = 0;
inline const unsigned long DEBOUNCE_MS = 140;

// Smooth cursor hold-to-repeat
inline unsigned long navHoldStartMs = 0;
inline unsigned long navLastRepeatMs = 0;
inline int navHeldDir = -1; // 0=U,1=D,2=L,3=R

inline unsigned long lastRenderMs = 0;
inline bool dirty = true;

// ===================== BUTTONS =====================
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

// ===================== HELPERS =====================
inline bool isValid(int r, int c) {
  return r >= 0 && r < gridRows && c >= 0 && c < gridCols;
}

inline void loadBestScore() {
  unsigned long scores[HighScoreManager::MAX_SCORES];
  int cnt = HighScoreManager::loadScores("minesweeper", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void applyDifficulty() {
  const DifficultyConfig& cfg = DIFFS[selectedDiff];
  gridCols = cfg.cols;
  gridRows = cfg.rows;
  totalMines = cfg.mines;
  cellSize = cfg.cellSize;
  int gridW = gridCols * cellSize;
  int gridH = gridRows * cellSize;
  gridOffsetX = (SCREEN_W - gridW) / 2;
  // Playable vertical area is y=28..222 (height 194)
  gridOffsetY = 28 + (194 - gridH) / 2;
}

inline void placeMines(int safeR, int safeC) {
  int placed = 0;
  while (placed < totalMines) {
    int r = random(0, gridRows);
    int c = random(0, gridCols);
    if (abs(r - safeR) <= 1 && abs(c - safeC) <= 1) continue;
    if (!grid[r][c].mine) {
      grid[r][c].mine = true;
      placed++;
    }
  }
  for (int r = 0; r < gridRows; r++) {
    for (int c = 0; c < gridCols; c++) {
      if (grid[r][c].mine) continue;
      uint8_t cnt = 0;
      for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
          if (dr == 0 && dc == 0) continue;
          if (isValid(r + dr, c + dc) && grid[r + dr][c + dc].mine) cnt++;
        }
      }
      grid[r][c].adj = cnt;
    }
  }
}

// Iterative flood-fill (safe on ESP32 stack!)
inline void revealFlood(int startR, int startC) {
  int stackR[MAX_ROWS * MAX_COLS];
  int stackC[MAX_ROWS * MAX_COLS];
  int sp = 0;
  stackR[sp] = startR;
  stackC[sp] = startC;
  sp++;

  while (sp > 0) {
    sp--;
    int r = stackR[sp];
    int c = stackC[sp];
    if (!isValid(r, c)) continue;
    if (grid[r][c].state != HIDDEN || grid[r][c].mine) continue;

    grid[r][c].state = REVEALED;
    revealedCount++;

    if (grid[r][c].adj == 0) {
      for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
          if (dr == 0 && dc == 0) continue;
          int nr = r + dr, nc = c + dc;
          if (isValid(nr, nc) && grid[nr][nc].state == HIDDEN && !grid[nr][nc].mine) {
            if (sp < MAX_ROWS * MAX_COLS) {
              stackR[sp] = nr;
              stackC[sp] = nc;
              sp++;
            }
          }
        }
      }
    }
  }
}

inline void resetGame() {
  applyDifficulty();
  for (int r = 0; r < MAX_ROWS; r++) {
    for (int c = 0; c < MAX_COLS; c++) {
      grid[r][c] = { false, false, 0, HIDDEN };
    }
  }
  cursorRow = gridRows / 2;
  cursorCol = gridCols / 2;
  revealedCount = 0;
  flagCount = 0;
  firstClick = true;
  gameOver = false;
  gameWon = false;
  quitConfirm = false;
  gamePaused = false;
  timeElapsed = 0;
  totalPausedMs = 0;
  finalScore = 0;
  savedRank = 0;
  dirty = true;
  loadBestScore();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline void checkWin() {
  int safeCells = gridRows * gridCols - totalMines;
  if (revealedCount >= safeCells) {
    gameWon = true;
    for (int r = 0; r < gridRows; r++) {
      for (int c = 0; c < gridCols; c++) {
        if (grid[r][c].mine && grid[r][c].state == HIDDEN) {
          grid[r][c].state = FLAGGED;
          flagCount++;
        }
      }
    }
    long timeBonus = max(100L, 3000L - (long)timeElapsed * 12L);
    finalScore = DIFFS[selectedDiff].scoreBonus + timeBonus;
    savedRank = HighScoreManager::saveScore("minesweeper", finalScore);
    loadBestScore();
    SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
  }
}

inline void triggerDefeat(int hitR, int hitC) {
  grid[hitR][hitC].detonated = true;
  grid[hitR][hitC].state = REVEALED;
  gameOver = true;
  for (int r = 0; r < gridRows; r++) {
    for (int c = 0; c < gridCols; c++) {
      if (grid[r][c].mine && grid[r][c].state == HIDDEN) {
        grid[r][c].state = REVEALED;
      }
    }
  }
  SoundManager::play(SoundManager::SOUND_PLAYER_DEATH);
}

inline void handleReveal() {
  if (firstClick) {
    firstClick = false;
    placeMines(cursorRow, cursorCol);
    gameStartMs = millis();
  }

  Cell& cell = grid[cursorRow][cursorCol];
  if (cell.state == FLAGGED) return;

  if (cell.state == REVEALED) {
    // Chord reveal if adjacent flags == cell.adj
    if (cell.adj > 0) {
      int adjFlags = 0;
      for (int dr = -1; dr <= 1; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
          if (dr == 0 && dc == 0) continue;
          if (isValid(cursorRow + dr, cursorCol + dc) && grid[cursorRow + dr][cursorCol + dc].state == FLAGGED) {
            adjFlags++;
          }
        }
      }
      if (adjFlags == cell.adj) {
        bool hit = false;
        int hitR = -1, hitC = -1;
        for (int dr = -1; dr <= 1; dr++) {
          for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0) continue;
            int nr = cursorRow + dr, nc = cursorCol + dc;
            if (isValid(nr, nc) && grid[nr][nc].state == HIDDEN) {
              if (grid[nr][nc].mine) {
                hit = true;
                hitR = nr;
                hitC = nc;
              } else {
                revealFlood(nr, nc);
              }
            }
          }
        }
        if (hit) {
          triggerDefeat(hitR, hitC);
        } else {
          SoundManager::play(SoundManager::SOUND_COIN);
          checkWin();
        }
      }
    }
    return;
  }

  if (cell.mine) {
    triggerDefeat(cursorRow, cursorCol);
    return;
  }

  revealFlood(cursorRow, cursorCol);
  SoundManager::play(SoundManager::SOUND_MENU_MOVE);
  checkWin();
}

inline void handleFlag() {
  Cell& cell = grid[cursorRow][cursorCol];
  if (cell.state == REVEALED) return;
  if (cell.state == HIDDEN) {
    cell.state = FLAGGED;
    flagCount++;
    SoundManager::play(SoundManager::SOUND_POWERUP);
  } else {
    cell.state = HIDDEN;
    flagCount--;
    SoundManager::play(SoundManager::SOUND_MENU_BACK);
  }
}

// ===================== RENDERING =====================
inline uint16_t getNumberColor(int n) {
  switch (n) {
    case 1: return 0x001F; // Blue
    case 2: return 0x0400; // Dark Green
    case 3: return TFT_RED;
    case 4: return 0x0010; // Navy
    case 5: return 0x8000; // Maroon
    case 6: return 0x0410; // Teal
    case 7: return TFT_BLACK;
    case 8: return 0x4208; // Dark Grey
    default: return TFT_BLACK;
  }
}

inline void drawSmiley(int cx, int cy) {
  animSprite.fillCircle(cx, cy, 9, TFT_YELLOW);
  animSprite.drawCircle(cx, cy, 9, TFT_BLACK);
  if (gameOver) {
    // X eyes + frown
    animSprite.drawLine(cx - 5, cy - 4, cx - 2, cy - 1, TFT_BLACK);
    animSprite.drawLine(cx - 2, cy - 4, cx - 5, cy - 1, TFT_BLACK);
    animSprite.drawLine(cx + 2, cy - 4, cx + 5, cy - 1, TFT_BLACK);
    animSprite.drawLine(cx + 5, cy - 4, cx + 2, cy - 1, TFT_BLACK);
    animSprite.drawFastHLine(cx - 3, cy + 4, 7, TFT_BLACK);
    animSprite.drawPixel(cx - 4, cy + 5, TFT_BLACK);
    animSprite.drawPixel(cx + 4, cy + 5, TFT_BLACK);
  } else if (gameWon) {
    // Sunglasses + big grin
    animSprite.fillRect(cx - 6, cy - 4, 5, 3, TFT_BLACK);
    animSprite.fillRect(cx + 2, cy - 4, 5, 3, TFT_BLACK);
    animSprite.drawFastHLine(cx - 1, cy - 3, 3, TFT_BLACK);
    animSprite.drawFastHLine(cx - 3, cy + 4, 7, TFT_BLACK);
    animSprite.drawPixel(cx - 4, cy + 3, TFT_BLACK);
    animSprite.drawPixel(cx + 4, cy + 3, TFT_BLACK);
  } else {
    animSprite.fillRect(cx - 4, cy - 3, 2, 2, TFT_BLACK);
    animSprite.fillRect(cx + 3, cy - 3, 2, 2, TFT_BLACK);
    animSprite.drawFastHLine(cx - 3, cy + 4, 7, TFT_BLACK);
    animSprite.drawPixel(cx - 4, cy + 3, TFT_BLACK);
    animSprite.drawPixel(cx + 4, cy + 3, TFT_BLACK);
  }
}

inline void drawCellSprite(int r, int c) {
  int x = gridOffsetX + c * cellSize;
  int y = gridOffsetY + r * cellSize;
  const Cell& cell = grid[r][c];
  int s = cellSize;

  if (cell.state == HIDDEN || cell.state == FLAGGED) {
    animSprite.fillRect(x, y, s, s, 0xAD55); // Classic grey
    animSprite.drawFastHLine(x, y, s - 1, TFT_WHITE);
    animSprite.drawFastVLine(x, y, s - 1, TFT_WHITE);
    animSprite.drawFastHLine(x + 1, y + 1, s - 3, 0xDF1B);
    animSprite.drawFastHLine(x, y + s - 1, s, 0x528A);
    animSprite.drawFastVLine(x + s - 1, y, s, 0x528A);

    if (cell.state == FLAGGED) {
      int cx = x + s / 2;
      animSprite.drawFastVLine(cx - 1, y + 3, s - 7, TFT_BLACK);
      animSprite.fillRect(cx - 4, y + s - 5, 8, 2, TFT_BLACK);
      animSprite.fillTriangle(cx, y + 3, cx, y + s / 2 + 1, cx + 6, y + s / 2 - 2, TFT_RED);
      // Mark wrong flags on defeat
      if (gameOver && !cell.mine) {
        animSprite.drawLine(x + 3, y + 3, x + s - 4, y + s - 4, TFT_RED);
        animSprite.drawLine(x + s - 4, y + 3, x + 3, y + s - 4, TFT_RED);
      }
    }
  } else {
    uint16_t bg = cell.detonated ? TFT_RED : 0xCE79; // Light silver
    animSprite.fillRect(x, y, s, s, bg);
    animSprite.drawRect(x, y, s, s, 0x7BEF);

    if (cell.mine) {
      int cx = x + s / 2;
      int cy = y + s / 2;
      animSprite.drawFastHLine(cx - 5, cy, 11, TFT_BLACK);
      animSprite.drawFastVLine(cx, cy - 5, 11, TFT_BLACK);
      animSprite.fillCircle(cx, cy, 4, TFT_BLACK);
      animSprite.drawPixel(cx - 1, cy - 1, TFT_WHITE);
    } else if (cell.adj > 0) {
      animSprite.setTextColor(getNumberColor(cell.adj), bg);
      animSprite.setTextSize(s >= 20 ? 2 : 1);
      int tx = (s >= 20) ? (x + 5) : (x + 6);
      int ty = (s >= 20) ? (y + 3) : (y + 5);
      animSprite.setCursor(tx, ty);
      animSprite.print(cell.adj);
    }
  }
}

inline void renderMenu() {
  animSprite.fillSprite(0x10A2); // Dark slate
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);

  animSprite.setTextColor(TFT_CYAN, 0x10A2);
  animSprite.setTextSize(3);
  animSprite.setCursor(60, 24);
  animSprite.print("MINESWEEPER");

  // Difficulty selector
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_YELLOW, 0x10A2);
  animSprite.setCursor(82, 66);
  animSprite.print("SELECT DIFFICULTY (L/R)");

  for (int i = 0; i < 3; i++) {
    int bx = 26 + i * 94;
    bool sel = (i == selectedDiff);
    uint16_t bg = sel ? TFT_YELLOW : 0x2124;
    uint16_t fg = sel ? TFT_BLACK : TFT_WHITE;
    animSprite.fillRect(bx, 82, 82, 34, bg);
    animSprite.drawRect(bx, 82, 82, 34, sel ? TFT_WHITE : TFT_DARKGREY);
    animSprite.setTextColor(fg, bg);
    animSprite.setCursor(bx + 14, 88);
    animSprite.print(DIFFS[i].name);
    animSprite.setCursor(bx + 10, 102);
    animSprite.print(DIFFS[i].cols);
    animSprite.print("x");
    animSprite.print(DIFFS[i].rows);
    animSprite.print(" ");
    animSprite.print(DIFFS[i].mines);
    animSprite.print("M");
  }

  animSprite.setTextColor(TFT_WHITE, 0x10A2);
  animSprite.setCursor(62, 132);
  animSprite.print("D-PAD  : Move Cursor");
  animSprite.setCursor(62, 146);
  animSprite.print("ENTER  : Reveal / Chord");
  animSprite.setCursor(62, 160);
  animSprite.print("A      : Place / Remove Flag");
  animSprite.setCursor(62, 174);
  animSprite.print("START  : Pause   B: Quit");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_GREEN, 0x10A2);
  animSprite.setCursor(68, 200);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame() {
  animSprite.fillSprite(0x18E3); // Slate background

  // Top HUD bar
  animSprite.fillRect(0, 0, SCREEN_W, 26, TFT_BLACK);
  animSprite.drawFastHLine(0, 26, SCREEN_W, TFT_DARKGREY);

  // Mines remaining (LED red style)
  animSprite.fillRect(8, 4, 72, 18, 0x2000);
  animSprite.drawRect(8, 4, 72, 18, TFT_DARKGREY);
  animSprite.setTextColor(TFT_RED, 0x2000);
  animSprite.setTextSize(1);
  animSprite.setCursor(14, 9);
  int rem = totalMines - flagCount;
  animSprite.print("M:");
  if (rem >= 0 && rem < 10) animSprite.print("0");
  animSprite.print(rem);

  // Center smiley
  drawSmiley(160, 13);

  // Timer
  animSprite.fillRect(240, 4, 72, 18, 0x2000);
  animSprite.drawRect(240, 4, 72, 18, TFT_DARKGREY);
  animSprite.setTextColor(TFT_RED, 0x2000);
  animSprite.setCursor(246, 9);
  animSprite.print("T:");
  if (timeElapsed < 100) animSprite.print("0");
  if (timeElapsed < 10) animSprite.print("0");
  animSprite.print(min((unsigned long)999, timeElapsed));
  animSprite.print("s");

  // Grid border
  animSprite.drawRect(gridOffsetX - 2, gridOffsetY - 2, gridCols * cellSize + 4, gridRows * cellSize + 4, TFT_WHITE);

  // Cells
  for (int r = 0; r < gridRows; r++) {
    for (int c = 0; c < gridCols; c++) {
      drawCellSprite(r, c);
    }
  }

  // Crisp cursor highlight (inside cell edges so zero overlap artifacts!)
  int cx = gridOffsetX + cursorCol * cellSize;
  int cy = gridOffsetY + cursorRow * cellSize;
  animSprite.drawRect(cx, cy, cellSize, cellSize, TFT_YELLOW);
  animSprite.drawRect(cx + 1, cy + 1, cellSize - 2, cellSize - 2, TFT_YELLOW);

  // Bottom bar
  animSprite.fillRect(0, 224, SCREEN_W, 16, TFT_BLACK);
  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setTextSize(1);
  animSprite.setCursor(12, 228);
  animSprite.print("ENT:Reveal  A:Flag  START:Pause  B:Quit");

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

  if (gameWon || gameOver) {
    animSprite.fillRect(54, 54, 212, 130, TFT_BLACK);
    animSprite.drawRect(52, 52, 216, 134, gameWon ? TFT_GREEN : TFT_RED);
    animSprite.setTextColor(gameWon ? TFT_GREEN : TFT_RED, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(gameWon ? 112 : 104, 64);
    animSprite.print(gameWon ? "VICTORY!" : "BOOM!");

    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setCursor(82, 94);
    animSprite.print("TIME:  ");
    animSprite.print(timeElapsed);
    animSprite.print("s");

    if (gameWon) {
      animSprite.setCursor(82, 110);
      animSprite.print("SCORE: ");
      animSprite.print(finalScore);
    }

    if (bestScore > 0) {
      animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
      animSprite.setCursor(82, 126);
      animSprite.print("BEST:  ");
      animSprite.print(bestScore);
    }

    if (gameWon && savedRank > 0 && savedRank <= HighScoreManager::MAX_SCORES) {
      animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
      animSprite.setCursor(82, 142);
      animSprite.print("RANK:  #");
      animSprite.print(savedRank);
    }

    animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
    animSprite.setCursor(76, 162);
    animSprite.print("START: Again   B: Quit");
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
  gameWon = false;
  quitConfirm = false;
  gamePaused = false;
  navHeldDir = -1;
  dirty = true;
  lastDebounceMs = millis();
  loadBestScore();
}

inline void moveCursor(int dir) {
  int oldR = cursorRow, oldC = cursorCol;
  if (dir == 0 && cursorRow > 0) cursorRow--;
  else if (dir == 1 && cursorRow < gridRows - 1) cursorRow++;
  else if (dir == 2 && cursorCol > 0) cursorCol--;
  else if (dir == 3 && cursorCol < gridCols - 1) cursorCol++;
  if (cursorRow != oldR || cursorCol != oldC) {
    dirty = true;
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
  }
}

inline void loopGame() {
  scanButtons();
  unsigned long now = millis();

  if (quitConfirm) {
    if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      quitConfirm = false;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if (tapped(Enter) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      launcherExit = true;
      updateButtons();
      return;
    }
    if (dirty) { renderGame(); dirty = false; }
    updateButtons();
    delay(10);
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
    dirty = true;
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    renderGame();
    updateButtons();
    delay(10);
    return;
  }

  if (onMenu) {
    if ((tapped(Left) || tapped(Up)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      selectedDiff = (selectedDiff + 2) % 3;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if ((tapped(Right) || tapped(Down)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      selectedDiff = (selectedDiff + 1) % 3;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onMenu = false;
      resetGame();
      renderGame();
      dirty = false;
      updateButtons();
      delay(10);
      return;
    }
    if (dirty) { renderMenu(); dirty = false; }
    updateButtons();
    delay(10);
    return;
  }

  if (gameOver || gameWon) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      resetGame();
    }
    if (dirty) { renderGame(); dirty = false; }
    updateButtons();
    delay(10);
    return;
  }

  // Pause (START)
  if (tapped(Start) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    gamePaused = !gamePaused;
    if (gamePaused) {
      pauseStartMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else {
      totalPausedMs += (now - pauseStartMs);
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
    }
    dirty = true;
  }

  if (gamePaused) {
    if (dirty) { renderGame(); dirty = false; }
    updateButtons();
    delay(10);
    return;
  }

  // Live timer
  if (!firstClick) {
    unsigned long newElapsed = (now - gameStartMs - totalPausedMs) / 1000;
    if (newElapsed != timeElapsed) {
      timeElapsed = newElapsed;
      dirty = true;
    }
  }

  // Cursor navigation with hold-to-repeat
  int dir = -1;
  if (buttons[Up].pressed) dir = 0;
  else if (buttons[Down].pressed) dir = 1;
  else if (buttons[Left].pressed) dir = 2;
  else if (buttons[Right].pressed) dir = 3;

  if (dir != -1) {
    if (dir != navHeldDir) {
      navHeldDir = dir;
      navHoldStartMs = now;
      navLastRepeatMs = now;
      moveCursor(dir);
    } else if (now - navHoldStartMs >= 260 && now - navLastRepeatMs >= 95) {
      navLastRepeatMs = now;
      moveCursor(dir);
    }
  } else {
    navHeldDir = -1;
  }

  // ENTER reveals / chords
  if (tapped(Enter) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    handleReveal();
    dirty = true;
  }

  // A flags / unflags (NO LONGER CONFLICTS WITH PAUSE!)
  if (tapped(A) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    handleFlag();
    dirty = true;
  }

  if (dirty && now - lastRenderMs >= 25) {
    lastRenderMs = now;
    renderGame();
    dirty = false;
  }

  updateButtons();
  delay(8);
}

} // namespace MinesweeperGame
