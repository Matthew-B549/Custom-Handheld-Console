#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;

namespace TetrisGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

// Portrait mode: 240x320 (setRotation(2))
inline const int MAX_X = 239;
inline const int MAX_Y = 319;
inline const int BOARD_COLS = 10;
inline const int BOARD_ROWS = 20;
inline const int PIECE_SIZE = 4;
inline const int CELL_SIZE = 14;
inline const int BOARD_X = 8;
inline const int BOARD_Y = 24;
inline const int SIDE_X = 156;

inline uint16_t board[BOARD_ROWS][BOARD_COLS];
inline const uint16_t EMPTY_CELL = TFT_BLACK;

inline const uint16_t PIECE_COLORS[7] = {
  TFT_CYAN, TFT_BLUE, TFT_ORANGE, TFT_YELLOW, TFT_GREEN, TFT_MAGENTA, TFT_RED
};

inline const uint16_t PIECE_MASKS[7] = {
  0x0F00, // I
  0x8E00, // J
  0x2E00, // L
  0x6600, // O
  0x6C00, // S
  0x4E00, // T
  0xC600  // Z
};

struct Tetromino {
  int type, rotation, col, row;
};

inline Tetromino currentPiece;
inline Tetromino nextPiece;
inline int heldPieceType = -1;
inline bool hasHeldThisTurn = false;
inline int bag[7];
inline int bagIndex = 7;

// ===================== STATE =====================
inline bool onStartScreen = true;
inline bool gameOver = false;
inline bool gamePaused = false;
inline bool quitConfirm = false;
inline bool boardNeedsRedraw = true;
inline bool pauseScreenDrawn = false;
inline bool endScreenShown = false;
inline bool resumeCountdownActive = false;
inline int resumeCountdownVal = 0;
inline unsigned long resumeCountdownMs = 0;
inline bool resumeBoxDrawn = false;

inline bool isLocking = false;
inline unsigned long lockTimer = 0;
inline unsigned long lastFallMs = 0;
inline unsigned long lastSoftDropMs = 0;
inline unsigned long lastDebounceMs = 0;
inline unsigned long fallDelayMs = 680;
inline const unsigned long LOCK_DELAY_MS = 480;
inline const unsigned long DEBOUNCE_MS = 140;

// Smooth horizontal DAS/ARR
inline int horizHeldDir = 0;
inline unsigned long horizHoldStartMs = 0;
inline unsigned long horizLastRepMs = 0;

inline int score = 0;
inline unsigned long bestScore = 0;
inline int clearedLines = 0;
inline int level = 1;

// ===================== INPUT =====================
inline void scanButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].pressed = !digitalRead(buttons[i].pin);
}
inline bool tapped(buttonName b) { return buttons[b].pressed && !buttons[b].lastPressed; }
inline void updateButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].lastPressed = buttons[i].pressed;
}

// ===================== 7-BAG & GEOMETRY =====================
inline void loadBestScore() {
  unsigned long scores[HighScoreManager::MAX_SCORES];
  int cnt = HighScoreManager::loadScores("tetris", scores);
  bestScore = (cnt > 0) ? scores[0] : 0;
}

inline void fillBag() {
  for (int i = 0; i < 7; i++) bag[i] = i;
  for (int i = 6; i > 0; i--) {
    int j = random(0, i + 1);
    int t = bag[i]; bag[i] = bag[j]; bag[j] = t;
  }
  bagIndex = 0;
}

inline int nextBagPiece() {
  if (bagIndex >= 7) fillBag();
  return bag[bagIndex++];
}

inline bool pieceCell(int type, int rot, int x, int y) {
  int rx = x, ry = y;
  switch (rot & 3) {
    case 1: rx = y; ry = 3 - x; break;
    case 2: rx = 3 - x; ry = 3 - y; break;
    case 3: rx = 3 - y; ry = x; break;
  }
  return (PIECE_MASKS[type] & (0x8000 >> (ry * 4 + rx))) != 0;
}

inline bool pieceCollides(const Tetromino& p) {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (!pieceCell(p.type, p.rotation, x, y)) continue;
      int bc = p.col + x;
      int br = p.row + y;
      if (bc < 0 || bc >= BOARD_COLS || br >= BOARD_ROWS) return true;
      if (br >= 0 && board[br][bc] != EMPTY_CELL) return true;
    }
  }
  return false;
}

inline Tetromino getGhostPiece() {
  Tetromino g = currentPiece;
  while (!pieceCollides(g)) g.row++;
  g.row--;
  return g;
}

// ===================== DRAWING =====================
inline void drawCell(int col, int row, uint16_t color) {
  int x = BOARD_X + col * CELL_SIZE;
  int y = BOARD_Y + row * CELL_SIZE;
  if (color == EMPTY_CELL) {
    menuTft.fillRect(x, y, CELL_SIZE, CELL_SIZE, TFT_BLACK);
    menuTft.drawRect(x, y, CELL_SIZE, CELL_SIZE, 0x18E3);
  } else {
    menuTft.fillRect(x + 1, y + 1, CELL_SIZE - 2, CELL_SIZE - 2, color);
    menuTft.drawFastHLine(x + 1, y + 1, CELL_SIZE - 2, TFT_WHITE);
    menuTft.drawFastVLine(x + 1, y + 1, CELL_SIZE - 2, TFT_WHITE);
    menuTft.drawRect(x, y, CELL_SIZE, CELL_SIZE, TFT_BLACK);
  }
}

inline void drawPiece(const Tetromino& p, uint16_t color) {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (!pieceCell(p.type, p.rotation, x, y)) continue;
      int bc = p.col + x, br = p.row + y;
      if (br >= 0 && br < BOARD_ROWS && bc >= 0 && bc < BOARD_COLS) drawCell(bc, br, color);
    }
  }
}

inline void drawGhost(bool erase) {
  Tetromino g = getGhostPiece();
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (!pieceCell(g.type, g.rotation, x, y)) continue;
      int bc = g.col + x, br = g.row + y;
      if (br >= 0 && br < BOARD_ROWS && bc >= 0 && bc < BOARD_COLS) {
        if (erase) {
          drawCell(bc, br, board[br][bc]);
        } else if (board[br][bc] == EMPTY_CELL) {
          int px = BOARD_X + bc * CELL_SIZE;
          int py = BOARD_Y + br * CELL_SIZE;
          menuTft.drawRect(px + 1, py + 1, CELL_SIZE - 2, CELL_SIZE - 2, PIECE_COLORS[g.type]);
        }
      }
    }
  }
}

inline void drawBoardAll() {
  menuTft.drawRect(BOARD_X - 2, BOARD_Y - 2, BOARD_COLS * CELL_SIZE + 4, BOARD_ROWS * CELL_SIZE + 4, TFT_WHITE);
  for (int r = 0; r < BOARD_ROWS; r++) {
    for (int c = 0; c < BOARD_COLS; c++) {
      drawCell(c, r, board[r][c]);
    }
  }
}

inline void drawMiniPiece(int px, int py, int type) {
  menuTft.fillRect(px, py, 44, 44, 0x0841);
  menuTft.drawRect(px, py, 44, 44, TFT_DARKGREY);
  if (type < 0) return;
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (pieceCell(type, 0, x, y)) {
        menuTft.fillRect(px + 3 + x * 9, py + 3 + y * 9, 8, 8, PIECE_COLORS[type]);
      }
    }
  }
}

inline void drawSidePanel() {
  menuTft.fillRect(SIDE_X, 0, MAX_X - SIDE_X + 1, MAX_Y + 1, TFT_BLACK);
  menuTft.setTextSize(1);
  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);

  menuTft.setCursor(SIDE_X + 2, 12);
  menuTft.print("HOLD (A)");
  drawMiniPiece(SIDE_X + 2, 24, heldPieceType);

  menuTft.setCursor(SIDE_X + 2, 78);
  menuTft.print("NEXT");
  drawMiniPiece(SIDE_X + 2, 90, nextPiece.type);

  menuTft.setCursor(SIDE_X + 2, 148);
  menuTft.print("SCORE");
  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 160);
  menuTft.print(score);

  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 182);
  menuTft.print("BEST");
  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 194);
  menuTft.print(bestScore);

  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 216);
  menuTft.print("LINES");
  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 228);
  menuTft.print(clearedLines);

  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 250);
  menuTft.print("LEVEL");
  menuTft.setTextColor(TFT_GREEN, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 262);
  menuTft.print(level);

  menuTft.setTextColor(TFT_DARKGREY, TFT_BLACK);
  menuTft.setCursor(SIDE_X + 2, 290);
  menuTft.print("ST:Pause");
  menuTft.setCursor(SIDE_X + 2, 302);
  menuTft.print("B:Quit");
}

inline void drawStartScreen() {
  menuTft.fillScreen(TFT_BLACK);
  menuTft.drawRect(8, 8, MAX_X - 15, MAX_Y - 15, TFT_CYAN);

  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setTextSize(3);
  menuTft.setCursor(62, 36);
  menuTft.print("TETRIS");
  menuTft.drawFastHLine(24, 72, 192, TFT_DARKGREY);

  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setTextSize(1);
  menuTft.setCursor(28, 96);  menuTft.print("LEFT/RIGHT : Move");
  menuTft.setCursor(28, 116); menuTft.print("UP         : Rotate");
  menuTft.setCursor(28, 136); menuTft.print("DOWN       : Soft Drop");
  menuTft.setCursor(28, 156); menuTft.print("ENTER      : Hard Drop");
  menuTft.setCursor(28, 176); menuTft.print("A          : Hold Piece");
  menuTft.setCursor(28, 196); menuTft.print("START      : Pause");
  menuTft.setCursor(28, 216); menuTft.print("B          : Quit");

  menuTft.setTextColor(TFT_YELLOW, TFT_BLACK);
  menuTft.setTextSize(2);
  menuTft.setCursor(38, 260);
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
  int rank = HighScoreManager::saveScore("tetris", score);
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
  menuTft.setCursor(x + 36, y + 46);
  menuTft.print("SCORE: "); menuTft.print(score);
  menuTft.setTextColor(TFT_WHITE, TFT_BLACK);
  menuTft.setCursor(x + 36, y + 64);
  menuTft.print("BEST:  "); menuTft.print(bestScore);
  if (rank > 0 && rank <= HighScoreManager::MAX_SCORES) {
    menuTft.setTextColor(TFT_GREEN, TFT_BLACK);
    menuTft.setCursor(x + 36, y + 82);
    menuTft.print("RANK:  #"); menuTft.print(rank);
  }
  menuTft.setTextColor(TFT_CYAN, TFT_BLACK);
  menuTft.setCursor(x + 34, y + 106);
  menuTft.print("START: Play Again");
}

// ===================== GAME LOGIC =====================
inline void spawnPiece() {
  currentPiece = nextPiece;
  currentPiece.col = 3;
  currentPiece.row = -1;
  currentPiece.rotation = 0;

  nextPiece.type = nextBagPiece();
  nextPiece.rotation = 0;
  isLocking = false;
  hasHeldThisTurn = false;

  drawSidePanel();
  if (pieceCollides(currentPiece)) {
    gameOver = true;
    SoundManager::play(SoundManager::SOUND_GAME_OVER);
  } else {
    drawGhost(false);
    drawPiece(currentPiece, PIECE_COLORS[currentPiece.type]);
  }
}

inline void resetGame() {
  gameOver = false;
  gamePaused = false;
  quitConfirm = false;
  resumeCountdownActive = false;
  pauseScreenDrawn = false;
  endScreenShown = false;
  boardNeedsRedraw = true;
  score = 0;
  clearedLines = 0;
  level = 1;
  fallDelayMs = 680;
  bagIndex = 7;
  heldPieceType = -1;
  hasHeldThisTurn = false;
  isLocking = false;
  horizHeldDir = 0;
  for (int r = 0; r < BOARD_ROWS; r++)
    for (int c = 0; c < BOARD_COLS; c++)
      board[r][c] = EMPTY_CELL;

  loadBestScore();
  nextPiece.type = nextBagPiece();
  nextPiece.rotation = 0;

  menuTft.fillScreen(TFT_BLACK);
  drawBoardAll();
  spawnPiece();
  boardNeedsRedraw = false;
  lastFallMs = millis();
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline bool movePiece(int dc, int dr, int drot) {
  Tetromino m = currentPiece;
  m.col += dc;
  m.row += dr;
  m.rotation = (m.rotation + drot + 4) % 4;

  bool col = pieceCollides(m);
  if (col && drot != 0) {
    const int kicks[4][2] = { {1,0}, {-1,0}, {2,0}, {-2,0} };
    for (int k = 0; k < 4; k++) {
      Tetromino km = m;
      km.col += kicks[k][0];
      km.row += kicks[k][1];
      if (!pieceCollides(km)) { m = km; col = false; break; }
    }
  }
  if (col) return false;

  drawGhost(true);
  drawPiece(currentPiece, EMPTY_CELL);
  currentPiece = m;

  Tetromino test = currentPiece;
  test.row++;
  if (!pieceCollides(test)) isLocking = false;
  else if (isLocking) lockTimer = millis();

  drawGhost(false);
  drawPiece(currentPiece, PIECE_COLORS[currentPiece.type]);
  return true;
}

inline void lockAndClear() {
  for (int y = 0; y < 4; y++) {
    for (int x = 0; x < 4; x++) {
      if (!pieceCell(currentPiece.type, currentPiece.rotation, x, y)) continue;
      int bc = currentPiece.col + x, br = currentPiece.row + y;
      if (br >= 0 && br < BOARD_ROWS && bc >= 0 && bc < BOARD_COLS) {
        board[br][bc] = PIECE_COLORS[currentPiece.type];
      }
    }
  }

  int lines = 0;
  for (int r = BOARD_ROWS - 1; r >= 0; r--) {
    bool full = true;
    for (int c = 0; c < BOARD_COLS; c++) if (board[r][c] == EMPTY_CELL) { full = false; break; }
    if (full) {
      lines++;
      for (int mr = r; mr > 0; mr--)
        for (int c = 0; c < BOARD_COLS; c++) board[mr][c] = board[mr - 1][c];
      for (int c = 0; c < BOARD_COLS; c++) board[0][c] = EMPTY_CELL;
      r++;
    }
  }

  if (lines > 0) {
    const int pts[5] = { 0, 100, 300, 500, 800 };
    score += pts[min(lines, 4)] * level;
    if ((unsigned long)score > bestScore) bestScore = score;
    clearedLines += lines;
    level = 1 + clearedLines / 10;
    fallDelayMs = max(90UL, 680UL - (unsigned long)(level - 1) * 55UL);
    SoundManager::play(lines == 4 ? SoundManager::SOUND_POWERUP : SoundManager::SOUND_COIN);
    drawBoardAll();
  } else {
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
  }

  spawnPiece();
}

inline void holdPiece() {
  if (hasHeldThisTurn) return;
  drawGhost(true);
  drawPiece(currentPiece, EMPTY_CELL);
  if (heldPieceType == -1) {
    heldPieceType = currentPiece.type;
    spawnPiece();
    hasHeldThisTurn = true;
  } else {
    int tmp = currentPiece.type;
    currentPiece.type = heldPieceType;
    heldPieceType = tmp;
    currentPiece.col = 3;
    currentPiece.row = -1;
    currentPiece.rotation = 0;
    isLocking = false;
    hasHeldThisTurn = true;
    drawSidePanel();
    if (pieceCollides(currentPiece)) {
      gameOver = true;
      SoundManager::play(SoundManager::SOUND_GAME_OVER);
    } else {
      drawGhost(false);
      drawPiece(currentPiece, PIECE_COLORS[currentPiece.type]);
    }
  }
  SoundManager::play(SoundManager::SOUND_MENU_SELECT);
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
  boardNeedsRedraw = true;
  pauseScreenDrawn = false;
  endScreenShown = false;
  resumeCountdownActive = false;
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
      boardNeedsRedraw = true;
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
    if (boardNeedsRedraw) { drawStartScreen(); boardNeedsRedraw = false; }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onStartScreen = false;
      resetGame();
    }
    updateButtons();
    delay(10);
    return;
  }

  if (gameOver) {
    if (!endScreenShown) { displayGameOver(); endScreenShown = true; }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      resetGame();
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
        boardNeedsRedraw = true;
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

  if (boardNeedsRedraw) {
    menuTft.fillScreen(TFT_BLACK);
    drawBoardAll();
    drawSidePanel();
    drawGhost(false);
    drawPiece(currentPiece, PIECE_COLORS[currentPiece.type]);
    boardNeedsRedraw = false;
  }

  // Horizontal movement with DAS/ARR
  int hDir = buttons[Left].pressed ? -1 : (buttons[Right].pressed ? 1 : 0);
  if (hDir != 0) {
    if (hDir != horizHeldDir) {
      horizHeldDir = hDir;
      horizHoldStartMs = now;
      horizLastRepMs = now;
      if (movePiece(hDir, 0, 0)) SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else if (now - horizHoldStartMs >= 180 && now - horizLastRepMs >= 65) {
      horizLastRepMs = now;
      movePiece(hDir, 0, 0);
    }
  } else {
    horizHeldDir = 0;
  }

  if (tapped(Up)) {
    if (movePiece(0, 0, 1)) SoundManager::play(SoundManager::SOUND_MENU_MOVE);
  }
  if (tapped(A)) {
    holdPiece();
  }
  if (tapped(Enter)) {
    int dropped = 0;
    while (movePiece(0, 1, 0)) dropped++;
    score += dropped * 2;
    if ((unsigned long)score > bestScore) bestScore = score;
    isLocking = false;
    lockAndClear();
    lastFallMs = now;
  }
  if (buttons[Down].pressed && now - lastSoftDropMs >= 55) {
    lastSoftDropMs = now;
    if (movePiece(0, 1, 0)) {
      score++;
      if ((unsigned long)score > bestScore) bestScore = score;
      lastFallMs = now;
    }
  }

  // Gravity & lock delay
  if (!gameOver) {
    Tetromino test = currentPiece;
    test.row++;
    if (pieceCollides(test)) {
      if (!isLocking) { isLocking = true; lockTimer = now; }
      else if (now - lockTimer >= LOCK_DELAY_MS) {
        isLocking = false;
        lockAndClear();
        lastFallMs = now;
      }
    } else if (now - lastFallMs >= fallDelayMs) {
      lastFallMs = now;
      movePiece(0, 1, 0);
    }
  }

  updateButtons();
  delay(8);
}

} // namespace TetrisGame
