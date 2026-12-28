#pragma once
#include <Arduino.h>
#include <string.h>
#include "ButtonDefinitions.h"
#include "HighScoreManager.h"
#include "SoundManager.h"

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

namespace BlackjackGame {

inline bool launcherExit = false;
inline bool shouldExitToLauncher() { return launcherExit; }

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;
inline const uint16_t COL_FELT = 0x0324;
inline const uint16_t COL_BAR  = 0x01C2;

// ===================== DECK & HANDS =====================
inline const int MAX_HAND = 11;
inline int deck[52];
inline int deckPos = 0;
inline int playerHand[MAX_HAND];
inline int dealerHand[MAX_HAND];
inline int playerCount = 0;
inline int dealerCount = 0;
inline bool dealerHoleHidden = true;

enum Phase { PHASE_MENU, PHASE_BETTING, PHASE_PLAYING, PHASE_RESULT, PHASE_GAMEOVER };
inline Phase phase = PHASE_MENU;

inline int bankroll = 1000;
inline int peakBankroll = 1000;
inline int currentBet = 100;
inline unsigned long bestBankroll = 0;
inline int savedRank = 0;

inline char resultText[28] = "";
inline uint16_t resultColor = TFT_WHITE;

inline bool quitConfirm = false;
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

// ===================== CARD LOGIC =====================
inline void loadBestScore() {
  unsigned long scores[HighScoreManager::MAX_SCORES];
  int cnt = HighScoreManager::loadScores("blackjack", scores);
  bestBankroll = (cnt > 0) ? scores[0] : 0;
}

inline int cardRank(int c) { return c % 13; }
inline int cardSuit(int c) { return (c / 13) % 4; } // 0=H, 1=D, 2=C, 3=S

inline int cardValue(int c) {
  int r = cardRank(c);
  if (r == 0) return 11;
  if (r >= 9) return 10;
  return r + 1;
}

inline const char* rankStr(int c) {
  static const char* names[13] = { "A","2","3","4","5","6","7","8","9","10","J","Q","K" };
  return names[cardRank(c)];
}

inline void shuffleDeck() {
  for (int i = 0; i < 52; i++) deck[i] = i;
  for (int i = 51; i > 0; i--) {
    int j = random(0, i + 1);
    int t = deck[i]; deck[i] = deck[j]; deck[j] = t;
  }
  deckPos = 0;
}

inline int drawCard() {
  if (deckPos >= 44) shuffleDeck(); // Reshuffle near end of shoe
  return deck[deckPos++];
}

inline int handScore(const int hand[], int count) {
  int sc = 0, aces = 0;
  for (int i = 0; i < count; i++) {
    sc += cardValue(hand[i]);
    if (cardRank(hand[i]) == 0) aces++;
  }
  while (sc > 21 && aces > 0) { sc -= 10; aces--; }
  return sc;
}

inline void dealTo(int hand[], int& count) {
  if (count < MAX_HAND) {
    hand[count++] = drawCard();
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
  }
}

inline void updatePeak() {
  if (bankroll > peakBankroll) peakBankroll = bankroll;
  if ((unsigned long)peakBankroll > bestBankroll) bestBankroll = peakBankroll;
}

inline void resetSession() {
  bankroll = 1000;
  peakBankroll = 1000;
  currentBet = 100;
  savedRank = 0;
  quitConfirm = false;
  shuffleDeck();
  loadBestScore();
  phase = PHASE_BETTING;
  SoundManager::play(SoundManager::SOUND_GAME_START);
}

inline void dealNewRound() {
  if (currentBet > bankroll) currentBet = bankroll;
  if (currentBet < 25) currentBet = min(25, bankroll);
  playerCount = 0;
  dealerCount = 0;
  dealerHoleHidden = true;
  resultText[0] = '\0';

  dealTo(playerHand, playerCount);
  dealTo(dealerHand, dealerCount);
  dealTo(playerHand, playerCount);
  dealTo(dealerHand, dealerCount);

  int ps = handScore(playerHand, playerCount);
  if (ps == 21) {
    dealerHoleHidden = false;
    int ds = handScore(dealerHand, dealerCount);
    if (ds == 21) {
      strcpy(resultText, "PUSH (BOTH 21)");
      resultColor = TFT_WHITE;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else {
      strcpy(resultText, "BLACKJACK! (+1.5x)");
      resultColor = TFT_YELLOW;
      bankroll += (currentBet * 3) / 2;
      updatePeak();
      SoundManager::play(SoundManager::SOUND_POWERUP);
    }
    phase = PHASE_RESULT;
  } else {
    phase = PHASE_PLAYING;
  }
}

inline void finishDealer() {
  dealerHoleHidden = false;
  int ps = handScore(playerHand, playerCount);
  if (ps > 21) {
    strcpy(resultText, "BUST! DEALER WINS");
    resultColor = TFT_RED;
    bankroll -= currentBet;
    SoundManager::play(SoundManager::SOUND_PLAYER_HURT);
  } else {
    while (handScore(dealerHand, dealerCount) < 17) {
      dealTo(dealerHand, dealerCount);
    }
    int ds = handScore(dealerHand, dealerCount);
    if (ds > 21) {
      strcpy(resultText, "DEALER BUSTS! YOU WIN");
      resultColor = TFT_GREEN;
      bankroll += currentBet;
      SoundManager::play(SoundManager::SOUND_COIN);
    } else if (ps > ds) {
      strcpy(resultText, "YOU WIN!");
      resultColor = TFT_GREEN;
      bankroll += currentBet;
      SoundManager::play(SoundManager::SOUND_COIN);
    } else if (ps < ds) {
      strcpy(resultText, "DEALER WINS");
      resultColor = TFT_RED;
      bankroll -= currentBet;
      SoundManager::play(SoundManager::SOUND_PLAYER_DEATH);
    } else {
      strcpy(resultText, "PUSH (TIE)");
      resultColor = TFT_WHITE;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    }
  }
  updatePeak();
  if (bankroll <= 0) {
    bankroll = 0;
    savedRank = HighScoreManager::saveScore("blackjack", peakBankroll);
    loadBestScore();
    phase = PHASE_GAMEOVER;
    SoundManager::play(SoundManager::SOUND_GAME_OVER);
  } else {
    phase = PHASE_RESULT;
  }
}

// ===================== DRAWING =====================
inline void drawSuitIcon(int cx, int cy, int suit, uint16_t col) {
  if (suit == 0) { // Heart
    animSprite.fillCircle(cx - 2, cy - 1, 2, col);
    animSprite.fillCircle(cx + 2, cy - 1, 2, col);
    animSprite.fillTriangle(cx - 4, cy, cx + 4, cy, cx, cy + 5, col);
  } else if (suit == 1) { // Diamond
    animSprite.fillTriangle(cx, cy - 4, cx - 4, cy, cx + 4, cy, col);
    animSprite.fillTriangle(cx, cy + 4, cx - 4, cy, cx + 4, cy, col);
  } else if (suit == 2) { // Club
    animSprite.fillCircle(cx, cy - 2, 2, col);
    animSprite.fillCircle(cx - 2, cy + 1, 2, col);
    animSprite.fillCircle(cx + 2, cy + 1, 2, col);
    animSprite.fillRect(cx - 1, cy + 2, 3, 3, col);
  } else { // Spade
    animSprite.fillTriangle(cx, cy - 4, cx - 4, cy + 1, cx + 4, cy + 1, col);
    animSprite.fillCircle(cx - 2, cy + 1, 2, col);
    animSprite.fillCircle(cx + 2, cy + 1, 2, col);
    animSprite.fillRect(cx - 1, cy + 2, 3, 3, col);
  }
}

inline void drawCard(int card, int x, int y, bool hidden) {
  int w = 36, h = 50;
  if (hidden) {
    animSprite.fillRoundRect(x, y, w, h, 4, TFT_NAVY);
    animSprite.drawRoundRect(x, y, w, h, 4, TFT_WHITE);
    animSprite.drawRoundRect(x + 3, y + 3, w - 6, h - 6, 2, TFT_CYAN);
    animSprite.drawLine(x + 5, y + 5, x + w - 6, y + h - 6, 0x39E7);
    animSprite.drawLine(x + w - 6, y + 5, x + 5, y + h - 6, 0x39E7);
    return;
  }
  animSprite.fillRoundRect(x, y, w, h, 4, TFT_WHITE);
  animSprite.drawRoundRect(x, y, w, h, 4, TFT_BLACK);
  int s = cardSuit(card);
  uint16_t col = (s < 2) ? TFT_RED : TFT_BLACK;
  animSprite.setTextSize(1);
  animSprite.setTextColor(col, TFT_WHITE);
  animSprite.setCursor(x + 4, y + 4);
  animSprite.print(rankStr(card));
  drawSuitIcon(x + w / 2, y + h / 2 + 2, s, col);
}

inline void renderScreen() {
  animSprite.fillSprite(COL_FELT);

  if (phase == PHASE_MENU) {
    animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_YELLOW);
    animSprite.setTextColor(TFT_YELLOW, COL_FELT);
    animSprite.setTextSize(3);
    animSprite.setCursor(76, 26);
    animSprite.print("BLACKJACK");

    drawCard(0, 118, 66, false);  // Ace of Hearts
    drawCard(51, 162, 66, false); // King of Spades

    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_WHITE, COL_FELT);
    animSprite.setCursor(46, 130);
    animSprite.print("UP/DOWN : Bet (or Double Down)");
    animSprite.setCursor(46, 146);
    animSprite.print("A       : Hit     ENTER : Stand");
    animSprite.setCursor(46, 162);
    animSprite.print("B       : Quit to Launcher");

    animSprite.setTextSize(2);
    animSprite.setTextColor(TFT_GREEN, COL_FELT);
    animSprite.setCursor(68, 194);
    animSprite.print("PRESS START");
    animSprite.pushSprite(0, 0);
    return;
  }

  // Top HUD bar
  animSprite.fillRect(0, 0, SCREEN_W, 22, COL_BAR);
  animSprite.drawFastHLine(0, 22, SCREEN_W, TFT_YELLOW);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_YELLOW, COL_BAR);
  animSprite.setCursor(8, 7);
  animSprite.print("CASH: $");
  animSprite.print(bankroll);

  animSprite.setTextColor(TFT_CYAN, COL_BAR);
  animSprite.setCursor(124, 7);
  animSprite.print("BET: $");
  animSprite.print(currentBet);

  animSprite.setTextColor(TFT_WHITE, COL_BAR);
  animSprite.setCursor(220, 7);
  animSprite.print("PEAK: $");
  animSprite.print(peakBankroll);

  if (phase == PHASE_BETTING) {
    animSprite.fillRect(46, 56, 228, 126, TFT_BLACK);
    animSprite.drawRect(44, 54, 232, 130, TFT_YELLOW);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(92, 68);
    animSprite.print("PLACE BET");

    animSprite.setTextSize(3);
    animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
    animSprite.setCursor(116, 102);
    animSprite.print("$");
    animSprite.print(currentBet);

    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(64, 142);
    animSprite.print("UP/DOWN: Adjust ($25 steps)");
    animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
    animSprite.setCursor(78, 160);
    animSprite.print("ENTER / START : Deal");
  } else {
    // Dealer area
    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_WHITE, COL_FELT);
    animSprite.setCursor(14, 28);
    animSprite.print("DEALER");
    if (!dealerHoleHidden) {
      animSprite.print(" (");
      animSprite.print(handScore(dealerHand, dealerCount));
      animSprite.print(")");
    }
    int dStep = (dealerCount > 6) ? 28 : 42;
    for (int i = 0; i < dealerCount; i++) {
      drawCard(dealerHand[i], 14 + i * dStep, 40, (i == 1 && dealerHoleHidden));
    }

    // Player area
    animSprite.setTextColor(TFT_WHITE, COL_FELT);
    animSprite.setCursor(14, 118);
    animSprite.print("PLAYER (");
    animSprite.print(handScore(playerHand, playerCount));
    animSprite.print(")");
    int pStep = (playerCount > 6) ? 28 : 42;
    for (int i = 0; i < playerCount; i++) {
      drawCard(playerHand[i], 14 + i * pStep, 130, false);
    }

    // Result banner or controls bar
    if (phase == PHASE_RESULT) {
      animSprite.fillRect(36, 94, 248, 20, TFT_BLACK);
      animSprite.drawRect(36, 94, 248, 20, resultColor);
      animSprite.setTextColor(resultColor, TFT_BLACK);
      animSprite.setCursor(68, 100);
      animSprite.print(resultText);

      animSprite.fillRect(0, 218, SCREEN_W, 22, COL_BAR);
      animSprite.setTextColor(TFT_YELLOW, COL_BAR);
      animSprite.setCursor(44, 225);
      animSprite.print("START/ENTER: Next Bet   B: Quit");
    } else if (phase == PHASE_PLAYING) {
      animSprite.fillRect(0, 218, SCREEN_W, 22, COL_BAR);
      animSprite.setTextColor(TFT_WHITE, COL_BAR);
      animSprite.setCursor(14, 225);
      if (playerCount == 2 && currentBet * 2 <= bankroll) {
        animSprite.print("A:Hit  ENT:Stand  UP:Double  B:Quit");
      } else {
        animSprite.print("A: Hit    ENTER: Stand    B: Quit");
      }
    }
  }

  if (phase == PHASE_GAMEOVER) {
    animSprite.fillRect(54, 52, 212, 136, TFT_BLACK);
    animSprite.drawRect(52, 50, 216, 140, TFT_RED);
    animSprite.setTextColor(TFT_RED, TFT_BLACK);
    animSprite.setTextSize(2);
    animSprite.setCursor(100, 62);
    animSprite.print("BANKRUPT!");
    animSprite.setTextSize(1);
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setCursor(80, 94);
    animSprite.print("PEAK CASH: $"); animSprite.print(peakBankroll);
    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(80, 112);
    animSprite.print("BEST EVER: $"); animSprite.print(bestBankroll);
    if (savedRank > 0 && savedRank <= HighScoreManager::MAX_SCORES) {
      animSprite.setTextColor(TFT_GREEN, TFT_BLACK);
      animSprite.setCursor(80, 130);
      animSprite.print("RANK: #"); animSprite.print(savedRank);
    }
    animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
    animSprite.setCursor(82, 160);
    animSprite.print("START: New Bankroll");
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
  phase = PHASE_MENU;
  quitConfirm = false;
  lastDebounceMs = millis();
  lastFrameMs = millis();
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
      if (peakBankroll > 1000) HighScoreManager::saveScore("blackjack", peakBankroll);
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      launcherExit = true;
      updateButtons();
      return;
    }
    if (now - lastFrameMs >= FRAME_MS) { lastFrameMs = now; renderScreen(); }
    updateButtons();
    delay(8);
    return;
  }

  if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
    lastDebounceMs = now;
    if (phase == PHASE_MENU) {
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
      launcherExit = true;
      updateButtons();
      return;
    }
    quitConfirm = true;
    SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    renderScreen();
    updateButtons();
    delay(8);
    return;
  }

  if (phase == PHASE_MENU) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      resetSession();
    }
  } else if (phase == PHASE_BETTING) {
    if (tapped(Up) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (currentBet + 25 <= bankroll) { currentBet += 25; SoundManager::play(SoundManager::SOUND_SCORE_TALLY); }
      else SoundManager::play(SoundManager::SOUND_ERROR);
    }
    if (tapped(Down) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (currentBet - 25 >= 25) { currentBet -= 25; SoundManager::play(SoundManager::SOUND_SCORE_TALLY); }
      else SoundManager::play(SoundManager::SOUND_ERROR);
    }
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      dealNewRound();
    }
  } else if (phase == PHASE_PLAYING) {
    if (tapped(A) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      dealTo(playerHand, playerCount);
      if (handScore(playerHand, playerCount) >= 21) finishDealer();
    } else if (tapped(Enter) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      finishDealer();
    } else if (tapped(Up) && playerCount == 2 && currentBet * 2 <= bankroll && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      currentBet *= 2;
      dealTo(playerHand, playerCount);
      finishDealer();
    }
  } else if (phase == PHASE_RESULT) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      if (currentBet > bankroll) currentBet = max(25, (bankroll / 25) * 25);
      if (currentBet > bankroll) currentBet = bankroll;
      phase = PHASE_BETTING;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
    }
  } else if (phase == PHASE_GAMEOVER) {
    if ((tapped(Start) || tapped(Enter)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      resetSession();
    }
  }

  if (now - lastFrameMs >= FRAME_MS) {
    lastFrameMs = now;
    renderScreen();
  }

  updateButtons();
  delay(8);
}

} // namespace BlackjackGame
