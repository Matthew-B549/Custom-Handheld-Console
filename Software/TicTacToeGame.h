#pragma once
#include <Arduino.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace TicTacToeGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;

enum Cell { EMPTY = 0, SYM_X = 1, SYM_O = 2 };
inline Cell board[3][3];

// Settings
inline int selectedRow = 0;
inline int settingMode = 0;   // 0=Vs CPU, 1=Local 2P
inline int settingSym = 0;    // 0=X, 1=O
inline int settingDiff = 1;   // 0=Easy, 1=Smart (Minimax)

inline Cell humanSym = SYM_X;
inline Cell cpuSym = SYM_O;
inline bool twoPlayer = false;
inline bool p1Turn = true;

inline int curRow = 1, curCol = 1;
inline bool onMenu = true;
inline bool gameOver = false;
inline bool quitConfirm = false;
inline bool cpuThinking = false;
inline unsigned long cpuThinkUntil = 0;

inline int winLine[4] = { -1, -1, -1, -1 }; // r0,c0,r1,c1
inline Cell winner = EMPTY;

inline int wins = 0, losses = 0, ties = 0;
inline int winStreak = 0;

inline unsigned long lastDebounceMs = 0;
inline unsigned long lastFrameMs = 0;
inline const unsigned long DEBOUNCE_MS = 140;
inline const unsigned long FRAME_MS = 33;

// ===================== INPUT =====================
inline void scanButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].pressed = !digitalRead(buttons[i].pin);
}
inline bool tapped(buttonName b) { return buttons[b].pressed && !buttons[b].lastPressed; }
inline void updateButtons() {
  for (int i = 0; i < buttonCount; i++) buttons[i].lastPressed = buttons[i].pressed;
}

// ===================== LOGIC & MINIMAX AI =====================
inline Cell checkWinner(int* outLine = nullptr) {
  for (int i = 0; i < 3; i++) {
    if (board[i][0] != EMPTY && board[i][0] == board[i][1] && board[i][1] == board[i][2]) {
      if (outLine) { outLine[0] = i; outLine[1] = 0; outLine[2] = i; outLine[3] = 2; }
      return board[i][0];
    }
    if (board[0][i] != EMPTY && board[0][i] == board[1][i] && board[1][i] == board[2][i]) {
      if (outLine) { outLine[0] = 0; outLine[1] = i; outLine[2] = 2; outLine[3] = i; }
      return board[0][i];
    }
  }
  if (board[0][0] != EMPTY && board[0][0] == board[1][1] && board[1][1] == board[2][2]) {
    if (outLine) { outLine[0] = 0; outLine[1] = 0; outLine[2] = 2; outLine[3] = 2; }
    return board[0][0];
  }
  if (board[0][2] != EMPTY && board[0][2] == board[1][1] && board[1][1] == board[2][0]) {
    if (outLine) { outLine[0] = 0; outLine[1] = 2; outLine[2] = 2; outLine[3] = 0; }
    return board[0][2];
  }
  return EMPTY;
}

inline bool isBoardFull() {
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++)
      if (board[r][c] == EMPTY) return false;
  return true;
}

inline int minimax(bool isMax, int depth) {
  Cell w = checkWinner();
  if (w == cpuSym) return 10 - depth;
  if (w == humanSym) return depth - 10;
  if (isBoardFull()) return 0;

  int best = isMax ? -100 : 100;
  for (int r = 0; r < 3; r++) {
    for (int c = 0; c < 3; c++) {
      if (board[r][c] == EMPTY) {
        board[r][c] = isMax ? cpuSym : humanSym;
        int val = minimax(!isMax, depth + 1);
        board[r][c] = EMPTY;
        if (isMax) { if (val > best) best = val; }
        else       { if (val < best) best = val; }
      }
    }
  }
  return best;
}

inline void doCpuMove() {
  int emptyR[9], emptyC[9], ec = 0;
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++)
      if (board[r][c] == EMPTY) { emptyR[ec] = r; emptyC[ec] = c; ec++; }
  if (ec == 0) return;

  int pickR = emptyR[0], pickC = emptyC[0];
  if (settingDiff == 0) {
    int k = random(0, ec);
    pickR = emptyR[k]; pickC = emptyC[k];
  } else {
    int bestVal = -100;
    for (int i = 0; i < ec; i++) {
      board[emptyR[i]][emptyC[i]] = cpuSym;
      int val = minimax(false, 0);
      board[emptyR[i]][emptyC[i]] = EMPTY;
      if (val > bestVal) {
        bestVal = val;
        pickR = emptyR[i]; pickC = emptyC[i];
      }
    }
  }
  board[pickR][pickC] = cpuSym;
  SoundManager::play(SoundManager::SOUND_MENU_SELECT);
}

inline void evaluateState() {
  winner = checkWinner(winLine);
  if (winner != EMPTY || isBoardFull()) {
    gameOver = true;
    if (winner == EMPTY) {
      ties++;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if (!twoPlayer) {
      if (winner == humanSym) {
        wins++;
        winStreak++;
        HighScoreManager::saveScore("tictactoe", winStreak * 100);
        SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
      } else {
        losses++;
        winStreak = 0;
        SoundManager::play(SoundManager::SOUND_GAME_OVER);
      }
    } else {
      if (winner == humanSym) wins++;
      else losses++;
      SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
    }
  }
}

inline void startMatch() {
  twoPlayer = (settingMode == 1);
  humanSym = (settingSym == 0) ? SYM_X : SYM_O;
  cpuSym   = (settingSym == 0) ? SYM_O : SYM_X;
  for (int r = 0; r < 3; r++)
    for (int c = 0; c < 3; c++)
      board[r][c] = EMPTY;
  curRow = 1; curCol = 1;
  p1Turn = true;
  gameOver = false;
  cpuThinking = false;
  winner = EMPTY;
  winLine[0] = -1;
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

// ===================== RENDERING =====================
inline void drawSymbol(int cx, int cy, Cell sym, bool ghost) {
  if (sym == SYM_X) {
    uint16_t col = ghost ? 0x4A69 : TFT_CYAN;
    for (int d = -2; d <= 2; d++) {
      animSprite.drawLine(cx - 18 + d, cy - 18, cx + 18 + d, cy + 18, col);
      animSprite.drawLine(cx + 18 + d, cy - 18, cx - 18 + d, cy + 18, col);
    }
  } else if (sym == SYM_O) {
    uint16_t col = ghost ? 0x6200 : TFT_ORANGE;
    for (int r = 16; r <= 20; r++) {
      animSprite.drawCircle(cx, cy, r, col);
    }
  }
}

inline void drawMenu() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);

  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setTextSize(2);
  animSprite.setCursor(74, 22);
  animSprite.print("TIC-TAC-TOE");
  animSprite.drawFastHLine(24, 46, 272, TFT_DARKGREY);

  const char* labels[3] = { "MODE", "P1 SYMBOL", "CPU AI" };
  const char* optA[3]   = { "VS CPU", "X", "EASY" };
  const char* optB[3]   = { "2 PLAYER", "O", "SMART" };
  int vals[3] = { settingMode, settingSym, settingDiff };

  for (int i = 0; i < 3; i++) {
    int y = 66 + i * 36;
    bool sel = (i == selectedRow);
    animSprite.setTextSize(1);
    animSprite.setTextColor(sel ? TFT_YELLOW : TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(26, y + 6);
    animSprite.print(sel ? "> " : "  ");
    animSprite.print(labels[i]);

    animSprite.fillRoundRect(128, y, 76, 20, 3, vals[i] == 0 ? TFT_GREEN : 0x2104);
    animSprite.setTextColor(vals[i] == 0 ? TFT_BLACK : TFT_LIGHTGREY, vals[i] == 0 ? TFT_GREEN : 0x2104);
    animSprite.setCursor(142, y + 6);
    animSprite.print(optA[i]);

    animSprite.fillRoundRect(214, y, 76, 20, 3, vals[i] == 1 ? TFT_GREEN : 0x2104);
    animSprite.setTextColor(vals[i] == 1 ? TFT_BLACK : TFT_LIGHTGREY, vals[i] == 1 ? TFT_GREEN : 0x2104);
    animSprite.setCursor(226, y + 6);
    animSprite.print(optB[i]);
  }

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(32, 178);
  animSprite.print("UP/DN:Row  L/R:Toggle  B:Back");

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
  animSprite.setCursor(68, 200);
  animSprite.print("PRESS START");
  animSprite.pushSprite(0, 0);
}

inline void renderGame() {
  animSprite.fillSprite(TFT_BLACK);

  // Top HUD
  animSprite.fillRect(0, 0, SCREEN_W, 20, 0x0841);
  animSprite.drawFastHLine(0, 20, SCREEN_W, TFT_DARKGREY);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_CYAN, 0x0841);
  animSprite.setCursor(8, 6);
  if (twoPlayer) {
    animSprite.print("P1:"); animSprite.print(wins);
    animSprite.print(" P2:"); animSprite.print(losses);
    animSprite.print(" T:"); animSprite.print(ties);
  } else {
    animSprite.print("W:"); animSprite.print(wins);
    animSprite.print(" L:"); animSprite.print(losses);
    animSprite.print(" T:"); animSprite.print(ties);
  }

  animSprite.setTextColor(TFT_YELLOW, 0x0841);
  animSprite.setCursor(176, 6);
  if (gameOver) {
    if (winner == EMPTY) animSprite.print("IT'S A TIE!");
    else if (twoPlayer) animSprite.print(winner == humanSym ? "P1 WINS!" : "P2 WINS!");
    else animSprite.print(winner == humanSym ? "YOU WIN!" : "CPU WINS!");
  } else if (cpuThinking) {
    animSprite.print("CPU THINKING...");
  } else if (twoPlayer) {
    animSprite.print(p1Turn ? "P1 TURN" : "P2 TURN");
  } else {
    animSprite.print("YOUR TURN");
  }

  // 3x3 Grid centered: cells are 64x64 at x=64..256, y=30..222
  const int gx = 64, gy = 30, cs = 64;
  animSprite.fillRect(gx + cs - 1, gy, 3, cs * 3, TFT_WHITE);
  animSprite.fillRect(gx + cs * 2 - 1, gy, 3, cs * 3, TFT_WHITE);
  animSprite.fillRect(gx, gy + cs - 1, cs * 3, 3, TFT_WHITE);
  animSprite.fillRect(gx, gy + cs * 2 - 1, cs * 3, 3, TFT_WHITE);

  for (int r = 0; r < 3; r++) {
    for (int c = 0; c < 3; c++) {
      int cx = gx + c * cs + cs / 2;
      int cy = gy + r * cs + cs / 2;
      if (board[r][c] != EMPTY) {
        drawSymbol(cx, cy, board[r][c], false);
      } else if (!gameOver && !cpuThinking && r == curRow && c == curCol) {
        Cell turnSym = twoPlayer ? (p1Turn ? humanSym : cpuSym) : humanSym;
        drawSymbol(cx, cy, turnSym, true);
      }
    }
  }

  // Cursor highlight
  if (!gameOver && !cpuThinking) {
    int cx = gx + curCol * cs + 3;
    int cy = gy + curRow * cs + 3;
    animSprite.drawRect(cx, cy, cs - 6, cs - 6, TFT_YELLOW);
    animSprite.drawRect(cx + 1, cy + 1, cs - 8, cs - 8, TFT_YELLOW);
  }

  // Winning strike-through line
  if (gameOver && winLine[0] >= 0) {
    int x0 = gx + winLine[1] * cs + cs / 2;
    int y0 = gy + winLine[0] * cs + cs / 2;
    int x1 = gx + winLine[3] * cs + cs / 2;
    int y1 = gy + winLine[2] * cs + cs / 2;
    for (int d = -2; d <= 2; d++) {
      animSprite.drawLine(x0 + d, y0, x1 + d, y1, TFT_GREEN);
      animSprite.drawLine(x0, y0 + d, x1, y1 + d, TFT_GREEN);
    }
  }

  // Bottom bar
  animSprite.fillRect(0, 226, SCREEN_W, 14, TFT_BLACK);
  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(gameOver ? 48 : 34, 229);
  if (gameOver) animSprite.print("START/ENT: Play Again   B: Quit");
  else          animSprite.print("D-PAD: Move  ENT/A: Place  B: Quit");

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
  cpuThinking = false;
  wins = 0; losses = 0; ties = 0; winStreak = 0;
  lastDebounceMs = millis();
  lastFrameMs = millis();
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
    if (tapped(Up) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      selectedRow = (selectedRow + 2) % 3;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if (tapped(Down) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      selectedRow = (selectedRow + 1) % 3;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if ((tapped(Left) || tapped(Right)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (selectedRow == 0) settingMode = 1 - settingMode;
      else if (selectedRow == 1) settingSym = 1 - settingSym;
      else settingDiff = 1 - settingDiff;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      onMenu = false;
      startMatch();
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; drawMenu(); }
    updateButtons();
    delay(8);
    return;
  }

  if (gameOver) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      startMatch();
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderGame(); }
    updateButtons();
    delay(8);
    return;
  }

  if (cpuThinking) {
    if (now >= cpuThinkUntil) {
      cpuThinking = false;
      doCpuMove();
      evaluateState();
    }
  } else {
    if (tapped(Up) && curRow > 0 && now - lastDebounceMs > 110)    { lastDebounceMs = now; curRow--; SoundManager::play(SoundManager::SOUND_SCORE_TALLY); }
    if (tapped(Down) && curRow < 2 && now - lastDebounceMs > 110)  { lastDebounceMs = now; curRow++; SoundManager::play(SoundManager::SOUND_SCORE_TALLY); }
    if (tapped(Left) && curCol > 0 && now - lastDebounceMs > 110)  { lastDebounceMs = now; curCol--; SoundManager::play(SoundManager::SOUND_SCORE_TALLY); }
    if (tapped(Right) && curCol < 2 && now - lastDebounceMs > 110) { lastDebounceMs = now; curCol++; SoundManager::play(SoundManager::SOUND_SCORE_TALLY); }

    if ((tapped(Enter) || tapped(A)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (board[curRow][curCol] == EMPTY) {
        Cell sym = twoPlayer ? (p1Turn ? humanSym : cpuSym) : humanSym;
        board[curRow][curCol] = sym;
        SoundManager::play(SoundManager::SOUND_MENU_SELECT);
        evaluateState();
        if (!gameOver) {
          if (twoPlayer) p1Turn = !p1Turn;
          else { cpuThinking = true; cpuThinkUntil = now + 380; }
        }
      } else {
        SoundManager::play(SoundManager::SOUND_ERROR);
      }
    }
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    renderGame();
  }

  updateButtons();
  delay(8);
}

} // namespace TicTacToeGame
