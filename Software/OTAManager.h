#pragma once
#include <Arduino.h>
#include <string.h>
#include "ButtonDefinitions.h"
#include "SoundManager.h"

#ifndef __ANDROID__
  #include <WiFi.h>
  #include <WiFiClientSecure.h>
  #include <HTTPClient.h>
  #include <Update.h>
  #include <Preferences.h>
#else
  #include <SD.h>
#endif

extern TFT_eSPI menuTft;
extern TFT_eSprite animSprite;

#ifdef __ANDROID__
namespace AndroidOTA {
  // Implemented in console_engine.cpp via JNI -> Android Connectivity/HttpURLConnection
  bool verifyWifi(const char* ssid, const char* pass, char* outInfo, int infoLen);
  bool checkGithubRelease(const char* owner, const char* repo,
                          char* outTag, int tagLen,
                          char* outAssetUrl, int urlLen,
                          char* outError, int errLen);
  bool triggerSelfUpdate(const char* assetUrl, char* outError, int errLen);
}
#endif

namespace OTAManager {

// ===================== CONFIG =====================
inline const char* FIRMWARE_VERSION = "1.0.0";
inline const char* GITHUB_OWNER     = "Matthew-B549";
inline const char* GITHUB_REPO      = "Custom-Handheld-Console";

inline const int SCREEN_W = 320;
inline const int SCREEN_H = 240;

inline bool exitFlag = false;
inline bool shouldExitToLauncher() { return exitFlag; }

// ===================== STATE MACHINE =====================
enum OTAState {
  STATE_MAIN_MENU,
  STATE_WIFI_SETTINGS,
  STATE_SCAN_LIST,
  STATE_KEYBOARD,
  STATE_VERIFY_WIFI,
  STATE_CHECKING_UPDATE,
  STATE_UPDATE_PROMPT,
  STATE_DOWNLOADING,
  STATE_MESSAGE,
  STATE_FORGET_CONFIRM
};

enum KeyTarget {
  KEY_NONE,
  KEY_SSID,
  KEY_PASS_NEW,
  KEY_PASS_REENTER
};

inline OTAState state = STATE_MAIN_MENU;
inline OTAState returnState = STATE_MAIN_MENU;
inline KeyTarget keyTarget = KEY_NONE;

// Saved & pending credentials
inline char savedSsid[33] = "";
inline char savedPass[65] = "";
inline char pendingSsid[33] = "";
inline char pendingPass[65] = "";
inline bool wifiVerifiedConnected = false;
inline char connectedIp[32] = "";
inline int connectedRssi = 0;

// Menus
inline int mainMenuIdx = 0;
inline int wifiMenuIdx = 0;

// WiFi scan results
inline const int MAX_SCAN = 8;
inline char scanSsids[MAX_SCAN][33];
inline int scanRssi[MAX_SCAN];
inline bool scanOpen[MAX_SCAN];
inline int scanCount = 0;
inline int scanIdx = 0;

// On-screen keyboard
inline char kbBuf[65] = "";
inline int kbLen = 0;
inline int kbMaxLen = 32;
inline int kbRow = 0;
inline int kbCol = 0;
inline int kbPage = 0; // 0=lower, 1=upper, 2=symbols
inline bool kbMaskPass = false;
inline bool kbIsPassword = false;

// Verification / Update status
inline unsigned long stateStartMs = 0;
inline unsigned long lastPollMs = 0;
inline unsigned long lastDebounceMs = 0;
inline unsigned long lastRenderMs = 0;
inline const unsigned long DEBOUNCE_MS = 140;
inline bool dirty = true;
inline int animTick = 0;

// Update info
inline char latestTag[24] = "";
inline char downloadUrl[256] = "";
inline int downloadPct = 0;
inline bool afterVerifyCheckUpdate = false;

// Message modal
inline char msgTitle[32] = "";
inline char msgLine1[48] = "";
inline char msgLine2[48] = "";
inline uint16_t msgColor = TFT_CYAN;
inline OTAState msgNextState = STATE_MAIN_MENU;

// ===================== KEYBOARD LAYOUTS =====================
// 3 character rows (10 cols each) + 1 action row (5 buttons)
inline const char* KB_LOWER[3] = { "1234567890", "qwertyuiop", "asdfghjkl-" };
inline const char* KB_LOWER_4  = "zxcvbnm_.@";
inline const char* KB_UPPER[3] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL_" };
inline const char* KB_UPPER_4  = "ZXCVBNM!#$";
inline const char* KB_SYM[3]   = { "!@#$%^&*()", "~`-_=+[]{}", ";:'\",.<>/?" };
inline const char* KB_SYM_4    = "\\|01234567";

// ===================== INPUT HELPERS =====================
// Note: menu.ino calls readLauncherButtons() before loopOTA() and updateLauncherButtons() after.
inline bool tapped(buttonName b) {
  return buttons[b].pressed && !buttons[b].lastPressed;
}

// ===================== VERSION COMPARISON =====================
inline void parseSemver(const char* s, int& maj, int& minV, int& pat) {
  maj = 0; minV = 0; pat = 0;
  if (!s) return;
  if (*s == 'v' || *s == 'V') s++;
  int* out[3] = { &maj, &minV, &pat };
  int part = 0;
  while (*s && part < 3) {
    if (*s >= '0' && *s <= '9') {
      *out[part] = (*out[part]) * 10 + (*s - '0');
    } else if (*s == '.') {
      part++;
    } else {
      break;
    }
    s++;
  }
}

inline bool isNewerVersion(const char* remoteTag, const char* currentVer) {
  int r1, r2, r3, c1, c2, c3;
  parseSemver(remoteTag, r1, r2, r3);
  parseSemver(currentVer, c1, c2, c3);
  if (r1 != c1) return r1 > c1;
  if (r2 != c2) return r2 > c2;
  return r3 > c3;
}

// ===================== CREDENTIAL STORAGE =====================
inline void loadCredentials() {
  savedSsid[0] = '\0';
  savedPass[0] = '\0';
#ifndef __ANDROID__
  Preferences prefs;
  if (prefs.begin("ota_wifi", true)) {
    String s = prefs.getString("ssid", "");
    String p = prefs.getString("pass", "");
    strncpy(savedSsid, s.c_str(), sizeof(savedSsid) - 1);
    savedSsid[sizeof(savedSsid) - 1] = '\0';
    strncpy(savedPass, p.c_str(), sizeof(savedPass) - 1);
    savedPass[sizeof(savedPass) - 1] = '\0';
    prefs.end();
  }
#else
  if (SD.exists("/ota_wifi.cfg")) {
    File f = SD.open("/ota_wifi.cfg", FILE_READ);
    if (f) {
      String s = f.readStringUntil('\n'); s.trim();
      String p = f.readStringUntil('\n'); p.trim();
      strncpy(savedSsid, s.c_str(), sizeof(savedSsid) - 1);
      savedSsid[sizeof(savedSsid) - 1] = '\0';
      strncpy(savedPass, p.c_str(), sizeof(savedPass) - 1);
      savedPass[sizeof(savedPass) - 1] = '\0';
      f.close();
    }
  }
#endif
}

inline void saveCredentials(const char* ssid, const char* pass) {
  strncpy(savedSsid, ssid, sizeof(savedSsid) - 1);
  savedSsid[sizeof(savedSsid) - 1] = '\0';
  strncpy(savedPass, pass, sizeof(savedPass) - 1);
  savedPass[sizeof(savedPass) - 1] = '\0';
#ifndef __ANDROID__
  Preferences prefs;
  if (prefs.begin("ota_wifi", false)) {
    prefs.putString("ssid", savedSsid);
    prefs.putString("pass", savedPass);
    prefs.end();
  }
#else
  File f = SD.open("/ota_wifi.cfg", FILE_WRITE);
  if (f && f.fp) {
    std::fprintf(f.fp, "%s\n%s\n", savedSsid, savedPass);
    f.close();
  }
#endif
}

inline void forgetCredentials() {
  savedSsid[0] = '\0';
  savedPass[0] = '\0';
  wifiVerifiedConnected = false;
  connectedIp[0] = '\0';
#ifndef __ANDROID__
  WiFi.disconnect(true, true);
  Preferences prefs;
  if (prefs.begin("ota_wifi", false)) {
    prefs.clear();
    prefs.end();
  }
#else
  SD.remove("/ota_wifi.cfg");
#endif
}

// ===================== HELPERS =====================
inline void showMessage(const char* title, const char* l1, const char* l2, uint16_t color, OTAState nextSt) {
  strncpy(msgTitle, title, sizeof(msgTitle) - 1); msgTitle[sizeof(msgTitle) - 1] = '\0';
  strncpy(msgLine1, l1, sizeof(msgLine1) - 1);    msgLine1[sizeof(msgLine1) - 1] = '\0';
  strncpy(msgLine2, l2, sizeof(msgLine2) - 1);    msgLine2[sizeof(msgLine2) - 1] = '\0';
  msgColor = color;
  msgNextState = nextSt;
  state = STATE_MESSAGE;
  dirty = true;
}

inline void openKeyboard(KeyTarget target, const char* initialText, int maxLen, bool isPass, OTAState cancelReturn) {
  keyTarget = target;
  returnState = cancelReturn;
  kbMaxLen = min(maxLen, 64);
  kbIsPassword = isPass;
  kbMaskPass = false;
  kbPage = 0;
  kbRow = 1;
  kbCol = 0;
  if (initialText) {
    strncpy(kbBuf, initialText, kbMaxLen);
    kbBuf[kbMaxLen] = '\0';
  } else {
    kbBuf[0] = '\0';
  }
  kbLen = (int)strlen(kbBuf);
  state = STATE_KEYBOARD;
  dirty = true;
}

inline void startWifiVerification(const char* ssid, const char* pass, bool checkUpdateAfter) {
  strncpy(pendingSsid, ssid, sizeof(pendingSsid) - 1); pendingSsid[sizeof(pendingSsid) - 1] = '\0';
  strncpy(pendingPass, pass, sizeof(pendingPass) - 1); pendingPass[sizeof(pendingPass) - 1] = '\0';
  afterVerifyCheckUpdate = checkUpdateAfter;
  state = STATE_VERIFY_WIFI;
  stateStartMs = millis();
  lastPollMs = 0;
  dirty = true;

#ifndef __ANDROID__
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(true);
  delay(50);
  WiFi.begin(pendingSsid, pendingPass);
#endif
}

inline void startWifiScan() {
  scanCount = 0;
  scanIdx = 0;
#ifndef __ANDROID__
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);
  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setTextSize(2);
  animSprite.setCursor(52, 104);
  animSprite.print("SCANNING WIFI...");
  animSprite.pushSprite(0, 0);

  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false);
  int n = WiFi.scanNetworks();
  for (int i = 0; i < n && scanCount < MAX_SCAN; i++) {
    String s = WiFi.SSID(i);
    if (s.length() == 0) continue;
    // Deduplicate
    bool dup = false;
    for (int k = 0; k < scanCount; k++) {
      if (strcmp(scanSsids[k], s.c_str()) == 0) { dup = true; break; }
    }
    if (dup) continue;
    strncpy(scanSsids[scanCount], s.c_str(), 32);
    scanSsids[scanCount][32] = '\0';
    scanRssi[scanCount] = WiFi.RSSI(i);
    scanOpen[scanCount] = (WiFi.encryptionType(i) == WIFI_AUTH_OPEN);
    scanCount++;
  }
  WiFi.scanDelete();
#else
  // On Android emulator, offer quick manual entry + saved SSID if present
  if (savedSsid[0] != '\0') {
    strncpy(scanSsids[0], savedSsid, 32);
    scanSsids[0][32] = '\0';
    scanRssi[0] = -48;
    scanOpen[0] = false;
    scanCount = 1;
  }
#endif
  state = STATE_SCAN_LIST;
  dirty = true;
}

// Extract a JSON string value for a given key (lightweight, zero extra libs)
inline bool extractJsonString(const char* json, const char* key, char* out, int outLen) {
  if (!json || !key || !out || outLen <= 1) return false;
  char needle[48];
  snprintf(needle, sizeof(needle), "\"%s\"", key);
  const char* p = strstr(json, needle);
  if (!p) return false;
  p += strlen(needle);
  while (*p && (*p == ' ' || *p == ':' || *p == '\t')) p++;
  if (*p != '\"') return false;
  p++;
  int i = 0;
  while (*p && *p != '\"' && i < outLen - 1) {
    if (*p == '\\' && *(p + 1)) p++;
    out[i++] = *p++;
  }
  out[i] = '\0';
  return i > 0;
}

// Find a release asset download URL ending with ext (e.g. ".bin" on ESP32)
inline bool extractAssetUrl(const char* json, const char* ext, char* out, int outLen) {
  const char* p = json;
  const char* needle = "\"browser_download_url\"";
  size_t extLen = strlen(ext);
  while ((p = strstr(p, needle)) != nullptr) {
    p += strlen(needle);
    while (*p && (*p == ' ' || *p == ':' || *p == '\t')) p++;
    if (*p != '\"') continue;
    p++;
    char tmp[256];
    int i = 0;
    while (*p && *p != '\"' && i < (int)sizeof(tmp) - 1) tmp[i++] = *p++;
    tmp[i] = '\0';
    if ((size_t)i >= extLen && strcmp(tmp + i - extLen, ext) == 0) {
      strncpy(out, tmp, outLen - 1);
      out[outLen - 1] = '\0';
      return true;
    }
  }
  return false;
}

// ===================== GITHUB RELEASE CHECK & FLASH =====================
inline void performGithubCheck() {
  latestTag[0] = '\0';
  downloadUrl[0] = '\0';
  char errBuf[48] = "";

#ifndef __ANDROID__
  if (WiFi.status() != WL_CONNECTED) {
    showMessage("NO WIFI", "Connect to WiFi first", "Open WiFi Settings", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
    return;
  }

  WiFiClientSecure client;
  client.setInsecure(); // GitHub HTTPS without hardcoded root CA expiry
  HTTPClient http;
  String apiUrl = String("https://api.github.com/repos/") + GITHUB_OWNER + "/" + GITHUB_REPO + "/releases/latest";
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent("CustomHandheldConsole-OTA");
  if (!http.begin(client, apiUrl)) {
    showMessage("CHECK FAILED", "Could not open HTTPS", "Try again later", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
    return;
  }
  int code = http.GET();
  if (code == 404) {
    http.end();
    showMessage("NO RELEASES", "No GitHub Release yet", "Publish a Release .bin", TFT_YELLOW, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_MENU_BACK);
    return;
  }
  if (code != 200) {
    http.end();
    snprintf(errBuf, sizeof(errBuf), "HTTP Error: %d", code);
    showMessage("CHECK FAILED", errBuf, "Check WiFi / GitHub", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
    return;
  }

  String body = http.getString();
  http.end();

  extractJsonString(body.c_str(), "tag_name", latestTag, sizeof(latestTag));
  extractAssetUrl(body.c_str(), ".bin", downloadUrl, sizeof(downloadUrl));
#else
  if (!AndroidOTA::checkGithubRelease(GITHUB_OWNER, GITHUB_REPO,
                                      latestTag, sizeof(latestTag),
                                      downloadUrl, sizeof(downloadUrl),
                                      errBuf, sizeof(errBuf))) {
    showMessage("CHECK FAILED", errBuf[0] ? errBuf : "No GitHub Release", "Publish a Release on GitHub", TFT_YELLOW, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_MENU_BACK);
    return;
  }
#endif

  if (latestTag[0] == '\0') {
    showMessage("NO RELEASES", "No version tag found", "Repo has no releases", TFT_YELLOW, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_MENU_BACK);
    return;
  }

  if (!isNewerVersion(latestTag, FIRMWARE_VERSION)) {
    char line[48];
    snprintf(line, sizeof(line), "Installed: v%s", FIRMWARE_VERSION);
    char line2[48];
    snprintf(line2, sizeof(line2), "Latest:    %s", latestTag);
    showMessage("UP TO DATE!", line, line2, TFT_GREEN, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_COIN);
    return;
  }

  state = STATE_UPDATE_PROMPT;
  dirty = true;
  SoundManager::play(SoundManager::SOUND_POWERUP);
}

inline void drawProgressScreen(const char* title, int pct, const char* sub) {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.drawRect(10, 10, SCREEN_W - 20, SCREEN_H - 20, TFT_CYAN);
  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setTextSize(2);
  animSprite.setCursor(36, 48);
  animSprite.print(title);

  animSprite.drawRect(36, 108, 248, 24, TFT_WHITE);
  int fillW = (constrain(pct, 0, 100) * 244) / 100;
  if (fillW > 0) animSprite.fillRect(38, 110, fillW, 20, TFT_GREEN);

  animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
  animSprite.setTextSize(2);
  animSprite.setCursor(136, 144);
  animSprite.print(pct);
  animSprite.print("%");

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setTextSize(1);
  animSprite.setCursor(36, 184);
  animSprite.print(sub);
  animSprite.pushSprite(0, 0);
}

inline void performSelfUpdate() {
  if (downloadUrl[0] == '\0') {
    showMessage("NO BINARY", "Release has no .bin/.apk", "Attach firmware asset", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
    return;
  }

#ifndef __ANDROID__
  drawProgressScreen("DOWNLOADING...", 0, "Do not power off!");
  WiFiClientSecure client;
  client.setInsecure();
  HTTPClient http;
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent("CustomHandheldConsole-OTA");
  if (!http.begin(client, downloadUrl)) {
    showMessage("UPDATE FAILED", "Download init failed", "Try again later", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
    return;
  }
  int code = http.GET();
  int contentLen = http.getSize();
  if (code != 200 || contentLen <= 0) {
    http.end();
    showMessage("UPDATE FAILED", "Bad firmware download", "Check release .bin", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
    return;
  }

  if (!Update.begin((size_t)contentLen)) {
    http.end();
    showMessage("UPDATE FAILED", "Not enough flash space", "Check partition table", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
    return;
  }

  WiFiClient* stream = http.getStreamPtr();
  uint8_t buf[1024];
  size_t written = 0;
  int lastPct = -1;

  while (http.connected() && written < (size_t)contentLen) {
    size_t avail = stream->available();
    if (avail) {
      size_t toRead = min(avail, sizeof(buf));
      int rd = stream->readBytes(buf, toRead);
      if (rd > 0) {
        if (Update.write(buf, rd) != (size_t)rd) break;
        written += rd;
        int pct = (int)((written * 100UL) / (size_t)contentLen);
        if (pct != lastPct) {
          lastPct = pct;
          drawProgressScreen("FLASHING OTA...", pct, "Do not power off!");
        }
      }
    } else {
      delay(5);
    }
  }
  http.end();

  if (written == (size_t)contentLen && Update.end(true)) {
    drawProgressScreen("UPDATE COMPLETE!", 100, "Rebooting console...");
    SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
    delay(1200);
    ESP.restart();
  } else {
    Update.abort();
    showMessage("FLASH FAILED", "Write interrupted", "Old firmware intact", TFT_RED, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_ERROR);
  }
#else
  drawProgressScreen("UPDATING APP...", 50, "Launching Android updater...");
  char err[48] = "";
  if (AndroidOTA::triggerSelfUpdate(downloadUrl, err, sizeof(err))) {
    showMessage("UPDATE READY", "Follow Android prompt", "to finish installing", TFT_GREEN, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
  } else {
    showMessage("UPDATE INFO", err[0] ? err : "Download started", "Check browser/installer", TFT_YELLOW, STATE_MAIN_MENU);
    SoundManager::play(SoundManager::SOUND_MENU_BACK);
  }
#endif
}

// ===================== RENDERING =====================
inline void drawHeader(const char* title) {
  animSprite.fillRect(0, 0, SCREEN_W, 28, 0x0842);
  animSprite.drawFastHLine(0, 28, SCREEN_W, TFT_CYAN);
  animSprite.setTextColor(TFT_CYAN, 0x0842);
  animSprite.setTextSize(2);
  animSprite.setCursor(12, 6);
  animSprite.print(title);

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_YELLOW, 0x0842);
  animSprite.setCursor(256, 10);
  animSprite.print("v");
  animSprite.print(FIRMWARE_VERSION);
}

inline void renderMainMenu() {
  animSprite.fillSprite(TFT_BLACK);
  drawHeader("OTA UPDATES");

  // Status card
  animSprite.fillRect(16, 36, 288, 44, 0x1082);
  animSprite.drawRect(16, 36, 288, 44, TFT_DARKGREY);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_LIGHTGREY, 0x1082);
  animSprite.setCursor(24, 44);
  animSprite.print("WIFI: ");
  if (savedSsid[0] != '\0') {
    animSprite.setTextColor(wifiVerifiedConnected ? TFT_GREEN : TFT_YELLOW, 0x1082);
    animSprite.print(savedSsid);
  } else {
    animSprite.setTextColor(TFT_RED, 0x1082);
    animSprite.print("Not Configured");
  }

  animSprite.setTextColor(TFT_LIGHTGREY, 0x1082);
  animSprite.setCursor(24, 62);
  animSprite.print("STATUS: ");
  if (wifiVerifiedConnected) {
    animSprite.setTextColor(TFT_GREEN, 0x1082);
    animSprite.print("Connected ");
    animSprite.print(connectedIp);
  } else if (savedSsid[0] != '\0') {
    animSprite.setTextColor(TFT_YELLOW, 0x1082);
    animSprite.print("Saved (Ready)");
  } else {
    animSprite.setTextColor(TFT_DARKGREY, 0x1082);
    animSprite.print("Enter WiFi in Settings");
  }

  const char* items[3] = {
    "CHECK FOR UPDATE",
    "WIFI SETTINGS",
    "BACK TO LAUNCHER"
  };
  for (int i = 0; i < 3; i++) {
    int y = 96 + i * 34;
    bool sel = (i == mainMenuIdx);
    animSprite.fillRoundRect(32, y, 256, 26, 4, sel ? TFT_YELLOW : 0x18E3);
    animSprite.drawRoundRect(32, y, 256, 26, 4, sel ? TFT_WHITE : TFT_DARKGREY);
    animSprite.setTextColor(sel ? TFT_BLACK : TFT_WHITE, sel ? TFT_YELLOW : 0x18E3);
    animSprite.setTextSize(1);
    animSprite.setCursor(52, y + 9);
    animSprite.print(sel ? "> " : "  ");
    animSprite.print(items[i]);
  }

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(22, 222);
  animSprite.print("UP/DN:Sel  ENT/START:Open  B:Back");
  animSprite.pushSprite(0, 0);
}

inline void renderWifiSettings() {
  animSprite.fillSprite(TFT_BLACK);
  drawHeader("WIFI SETTINGS");

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(16, 36);
  animSprite.print("SAVED SSID: ");
  animSprite.setTextColor(savedSsid[0] ? TFT_CYAN : TFT_RED, TFT_BLACK);
  animSprite.print(savedSsid[0] ? savedSsid : "(none)");

  const char* items[5] = {
    "SCAN & PICK NETWORK",
    "ENTER WIFI MANUALLY",
    "RE-ENTER PASSWORD",
    "TEST & VERIFY WIFI",
    "FORGET SAVED WIFI"
  };

  for (int i = 0; i < 5; i++) {
    int y = 54 + i * 30;
    bool sel = (i == wifiMenuIdx);
    uint16_t bg = sel ? TFT_YELLOW : 0x18E3;
    uint16_t fg = sel ? TFT_BLACK : (i == 4 ? TFT_RED : TFT_WHITE);
    animSprite.fillRoundRect(24, y, 272, 24, 4, bg);
    animSprite.drawRoundRect(24, y, 272, 24, 4, sel ? TFT_WHITE : TFT_DARKGREY);
    animSprite.setTextColor(fg, bg);
    animSprite.setCursor(38, y + 8);
    animSprite.print(sel ? "> " : "  ");
    animSprite.print(items[i]);
  }

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(28, 222);
  animSprite.print("UP/DN:Sel  ENT:Choose  B:Back");
  animSprite.pushSprite(0, 0);
}

inline void renderScanList() {
  animSprite.fillSprite(TFT_BLACK);
  drawHeader("SELECT WIFI");

  animSprite.setTextSize(1);
  if (scanCount == 0) {
    animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
    animSprite.setCursor(44, 88);
    animSprite.print("No networks scanned.");
    animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
    animSprite.setCursor(44, 108);
    animSprite.print("Press ENTER to type SSID manually");
  } else {
    for (int i = 0; i < scanCount && i < 6; i++) {
      int y = 38 + i * 26;
      bool sel = (i == scanIdx);
      animSprite.fillRoundRect(16, y, 288, 22, 3, sel ? TFT_YELLOW : 0x18E3);
      animSprite.setTextColor(sel ? TFT_BLACK : TFT_WHITE, sel ? TFT_YELLOW : 0x18E3);
      animSprite.setCursor(24, y + 7);
      animSprite.print(scanSsids[i]);

      animSprite.setCursor(236, y + 7);
      animSprite.print(scanRssi[i]);
      animSprite.print("dB");
      if (!scanOpen[i]) {
        animSprite.setCursor(286, y + 7);
        animSprite.print("*");
      }
    }
    int my = 38 + min(scanCount, 6) * 26;
    bool selMan = (scanIdx == scanCount);
    animSprite.fillRoundRect(16, my, 288, 22, 3, selMan ? TFT_CYAN : 0x1082);
    animSprite.setTextColor(selMan ? TFT_BLACK : TFT_CYAN, selMan ? TFT_CYAN : 0x1082);
    animSprite.setCursor(24, my + 7);
    animSprite.print("+ TYPE SSID MANUALLY");
  }

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(22, 222);
  animSprite.print("UP/DN:Pick  ENT:Select  B:Back");
  animSprite.pushSprite(0, 0);
}

inline char getKeyChar(int r, int c) {
  const char* rowStr = nullptr;
  if (kbPage == 0) rowStr = (r < 3) ? KB_LOWER[r] : KB_LOWER_4;
  else if (kbPage == 1) rowStr = (r < 3) ? KB_UPPER[r] : KB_UPPER_4;
  else rowStr = (r < 3) ? KB_SYM[r] : KB_SYM_4;
  return rowStr[c];
}

inline void renderKeyboard() {
  animSprite.fillSprite(TFT_BLACK);
  drawHeader(kbIsPassword ? "WIFI PASSWORD" : "WIFI NAME (SSID)");

  // Input box
  animSprite.fillRect(12, 34, 296, 26, 0x1082);
  animSprite.drawRect(12, 34, 296, 26, TFT_YELLOW);
  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x1082);
  animSprite.setCursor(18, 43);

  // Show tail if longer than 42 chars
  int startIdx = (kbLen > 42) ? (kbLen - 42) : 0;
  for (int i = startIdx; i < kbLen; i++) {
    char ch = (kbIsPassword && kbMaskPass) ? '*' : kbBuf[i];
    char s[2] = { ch, '\0' };
    animSprite.print(s);
  }
  if ((animTick / 8) % 2 == 0) {
    animSprite.setTextColor(TFT_YELLOW, 0x1082);
    animSprite.print("_");
  }

  // 4 rows of 10 keys
  for (int r = 0; r < 4; r++) {
    for (int c = 0; c < 10; c++) {
      int x = 10 + c * 30;
      int y = 68 + r * 28;
      bool sel = (kbRow == r && kbCol == c);
      animSprite.fillRoundRect(x, y, 27, 24, 3, sel ? TFT_YELLOW : 0x2104);
      animSprite.drawRoundRect(x, y, 27, 24, 3, sel ? TFT_WHITE : TFT_DARKGREY);
      animSprite.setTextColor(sel ? TFT_BLACK : TFT_WHITE, sel ? TFT_YELLOW : 0x2104);
      animSprite.setCursor(x + 10, y + 8);
      char s[2] = { getKeyChar(r, c), '\0' };
      animSprite.print(s);
    }
  }

  // Row 4: Action bar (5 buttons)
  const char* actLabels[5] = {
    kbPage == 1 ? "abc" : "ABC",
    kbPage == 2 ? "abc" : "#!?",
    "SPACE",
    "DEL",
    "DONE"
  };
  int actX[5] = { 10, 62, 114, 198, 250 };
  int actW[5] = { 48, 48, 80,  48,  60 };
  for (int i = 0; i < 5; i++) {
    bool sel = (kbRow == 4 && kbCol == i);
    uint16_t bg = sel ? TFT_YELLOW : (i == 4 ? TFT_DARKGREEN : 0x3186);
    uint16_t fg = sel ? TFT_BLACK : TFT_WHITE;
    animSprite.fillRoundRect(actX[i], 182, actW[i], 26, 4, bg);
    animSprite.drawRoundRect(actX[i], 182, actW[i], 26, 4, sel ? TFT_WHITE : TFT_DARKGREY);
    animSprite.setTextColor(fg, bg);
    animSprite.setCursor(actX[i] + 10, 191);
    animSprite.print(actLabels[i]);
  }

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(10, 222);
  animSprite.print("ENT:Key  A:Del  START:Done  B:Cancel");
  animSprite.pushSprite(0, 0);
}

inline void renderVerifying() {
  animSprite.fillSprite(TFT_BLACK);
  drawHeader("VERIFYING WIFI");

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, TFT_BLACK);
  animSprite.setCursor(28, 70);
  animSprite.print("Connecting to: ");
  animSprite.setTextColor(TFT_YELLOW, TFT_BLACK);
  animSprite.print(pendingSsid);

  unsigned long elapsed = millis() - stateStartMs;
  int pct = (int)min(100UL, (elapsed * 100UL) / 12000UL);
  animSprite.drawRect(36, 108, 248, 20, TFT_WHITE);
  animSprite.fillRect(38, 110, (pct * 244) / 100, 16, TFT_CYAN);

  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(52, 146);
  animSprite.print("Checking SSID & Password...");
  animSprite.setCursor(92, 196);
  animSprite.print("Press B to Cancel");
  animSprite.pushSprite(0, 0);
}

inline void renderUpdatePrompt() {
  animSprite.fillSprite(TFT_BLACK);
  drawHeader("UPDATE FOUND!");

  animSprite.fillRect(24, 48, 272, 118, 0x1082);
  animSprite.drawRect(24, 48, 272, 118, TFT_GREEN);

  animSprite.setTextSize(2);
  animSprite.setTextColor(TFT_GREEN, 0x1082);
  animSprite.setCursor(44, 60);
  animSprite.print("NEW VERSION!");

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x1082);
  animSprite.setCursor(44, 92);
  animSprite.print("Current: v"); animSprite.print(FIRMWARE_VERSION);
  animSprite.setTextColor(TFT_YELLOW, 0x1082);
  animSprite.setCursor(44, 110);
  animSprite.print("Latest:  "); animSprite.print(latestTag);

  animSprite.setTextColor(TFT_LIGHTGREY, 0x1082);
  animSprite.setCursor(44, 134);
  animSprite.print(downloadUrl[0] ? "Firmware asset ready to install." : "No .bin/.apk asset in release.");

  animSprite.setTextColor(TFT_CYAN, TFT_BLACK);
  animSprite.setCursor(44, 194);
  animSprite.print("ENTER / START: Install Update");
  animSprite.setTextColor(TFT_LIGHTGREY, TFT_BLACK);
  animSprite.setCursor(96, 214);
  animSprite.print("B: Cancel");
  animSprite.pushSprite(0, 0);
}

inline void renderMessage() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.fillRect(30, 56, 260, 128, 0x0841);
  animSprite.drawRect(28, 54, 264, 132, msgColor);

  animSprite.setTextColor(msgColor, 0x0841);
  animSprite.setTextSize(2);
  animSprite.setCursor(46, 68);
  animSprite.print(msgTitle);

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(46, 104);
  animSprite.print(msgLine1);
  animSprite.setTextColor(TFT_LIGHTGREY, 0x0841);
  animSprite.setCursor(46, 124);
  animSprite.print(msgLine2);

  animSprite.setTextColor(TFT_YELLOW, 0x0841);
  animSprite.setCursor(74, 158);
  animSprite.print("Press ENTER or B");
  animSprite.pushSprite(0, 0);
}

inline void renderForgetConfirm() {
  animSprite.fillSprite(TFT_BLACK);
  animSprite.fillRect(34, 62, 252, 116, 0x0841);
  animSprite.drawRect(32, 60, 256, 120, TFT_RED);

  animSprite.setTextColor(TFT_RED, 0x0841);
  animSprite.setTextSize(2);
  animSprite.setCursor(74, 74);
  animSprite.print("FORGET WIFI?");

  animSprite.setTextSize(1);
  animSprite.setTextColor(TFT_WHITE, 0x0841);
  animSprite.setCursor(48, 108);
  animSprite.print("Remove saved SSID & password?");
  animSprite.setTextColor(TFT_YELLOW, 0x0841);
  animSprite.setCursor(54, 144);
  animSprite.print("ENTER: Forget   B: Cancel");
  animSprite.pushSprite(0, 0);
}

// ===================== KEYBOARD SUBMIT HANDLER =====================
inline void submitKeyboard() {
  if (keyTarget == KEY_SSID) {
    if (kbLen == 0) {
      SoundManager::play(SoundManager::SOUND_ERROR);
      return;
    }
    strncpy(pendingSsid, kbBuf, sizeof(pendingSsid) - 1);
    pendingSsid[sizeof(pendingSsid) - 1] = '\0';
    // Move to password entry
    openKeyboard(KEY_PASS_NEW, "", 64, true, STATE_WIFI_SETTINGS);
    SoundManager::play(SoundManager::SOUND_MENU_SELECT);
  } else if (keyTarget == KEY_PASS_NEW) {
    startWifiVerification(pendingSsid, kbBuf, false);
    SoundManager::play(SoundManager::SOUND_MENU_SELECT);
  } else if (keyTarget == KEY_PASS_REENTER) {
    startWifiVerification(savedSsid, kbBuf, false);
    SoundManager::play(SoundManager::SOUND_MENU_SELECT);
  }
}

// ===================== LIFECYCLE =====================
inline void setupOTA() {
  exitFlag = false;
  menuTft.setRotation(3);
  menuTft.fillScreen(TFT_BLACK);
  loadCredentials();
#ifndef __ANDROID__
  wifiVerifiedConnected = (WiFi.status() == WL_CONNECTED);
  if (wifiVerifiedConnected) {
    strncpy(connectedIp, WiFi.localIP().toString().c_str(), sizeof(connectedIp) - 1);
    connectedRssi = WiFi.RSSI();
  }
#endif
  state = STATE_MAIN_MENU;
  mainMenuIdx = 0;
  wifiMenuIdx = 0;
  dirty = true;
  lastDebounceMs = millis();
  lastRenderMs = millis();
}

inline void loopOTA() {
  unsigned long now = millis();
  animTick++;

  // ---- STATE: VERIFYING WIFI ----
  if (state == STATE_VERIFY_WIFI) {
    if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
#ifndef __ANDROID__
      WiFi.disconnect(true);
#endif
      state = STATE_WIFI_SETTINGS;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
      return;
    }

    if (now - lastPollMs >= 200) {
      lastPollMs = now;
      renderVerifying();

#ifndef __ANDROID__
      wl_status_t st = WiFi.status();
      if (st == WL_CONNECTED) {
        wifiVerifiedConnected = true;
        strncpy(connectedIp, WiFi.localIP().toString().c_str(), sizeof(connectedIp) - 1);
        connectedRssi = WiFi.RSSI();
        saveCredentials(pendingSsid, pendingPass);
        SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
        if (afterVerifyCheckUpdate) {
          afterVerifyCheckUpdate = false;
          state = STATE_CHECKING_UPDATE;
          dirty = true;
        } else {
          char l1[48], l2[48];
          snprintf(l1, sizeof(l1), "SSID: %s", pendingSsid);
          snprintf(l2, sizeof(l2), "IP: %s (%ddBm)", connectedIp, connectedRssi);
          showMessage("WIFI VERIFIED!", l1, l2, TFT_GREEN, STATE_WIFI_SETTINGS);
        }
        return;
      } else if (st == WL_CONNECT_FAILED || st == WL_NO_SSID_AVAIL || (now - stateStartMs >= 12000)) {
        WiFi.disconnect(true);
        wifiVerifiedConnected = false;
        SoundManager::play(SoundManager::SOUND_ERROR);
        const char* reason = (st == WL_NO_SSID_AVAIL) ? "Network SSID not found"
                           : (st == WL_CONNECT_FAILED) ? "Wrong password!"
                           : "Timed out / wrong password";
        showMessage("WIFI FAILED", reason, "Credentials NOT saved", TFT_RED, STATE_WIFI_SETTINGS);
        return;
      }
#else
      if (now - stateStartMs >= 600) {
        char info[48] = "";
        if (AndroidOTA::verifyWifi(pendingSsid, pendingPass, info, sizeof(info))) {
          wifiVerifiedConnected = true;
          strncpy(connectedIp, info, sizeof(connectedIp) - 1);
          saveCredentials(pendingSsid, pendingPass);
          SoundManager::play(SoundManager::SOUND_LEVEL_COMPLETE);
          if (afterVerifyCheckUpdate) {
            afterVerifyCheckUpdate = false;
            state = STATE_CHECKING_UPDATE;
            dirty = true;
          } else {
            char l1[48];
            snprintf(l1, sizeof(l1), "SSID: %s", pendingSsid);
            showMessage("WIFI VERIFIED!", l1, info, TFT_GREEN, STATE_WIFI_SETTINGS);
          }
        } else {
          wifiVerifiedConnected = false;
          SoundManager::play(SoundManager::SOUND_ERROR);
          showMessage("WIFI FAILED", info[0] ? info : "Verification failed", "Credentials NOT saved", TFT_RED, STATE_WIFI_SETTINGS);
        }
        return;
      }
#endif
    }
    return;
  }

  // ---- STATE: CHECKING GITHUB ----
  if (state == STATE_CHECKING_UPDATE) {
    drawProgressScreen("CHECKING GITHUB", 50, "Querying latest release...");
    performGithubCheck();
    return;
  }

  // ---- STATE: MAIN MENU ----
  if (state == STATE_MAIN_MENU) {
    if (tapped(Up) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; mainMenuIdx = (mainMenuIdx + 2) % 3; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else if (tapped(Down) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; mainMenuIdx = (mainMenuIdx + 1) % 3; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; exitFlag = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
      return;
    } else if ((tapped(Enter) || tapped(Start)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      if (mainMenuIdx == 0) {
        if (savedSsid[0] == '\0') {
          showMessage("NO WIFI SET", "Configure WiFi first", "Opening WiFi Settings", TFT_YELLOW, STATE_WIFI_SETTINGS);
        } else if (!wifiVerifiedConnected) {
          startWifiVerification(savedSsid, savedPass, true);
        } else {
          state = STATE_CHECKING_UPDATE;
        }
      } else if (mainMenuIdx == 1) {
        state = STATE_WIFI_SETTINGS;
        wifiMenuIdx = 0;
        dirty = true;
      } else {
        exitFlag = true;
        return;
      }
    }
    if (dirty) { renderMainMenu(); dirty = false; }
    return;
  }

  // ---- STATE: WIFI SETTINGS ----
  if (state == STATE_WIFI_SETTINGS) {
    if (tapped(Up) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; wifiMenuIdx = (wifiMenuIdx + 4) % 5; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else if (tapped(Down) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; wifiMenuIdx = (wifiMenuIdx + 1) % 5; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; state = STATE_MAIN_MENU; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if ((tapped(Enter) || tapped(Start)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      if (wifiMenuIdx == 0) {
        startWifiScan();
      } else if (wifiMenuIdx == 1) {
        openKeyboard(KEY_SSID, savedSsid, 32, false, STATE_WIFI_SETTINGS);
      } else if (wifiMenuIdx == 2) {
        if (savedSsid[0] == '\0') {
          showMessage("NO SSID SAVED", "Enter a WiFi network", "before changing password", TFT_YELLOW, STATE_WIFI_SETTINGS);
        } else {
          openKeyboard(KEY_PASS_REENTER, "", 64, true, STATE_WIFI_SETTINGS);
        }
      } else if (wifiMenuIdx == 3) {
        if (savedSsid[0] == '\0') {
          showMessage("NO WIFI SAVED", "Enter WiFi credentials", "first to test", TFT_YELLOW, STATE_WIFI_SETTINGS);
        } else {
          startWifiVerification(savedSsid, savedPass, false);
        }
      } else if (wifiMenuIdx == 4) {
        if (savedSsid[0] == '\0') {
          showMessage("NOTHING SAVED", "No WiFi credentials", "are stored right now", TFT_YELLOW, STATE_WIFI_SETTINGS);
        } else {
          state = STATE_FORGET_CONFIRM;
          dirty = true;
        }
      }
    }
    if (dirty) { renderWifiSettings(); dirty = false; }
    return;
  }

  // ---- STATE: SCAN LIST ----
  if (state == STATE_SCAN_LIST) {
    int totalOpts = (scanCount > 0) ? (scanCount + 1) : 1;
    if (tapped(Up) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; scanIdx = (scanIdx + totalOpts - 1) % totalOpts; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else if (tapped(Down) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; scanIdx = (scanIdx + 1) % totalOpts; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_MOVE);
    } else if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now; state = STATE_WIFI_SETTINGS; dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if ((tapped(Enter) || tapped(Start)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      if (scanCount == 0 || scanIdx == scanCount) {
        openKeyboard(KEY_SSID, savedSsid, 32, false, STATE_WIFI_SETTINGS);
      } else {
        strncpy(pendingSsid, scanSsids[scanIdx], sizeof(pendingSsid) - 1);
        pendingSsid[sizeof(pendingSsid) - 1] = '\0';
        if (scanOpen[scanIdx]) {
          startWifiVerification(pendingSsid, "", false);
        } else {
          openKeyboard(KEY_PASS_NEW, "", 64, true, STATE_WIFI_SETTINGS);
        }
      }
    }
    if (dirty) { renderScanList(); dirty = false; }
    return;
  }

  // ---- STATE: ON-SCREEN KEYBOARD ----
  if (state == STATE_KEYBOARD) {
    if (tapped(Up) && now - lastDebounceMs > 110) {
      lastDebounceMs = now;
      kbRow = (kbRow + 4) % 5;
      if (kbRow == 4 && kbCol > 4) kbCol = kbCol / 2;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
    } else if (tapped(Down) && now - lastDebounceMs > 110) {
      lastDebounceMs = now;
      kbRow = (kbRow + 1) % 5;
      if (kbRow == 4 && kbCol > 4) kbCol = kbCol / 2;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
    } else if (tapped(Left) && now - lastDebounceMs > 110) {
      lastDebounceMs = now;
      int cols = (kbRow == 4) ? 5 : 10;
      kbCol = (kbCol + cols - 1) % cols;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
    } else if (tapped(Right) && now - lastDebounceMs > 110) {
      lastDebounceMs = now;
      int cols = (kbRow == 4) ? 5 : 10;
      kbCol = (kbCol + 1) % cols;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_SCORE_TALLY);
    } else if (tapped(A) && now - lastDebounceMs > 110) {
      // Quick backspace
      lastDebounceMs = now;
      if (kbLen > 0) { kbBuf[--kbLen] = '\0'; dirty = true; SoundManager::play(SoundManager::SOUND_MENU_BACK); }
    } else if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      state = returnState;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if (tapped(Start) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      submitKeyboard();
    } else if (tapped(Enter) && now - lastDebounceMs > 110) {
      lastDebounceMs = now;
      if (kbRow < 4) {
        if (kbLen < kbMaxLen) {
          kbBuf[kbLen++] = getKeyChar(kbRow, kbCol);
          kbBuf[kbLen] = '\0';
          dirty = true;
          SoundManager::play(SoundManager::SOUND_MENU_MOVE);
        } else {
          SoundManager::play(SoundManager::SOUND_ERROR);
        }
      } else {
        if (kbCol == 0) { kbPage = (kbPage == 1) ? 0 : 1; dirty = true; SoundManager::play(SoundManager::SOUND_MENU_MOVE); }
        else if (kbCol == 1) { kbPage = (kbPage == 2) ? 0 : 2; dirty = true; SoundManager::play(SoundManager::SOUND_MENU_MOVE); }
        else if (kbCol == 2) {
          if (kbLen < kbMaxLen) { kbBuf[kbLen++] = ' '; kbBuf[kbLen] = '\0'; dirty = true; SoundManager::play(SoundManager::SOUND_MENU_MOVE); }
        } else if (kbCol == 3) {
          if (kbLen > 0) { kbBuf[--kbLen] = '\0'; dirty = true; SoundManager::play(SoundManager::SOUND_MENU_BACK); }
        } else if (kbCol == 4) {
          submitKeyboard();
        }
      }
    }
    if (dirty || now - lastRenderMs >= 250) {
      lastRenderMs = now;
      renderKeyboard();
      dirty = false;
    }
    return;
  }

  // ---- STATE: UPDATE PROMPT ----
  if (state == STATE_UPDATE_PROMPT) {
    if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      state = STATE_MAIN_MENU;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if ((tapped(Enter) || tapped(Start)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      SoundManager::play(SoundManager::SOUND_MENU_SELECT);
      performSelfUpdate();
    }
    if (dirty) { renderUpdatePrompt(); dirty = false; }
    return;
  }

  // ---- STATE: FORGET CONFIRM ----
  if (state == STATE_FORGET_CONFIRM) {
    if (tapped(B) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      state = STATE_WIFI_SETTINGS;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    } else if (tapped(Enter) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      forgetCredentials();
      SoundManager::play(SoundManager::SOUND_ERROR);
      showMessage("WIFI FORGOTTEN", "Saved WiFi credentials", "have been cleared", TFT_YELLOW, STATE_WIFI_SETTINGS);
    }
    if (dirty) { renderForgetConfirm(); dirty = false; }
    return;
  }

  // ---- STATE: MESSAGE MODAL ----
  if (state == STATE_MESSAGE) {
    if ((tapped(Enter) || tapped(Start) || tapped(B)) && now - lastDebounceMs > DEBOUNCE_MS) {
      lastDebounceMs = now;
      state = msgNextState;
      dirty = true;
      SoundManager::play(SoundManager::SOUND_MENU_BACK);
    }
    if (dirty) { renderMessage(); dirty = false; }
    return;
  }
}

} // namespace OTAManager
