#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;

namespace DrMarioGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

// Portrait 240x320 (setRotation(2))
inline const int MAX_X = 239;
inline const int MAX_Y = 319;
inline const int BOARD_COLS = 8;
inline const int BOARD_ROWS = 16;
inline const int CELL_SIZE = 16;
inline const int BOARD_X = 14;
inline const int BOARD_Y = 44;
inline const int SIDE_X = 156;

enum CellLink { LINK_NONE = 0, LINK_RIGHT = 1, LINK_LEFT = 2, LINK_DOWN = 3, LINK_UP = 4 };

struct Cell {
  uint8_t t;    // 0=Empty, 1=Virus, 2=Pill
  uint8_t c;    // 1=Red, 2=Yellow, 3=Blue
  uint8_t link;
  bool operator!=(const Cell& o) const { return t != o.t || c != o.c || link != o.link; }
};

inline Cell board[BOARD_ROWS][BOARD_COLS];
inline Cell drawnBoard[BOARD_ROWS][BOARD_COLS]; // Dirty-cell cache eliminates flicker!
inline const uint16_t PIECE_COLORS[4] = { TFT_BLACK, TFT_RED, TFT_YELLOW, TFT_CYAN };

inline const int8_t OFF_X[4] = { 1, 0, -1, 0 };
inline const int8_t OFF_Y[4] = { 0, -1, 0, 1 };

struct Pill { int8_t x, y; uint8_t c1, c2, d; };
inline Pill curPill;
inline uint8_t nextC1 = 1, nextC2 = 2;

// ===================== STATE =====================
inline bool onStartScreen = true;
inline bool gameOver = false;
inline bool gamePaused = false;
inline bool quitConfirm = false;
inline bool fullRedraw = true;
inline bool pauseScreenDrawn = false;
inline bool endScreenShown = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;
inline bool resumeBoxDrawn = false;
inline bool isCascading = false;

inline unsigned long lastDebounceMs = 0;
inline unsigned long lastFallMs = 0;
inline unsigned long lastSoftDropMs = 0;
inline unsigned long lastCascadeMs = 0;
inline unsigned long fallDelayMs = 760;
inline const unsigned long DEBOUNCE_MS = 140;

inline int horizHeldDir = 0;
inline unsigned long horizHoldStartMs = 0;
inline unsigned long horizLastRepMs = 0;

inline long score = 0;
inline unsigned long bestScore = 0;
inline int virusCount = 0;
inline int level = 1;
inline int comboChain = 0;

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
  int cnt = HighScoreManager::loadScores("drmario", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void invalidateCache() {
  for (int r = 0; r < BOARD_ROWS; r++)
    for (int c = 0; c < BOARD_COLS; c++)
      drawnBoard[r][c] = { 255, 255, 255 };
}

inline bool checkCollision(int8_t nx, int8_t ny, uint8_t nd) {
  int8_t x2 = nx + OFF_X[nd];
  int8_t y2 = ny + OFF_Y[nd];
  if (nx < 0 || nx >= BOARD_COLS || ny < 0 || ny >= BOARD_ROWS) return true;
  if (x2 < 0 || x2 >= BOARD_COLS || y2 < 0 || y2 >= BOARD_ROWS) return true;
  if (board[ny][nx].t != 0 || board[y2][x2].t != 0) return true;
  return false;
}

// ===================== DRAWING =====================
inline void drawCell(int col, int row, const Cell& cell) {
  int px = BOARD_X + col * CELL_SIZE;
  int py = BOARD_Y + row * CELL_SIZE;
  menuTft.fillRect(px, py, CELL_SIZE, CELL_SIZE, TFT_BLACK);
  if (cell.t == 0) return;

  uint16_t col565 = PIECE_COLORS[cell.c];
  if (cell.t == 1) {
    // Virus sprite
    menuTft.fillCircle(px + 8, py + 8, 6, col565);
    menuTft.fillRect(px + 4, py + 5, 3, 3, TFT_WHITE);
    menuTft.fillRect(px + 9, py + 5, 3, 3, TFT_WHITE);
    menuTft.drawPixel(px + 5, py + 6, TFT_BLACK);
    menuTft.drawPixel(px + 10, py + 6, TFT_BLACK);
    menuTft.drawFastHLine(px + 5, py + 11, 6, TFT_BLACK);
  } else {
    int r = 5;
    if (cell.link == LINK_NONE) {
      menuTft.fillRoundRect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, r, col565);
    } else if (cell.link == LINK_RIGHT) {
      menuTft.fillRoundRect(px + 1, py + 1, CELL_SIZE, CELL_SIZE - 2, r, col565);
      menuTft.fillRect(px + r, py + 1, CELL_SIZE - r, CELL_SIZE - 2, col565);
    } else if (cell.link == LINK_LEFT) {
      menuTft.fillRoundRect(px - 1, py + 1, CELL_SIZE, CELL_SIZE - 2, r, col565);
      menuTft.fillRect(px - 1, py + 1, CELL_SIZE - r, CELL_SIZE - 2, col565);
    } else if (cell.link == LINK_DOWN) {
      menuTft.fillRoundRect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE, r, col565);
      menuTft.fillRect(px + 1, py + r, CELL_SIZE - 2, CELL_SIZE - r, col565);
    } else if (cell.link == LINK_UP) {
      menuTft.fillRoundRect(px + 1, py - 1, CELL_SIZE - 2, CELL_SIZE, r, col565);
      menuTft.fillRect(px + 1, py - 1, CELL_SIZE - 2, CELL_SIZE - r, col565);
    }
    menuTft.fillRect(px + 4, py + 4, 3, 2, TFT_WHITE);
  }
}

inline void syncBoardDisplay() {
  // Build composite view including active falling pill
  Cell view[BOARD_ROWS][BOARD_COLS];
  memcpy(view, board, sizeof(board));

  if (!isCascading && !gameOver && !gamePaused) {
    uint8_t l1 = LINK_NONE, l2 = LINK_NONE;
    if (curPill.d == 0) { l1 = LINK_RIGHT; l2 = LINK_LEFT; }
    else if (curPill.d == 1) { l1 = LINK_UP; l2 = LINK_DOWN; }
    else if (curPill.d == 2) { l1 = LINK_LEFT; l2 = LINK_RIGHT; }
    else { l1 = LINK_DOWN; l2 = LINK_UP; }
    int8_t x2 = curPill.x + OFF_X[curPill.d];
    int8_t y2 = curPill.y + OFF_Y[curPill.d];
    if (curPill.y >= 0 && curPill.y < BOARD_ROWS && curPill.x >= 0 && curPill.x < BOARD_COLS)
      view[curPill.y][curPill.x] = { 2, curPill.c1, l1 };
    if (y2 >= 0 && y2 < BOARD_ROWS && x2 >= 0 && x2 < BOARD_COLS)
      view[y2][x2] = { 2, curPill.c2, l2 };
  }

  for (int r = 0; r < BOARD_ROWS; r++) {
    for (int c = 0; c < BOARD_COLS; c++) {
      if (view[r][c] != drawnBoard[r][c]) {
        drawCell(c, r, view[r][c]);
        drawnBoard[r][c] = view[r][c];
      }
    }
  }
}

inline void drawBottleFrame() {
  uint16_t col = 0x529F;
  // Bottle neck
  menuTft.drawRect(BOARD_X + 3 * CELL_SIZE - 3, BOARD_Y - 14, CELL_SIZE * 2 + 6, 14, col);
  menuTft.fillRect(BOARD_X + 3 * CELL_SIZE - 1, BOARD_Y - 12, CELL_SIZE * 2 + 2, 13, TFT_BLACK);
  // Bottle body
  menuTft.drawRoundRect(BOARD_X - 3, BOARD_Y - 3, BOARD_COLS * CELL_SIZE + 6, BOARD_ROWS * CELL_SIZE + 6, 6, col);
  menuTft.drawFastHLine(BOARD_X + 3 * CELL_SIZE - 1, BOARD_Y - 3, CELL_SIZE * 2 + 2, TFT_BLACK);
}

inline void drawSidePanel() {
  menuTft.fillRect(SIDE_X, 0, MAX_X - SIDE_X + 1, MAX_Y + 1, TFT_BLACK);
  menuTft.setTextSize(1);
  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 34);
  menuTft.print("NEXT");

  int px = SIDE_X + 6, py = 48;
  menuTft.fillRoundRect(px, py, 16, 14, 5, PIECE_COLORS[nextC1]);
  menuTft.fillRect(px + 6, py, 10, 14, PIECE_COLORS[nextC1]);
  menuTft.fillRoundRect(px + 16, py, 16, 14, 5, PIECE_COLORS[nextC2]);
  menuTft.fillRect(px + 16, py, 10, 14, PIECE_COLORS[nextC2]);
  menuTft.fillRect(px + 4, py + 3, 3, 2, TFT_WHITE);
  menuTft.fillRect(px + 20, py + 3, 3, 2, TFT_WHITE);

  menuTft.setCursor(SIDE_X, 92);  menuTft.print("SCORE");
  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 106); menuTft.print(score);

  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 132); menuTft.print("BEST");
  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 146); menuTft.print(bestScore);

  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 174); menuTft.print("VIRUS");
  menuTft.setTextColor(TFT_RED, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 188); menuTft.print(virusCount);

  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 214); menuTft.print("LEVEL");
  menuTft.setTextColor(TFT_GREEN, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 228); menuTft.print(level);

  menuTft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  menuTft.setCursor(SIDE_X, 278); menuTft.print("ST:Pause");
  menuTft.setCursor(SIDE_X, 292); menuTft.print("B:Quit");
}

inline void drawStartScreen() {
  menuTft.fillScreen(TFT_BLACK);
  menuTft.drawRect(8, 8, MAX_X - 15, MAX_Y - 15, TFT_RED);
  menuTft.setTextColor(TFT_RED, TFT_BLACK);
  menuTft.setTextSize(3);
  menuTft.setCursor(38, 36);
  menuTft.print("DR. MARIO");
  menuTft.drawFastHLine(24, 72, 192, TFT_DARKGREY);

  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setTextSize(1);
  menuTft.setCursor(28, 100); menuTft.print("LEFT/RIGHT : Move Pill");
  menuTft.setCursor(28, 120); menuTft.print("UP / ENTER : Rotate CW");
  menuTft.setCursor(28, 140); menuTft.print("A          : Rotate CCW");
  menuTft.setCursor(28, 160); menuTft.print("DOWN       : Soft Drop");
  menuTft.setCursor(28, 180); menuTft.print("START      : Pause");
  menuTft.setCursor(28, 200); menuTft.print("B          : Quit");

  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setTextSize(2);
  menuTft.setCursor(38, 258);
  menuTft.print("PRESS START");
}

inline void drawPauseOverlay() {
  int x = 35, y = 120, w = 170, h = 76;
  menuTft.fillRect(x, y, w, h, TFT_BLACK);
  menuTft.drawRect(x, y, w, h, TFT_WHITE);
  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setTextSize(2);
  menuTft.setCursor(x + 48, y + 16);
  menuTft.print("PAUSED");
  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setTextSize(1);
  menuTft.setCursor(x + 36, y + 50);
  menuTft.print("START to Resume");
  pauseScreenDrawn = true;
}

inline void drawQuitOverlay() {
  int x = 22, y = 114, w = 196, h = 88;
  menuTft.fillRect(x, y, w, h, TFT_BLACK);
  menuTft.drawRect(x, y, w, h, TFT_YELLOW);
  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setTextSize(2);
  menuTft.setCursor(x + 42, y + 18);
  menuTft.print("QUIT GAME?");
  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setTextSize(1);
  menuTft.setCursor(x + 28, y + 54);
  menuTft.print("ENTER: Quit   B: Cancel");
}

inline void drawResumeCountdown() {
  int x = 54, y = 112, w = 132, h = 92;
  if (!resumeBoxDrawn) {
    menuTft.fillRect(x, y, w, h, TFT_BLACK);
    menuTft.drawRect(x, y, w, h, TFT_WHITE);
    menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
    menuTft.setTextSize(2);
    menuTft.setCursor(x + 28, y + 12);
    menuTft.print("RESUME");
    resumeBoxDrawn = true;
  }
  menuTft.fillRect(x + 42, y + 38, 48, 38, TFT_BLACK);
  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setTextSize(4);
  menuTft.setCursor(x + 54, y + 42);
  menuTft.print(resumeCountdownVal);
}

inline void displayGameOver() {
  int rank = HighScoreManager::saveScore("drmario", score);
  loadBestScore();

  int x = 22, y = 94, w = 196, h = 128;
  menuTft.fillRect(x, y, w, h, TFT_BLACK);
  menuTft.drawRect(x, y, w, h, TFT_RED);
  menuTft.setTextColor(TFT_RED, TFT_BLACK);
  menuTft.setTextSize(2);
  menuTft.setCursor(x + 42, y + 14);
  menuTft.print("GAME OVER");
  menuTft.setTextSize(1);
  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setCursor(x + 36, y + 46); menuTft.print("SCORE: "); menuTft.print(score);
  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setCursor(x + 36, y + 64); menuTft.print("BEST:  "); menuTft.print(bestScore);
  if (rank > 0 && rank <= HighScoreManager::MAX_SCORES) {
    menuTft.setTextColor(TFT_GREEN, TFT_BLACK);
    menuTft.setCursor(x + 36, y + 82); menuTft.print("RANK:  #"); menuTft.print(rank);
  }
  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(x + 34, y + 106); menuTft.print("START: Play Again");
}

// ===================== GAME LOGIC =====================
inline void spawnPill() {
  curPill = { 3, 0, nextC1, nextC2, 0 };
  nextC1 = random(1, 4);
  nextC2 = random(1, 4);
  comboChain = 0;
  drawSidePanel();
  if (checkCollision(curPill.x, curPill.y, curPill.d)) {
    gameOver = true;
    SoundManager::play(SoundManager::SOUND_GAME_OVER);
  }
}

inline void initLevel() {
  gameOver = false;
  gamePaused = false;
  quitConfirm = false;
  resumeCountdownActive = false;
  pauseScreenDrawn = false;
  endScreenShown = false;
  isCascading = false;
  comboChain = 0;
  horizHeldDir = 0;

  virusCount = min(4 + level * 4, 48);
  fallDelayMs = max(130UL, 760UL - (unsigned long)(level - 1) * 50UL);

  for (int r = 0; r < BOARD_ROWS; r++)
    for (int c = 0; c < BOARD_COLS; c++)
      board[r][c] = { 0, 0, LINK_NONE };

  int placed = 0;
  int minRow = max(4, 9 - level / 2);
  while (placed < virusCount) {
    int r = random(minRow, BOARD_ROWS);
    int c = random(0, BOARD_COLS);
    if (board[r][c].t == 0) {
      board[r][c] = { 1, (uint8_t)((placed % 3) + 1), LINK_NONE };
      placed++;
    }
  }

  nextC1 = random(1, 4);
  nextC2 = random(1, 4);
  loadBestScore();
  menuTft.fillScreen(TFT_BLACK);
  drawBottleFrame();
  invalidateCache();
  spawnPill();
  syncBoardDisplay();
  fullRedraw = false;
  lastFallMs = millis();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline void rotatePill(int8_t dirSign) {
  uint8_t nd = (curPill.d + dirSign + 4) % 4;
  if (!checkCollision(curPill.x, curPill.y, nd)) { curPill.d = nd; }
  else if (!checkCollision(curPill.x - 1, curPill.y, nd)) { curPill.x--; curPill.d = nd; }
  else if (!checkCollision(curPill.x + 1, curPill.y, nd)) { curPill.x++; curPill.d = nd; }
  else if (!checkCollision(curPill.x, curPill.y - 1, nd)) { curPill.y--; curPill.d = nd; }
  else return;
  SoundManager::play(SoundManager::SOUND_MENU_MOVE);
}

inline void processMatches() {
  bool matched[BOARD_ROWS][BOARD_COLS];
  memset(matched, false, sizeof(matched));
  bool found = false;

  for (int r = 0; r < BOARD_ROWS; r++) {
    int len = 1;
    for (int c = 1; c <= BOARD_COLS; c++) {
      if (c < BOARD_COLS && board[r][c].t != 0 && board[r][c].c == board[r][c - 1].c) len++;
      else {
        if (len >= 4) { for (int i = c - len; i < c; i++) matched[r][i] = true; found = true; }
        len = 1;
      }
    }
  }
  for (int c = 0; c < BOARD_COLS; c++) {
    int len = 1;
    for (int r = 1; r <= BOARD_ROWS; r++) {
      if (r < BOARD_ROWS && board[r][c].t != 0 && board[r][c].c == board[r - 1][c].c) len++;
      else {
        if (len >= 4) { for (int i = r - len; i < r; i++) matched[i][c] = true; found = true; }
        len = 1;
      }
    }
  }

  if (found) {
    int vClr = 0, pClr = 0;
    for (int r = 0; r < BOARD_ROWS; r++) {
      for (int c = 0; c < BOARD_COLS; c++) {
        if (matched[r][c]) {
          if (board[r][c].t == 1) { virusCount--; vClr++; }
          else pClr++;
          board[r][c] = { 0, 0, LINK_NONE };
        }
      }
    }
    score += (vClr * 100L + pClr * 10L) * (1L << min(comboChain, 4));
    if ((unsigned long)score > bestScore) bestScore = score;
    comboChain++;

    // Repair broken links
    for (int r = 0; r < BOARD_ROWS; r++) {
      for (int c = 0; c < BOARD_COLS; c++) {
        if (board[r][c].t == 2) {
          if (board[r][c].link == LINK_RIGHT && (c + 1 >= BOARD_COLS || board[r][c + 1].t != 2 || board[r][c + 1].link != LINK_LEFT)) board[r][c].link = LINK_NONE;
          if (board[r][c].link == LINK_LEFT  && (c - 1 < 0 || board[r][c - 1].t != 2 || board[r][c - 1].link != LINK_RIGHT)) board[r][c].link = LINK_NONE;
          if (board[r][c].link == LINK_DOWN  && (r + 1 >= BOARD_ROWS || board[r + 1][c].t != 2 || board[r + 1][c].link != LINK_UP)) board[r][c].link = LINK_NONE;
          if (board[r][c].link == LINK_UP    && (r - 1 < 0 || board[r - 1][c].t != 2 || board[r - 1][c].link != LINK_DOWN)) board[r][c].link = LINK_NONE;
        }
      }
    }
    SoundManager::play(vClr > 0 ? SoundManager::SOUND_COIN : SoundManager::SOUND_SCORE_TALLY);
    drawSidePanel();
    syncBoardDisplay();
    isCascading = true;
    lastCascadeMs = millis();
  } else {
    if (virusCount <= 0) {
      level++;
      SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
      initLevel();
    } else {
      spawnPill();
      syncBoardDisplay();
    }
  }
}

inline void stepGravity() {
  if (!checkCollision(curPill.x, curPill.y + 1, curPill.d)) {
    curPill.y++;
    syncBoardDisplay();
  } else {
    int8_t x2 = curPill.x + OFF_X[curPill.d];
    int8_t y2 = curPill.y + OFF_Y[curPill.d];
    uint8_t l1 = LINK_NONE, l2 = LINK_NONE;
    if (curPill.d == 0) { l1 = LINK_RIGHT; l2 = LINK_LEFT; }
    else if (curPill.d == 1) { l1 = LINK_UP; l2 = LINK_DOWN; }
    else if (curPill.d == 2) { l1 = LINK_LEFT; l2 = LINK_RIGHT; }
    else { l1 = LINK_DOWN; l2 = LINK_UP; }
    board[curPill.y][curPill.x] = { 2, curPill.c1, l1 };
    board[y2][x2] = { 2, curPill.c2, l2 };
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    processMatches();
  }
}

// ===================== LIFECYCLE =====================
inline void setupGame() {
  launcherExit = false;
  menuTft.setRotation(2);
  menuTft.fillScreen(TFT_BLACK);
  onStartScreen = true;
  gameOver = false;
  gamePaused = false;
  quitConfirm = false;
  fullRedraw = true;
  pauseScreenDrawn = false;
  endScreenShown = false;
  resumeCountdownActive = false;
  isCascading = false;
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
      fullRedraw = true;
      pauseScreenDrawn = false;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if (tapped(Enter) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      launcherExit = true;
      updateButtons();
      return;
    }
    updateButtons();
    delay(10);
    return;
  }

  if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    if (onStartScreen) {
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
      launcherExit = true;
      updateButtons();
      return;
    }
    quitConfirm = true;
    drawQuitOverlay();
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    updateButtons();
    delay(10);
    return;
  }

  if (onStartScreen) {
    if (fullRedraw) { drawStartScreen(); fullRedraw = false; }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onStartScreen = false;
      level = 1;
      score = 0;
      initLevel();
    }
    updateButtons();
    delay(10);
    return;
  }

  if (gameOver) {
    if (!endScreenShown) { displayGameOver(); endScreenShown = true; }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      level = 1;
      score = 0;
      initLevel();
    }
    updateButtons();
    delay(10);
    return;
  }

  if (tapped(Start) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    if (resumeCountdownActive) {
      resumeCountdownActive = false;
      gamePaused = true;
      pauseScreenDrawn = false;
    } else {
      gamePaused = !gamePaused;
      if (!gamePaused) {
        pauseScreenDrawn = false;
        resumeCountdownActive = true;
        resumeBoxDrawn = false;
        resumeCountdownVal = 3;
        resumeCountdownMs = now;
        drawResumeCountdown();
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
        fullRedraw = true;
        lastFallMs = now;
      } else {
        drawResumeCountdown();
        SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
      }
    }
    updateButtons();
    delay(10);
    return;
  }

  if (gamePaused) {
    if (!pauseScreenDrawn) drawPauseOverlay();
    updateButtons();
    delay(10);
    return;
  }

  if (fullRedraw) {
    menuTft.fillScreen(TFT_BLACK);
    drawBottleFrame();
    drawSidePanel();
    invalidateCache();
    syncBoardDisplay();
    fullRedraw = false;
  }

  if (isCascading) {
    if (now - lastCascadeMs >= 95) {
      lastCascadeMs = now;
      bool fallen = false;
      for (int r = BOARD_ROWS - 2; r >= 0; r--) {
        for (int c = 0; c < BOARD_COLS; c++) {
          if (board[r][c].t == 2) {
            if (board[r][c].link == LINK_NONE && board[r + 1][c].t == 0) {
              board[r + 1][c] = board[r][c];
              board[r][c] = { 0, 0, LINK_NONE };
              fallen = true;
            } else if (board[r][c].link == LINK_RIGHT && board[r + 1][c].t == 0 && board[r + 1][c + 1].t == 0) {
              board[r + 1][c] = board[r][c];
              board[r + 1][c + 1] = board[r][c + 1];
              board[r][c] = { 0, 0, LINK_NONE };
              board[r][c + 1] = { 0, 0, LINK_NONE };
              fallen = true;
            } else if (board[r][c].link == LINK_UP && board[r + 1][c].t == 0) {
              board[r + 1][c] = board[r][c];
              board[r][c] = board[r - 1][c];
              board[r - 1][c] = { 0, 0, LINK_NONE };
              fallen = true;
            }
          }
        }
      }
      if (fallen) syncBoardDisplay();
      else { isCascading = false; processMatches(); }
    }
  } else {
    int hDir = buttons[Left].pressed ? -1 : (buttons[Right].pressed ? 1 : 0);
    if (hDir != 0) {
      if (hDir != horizHeldDir) {
        horizHeldDir = hDir;
        horizHoldStartMs = now;
        horizLastRepMs = now;
        if (!checkCollision(curPill.x + hDir, curPill.y, curPill.d)) {
          curPill.x += hDir;
          syncBoardDisplay();
          SoundManager::play(SoundManager::SOUND_MENU_MOVE);
        }
      } else if (now - horizHoldStartMs >= 180 && now - horizLastRepMs >= 70) {
        horizLastRepMs = now;
        if (!checkCollision(curPill.x + hDir, curPill.y, curPill.d)) {
          curPill.x += hDir;
          syncBoardDisplay();
        }
      }
    } else {
      horizHeldDir = 0;
    }

    if (tapped(Up) || tapped(Enter)) { rotatePill(1); syncBoardDisplay(); }
    if (tapped(A))                   { rotatePill(-1); syncBoardDisplay(); }
    if (buttons[Down].pressed && now - lastSoftDropMs >= 55) {
      lastSoftDropMs = now;
      stepGravity();
      lastFallMs = now;
    }
    if (!isCascading && now - lastFallMs >= fallDelayMs) {
      lastFallMs = now;
      stepGravity();
    }
  }

  updateButtons();
  delay(8);
}

} // namespace DrMarioGame
