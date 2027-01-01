// =========================================================
// === PARAMETRES UTILISATEUR (A MODIFIER ICI) ==============
// =========================================================

// 1. Mire de demarrage (0 a 10) :
// 0: Noir | 1: Blanc | 2: PM5544 (4:3) | 3: PM5644 (16:9)
// 4: SMPTE | 5: EBU | 6: FuBK | 7: FuBK PALplus
// 8: Points blancs | 9: Points noirs | 10: Degrade N&B
const int DEFAULT_MIRE = 2;

// 2. Mode son de demarrage (0 a 3) :
// 0: Muet | 1: Morse CW | 2: Tonalite 1 | 3: Tonalite 2
const int DEFAULT_AUDIO_MODE = 1;

// 3. Parametres telegraphie (Morse CW) :
const int CW_TONE_FREQ = 800;   // Frequence CW en Hz
const int CW_SPEED_WPM = 15;    // Vitesse en mots/min (WPM)

// 4. Frequences des deux tonalites fixes (en Hz) :
const int TONE_1_FREQ = 1000;   // Tonalite 1 (Mode 2)
const int TONE_2_FREQ = 750;    // Tonalite 2 (Mode 3)

// 5. Texte affiche par defaut (# = saut de ligne) :
const char* DEFAULT_TEXT = "F1UBL#JN08XS#144.750MHz";

// 6. Ignorer la memoire Flash au demarrage (true/false) :
const bool FORCE_DEFAULTS_ON_BOOT = false;

// =========================================================
// === FIN DES PARAMETRES UTILISATEUR ======================
// =========================================================

#define USE_ATARI_COLORS
#include <ESP32CompositeColorVideoATV.h>
#include <Preferences.h>

#define PIN_AUDIO 26
#define BTN_MIRE  18
#define BTN_AUDIO 19
#define AUDIO_CH  0
#define AUDIO_RES 8

const int XRES = 336;
const int YRES = 240;

CompositeGraphics graphics(XRES, YRES);
CompositeColorOutput composite(
  CompositeColorOutput::PAL);
Preferences preferences;

int currentMire = DEFAULT_MIRE;
const int TOTAL_MIRES = 11;
bool showTextOverlay = true;
char stationText[96];
bool needRedraw = true;

int currentAudioMode = DEFAULT_AUDIO_MODE;
const int TOTAL_AUDIO_MODES = 4;
char audioNames[4][16];

const char* mireNames[11] = {
  "ECRAN NOIR", "ECRAN BLANC", "PM5544 4:3",
  "PM5644 16:9", "BARRES SMPTE", "BARRES EBU",
  "FUBK", "FUBK PAL+", "POINTS BLANCS",
  "POINTS NOIRS", "DEGRADE N&B"
};

bool btnMireLast = HIGH;
unsigned long btnMireTime = 0;
bool btnMireLongDone = false;
const unsigned long LONG_MS = 700;
unsigned long lastMireBtn = 0;
bool mireOsdVisible = false;
bool textOsdMode = false;

unsigned long lastAudioBtn = 0;
const unsigned long DEBOUNCE_MS = 250;
bool audioOsdVisible = false;

int cwFreq = CW_TONE_FREQ;
int cwWpm = CW_SPEED_WPM;
int tone1Freq = TONE_1_FREQ;
int tone2Freq = TONE_2_FREQ;
int dotMs = 1200 / max(5, CW_SPEED_WPM);

char morseSeq[320] = "";
int morseLen = 0;
int morseIdx = 0;
unsigned long morseTimer = 0;
bool morseActive = false;

const uint8_t C_BLACK   = 0x00;
const uint8_t C_DKGRAY  = 0x05;
const uint8_t C_GRAY    = 0x09;
const uint8_t C_LTGRAY  = 0x0C;
const uint8_t C_WHITE   = 0x0F;
const uint8_t C_YELLOW  = 0x1D;
const uint8_t C_RED     = 0x4A;
const uint8_t C_MAGENTA = 0x6A;
const uint8_t C_BLUE    = 0x89;
const uint8_t C_CYAN    = 0xAC;
const uint8_t C_GREEN   = 0xCA;

struct MorseMap { char c; const char* code; };
const MorseMap morseTable[] = {
  {'A',".-"},{'B',"-..."},{'C',"-.-."},{'D',"-.."},
  {'E',"."},{'F',"..-."},{'G',"--."},{'H',"...."},
  {'I',".."},{'J',".---"},{'K',"-.-"},{'L',".-.."},
  {'M',"--"},{'N',"-."},{'O',"---"},{'P',".--."},
  {'Q',"--.-"},{'R',".-."},{'S',"..."},{'T',"-"},
  {'U',"..-"},{'V',"...-"},{'W',".--"},{'X',"-..-"},
  {'Y',"-.--"},{'Z',"--.."},{'0',"-----"},{'1',".----"},
  {'2',".---"},{'3',"...--"},{'4',"....-"},{'5',"....."},
  {'6',"-...."},{'7',"--..."},{'8',"---.."},{'9',"----."},
  {'/',"-..-."},{'.',".-.-.-"},{'-',"-....-"},{' '," "}
};

void updateAudioLabels() {
  snprintf(audioNames[0], 16, "MUET");
  snprintf(audioNames[1], 16, "CW %dWPM", cwWpm);
  snprintf(audioNames[2], 16, "%d HZ", tone1Freq);
  snprintf(audioNames[3], 16, "%d HZ", tone2Freq);
}

void setTone(int freq) {
  #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,0,0)
    if (freq > 0) ledcWriteTone(PIN_AUDIO, freq);
    else ledcWrite(PIN_AUDIO, 0);
  #else
    if (freq > 0) ledcWriteTone(AUDIO_CH, freq);
    else ledcWrite(AUDIO_CH, 0);
  #endif
}

void applyAudioMode() {
  if (currentAudioMode == 0) setTone(0);
  else if (currentAudioMode == 1) {
    morseIdx = 0; morseTimer = millis();
    morseActive = false; setTone(0);
  }
  else if (currentAudioMode == 2) setTone(tone1Freq);
  else if (currentAudioMode == 3) setTone(tone2Freq);
}

void buildMorseSequence() {
  morseLen = 0;
  morseSeq[0] = '\0';
  for (int i = 0; stationText[i] != '\0'; i++) {
    char c = toupper(stationText[i]);
    if (c == '#') c = ' ';
    if (c == ' ') {
      for (int s = 0; s < 3 && morseLen < 310; s++)
        morseSeq[morseLen++] = ' ';
    } else {
      for (const auto& item : morseTable) {
        if (item.c == c) {
          for (int k = 0; item.code[k] && morseLen < 310; k++)
            morseSeq[morseLen++] = item.code[k];
          if (morseLen < 310) morseSeq[morseLen++] = ' ';
          break;
        }
      }
    }
  }
  for (int s = 0; s < 7 && morseLen < 318; s++)
    morseSeq[morseLen++] = ' ';
  morseSeq[morseLen] = '\0';
  morseIdx = 0;
}

void handleMorseCW() {
  if (currentAudioMode != 1 || morseLen == 0) return;
  unsigned long now = millis();
  if ((long)(now - morseTimer) < 0) return;

  if (morseActive) {
    setTone(0);
    morseActive = false;
    morseTimer += dotMs;
    if (++morseIdx >= morseLen) morseIdx = 0;
  } else {
    char sym = morseSeq[morseIdx];
    if (sym == '.') {
      setTone(cwFreq);
      morseActive = true;
      morseTimer += dotMs;
    } else if (sym == '-') {
      setTone(cwFreq);
      morseActive = true;
      morseTimer += (dotMs * 3);
    } else {
      setTone(0);
      morseTimer += (dotMs * 2);
      if (++morseIdx >= morseLen) morseIdx = 0;
    }
  }
  if ((long)(now - morseTimer) > 500) {
    morseTimer = now;
  }
}
void hLine(int x, int y, int w, uint8_t col) {
  if (w > 0) graphics.fillRect(x, y, w, 1, col);
}

void vLine(int x, int y, int h, uint8_t col) {
  if (h > 0) graphics.fillRect(x, y, 1, h, col);
}

void drawBox(int x, int y, int w, int h, uint8_t col) {
  hLine(x, y, w, col);
  hLine(x, y + h - 1, w, col);
  vLine(x, y, h, col);
  vLine(x + w - 1, y, h, col);
}

const uint8_t font8x8[59][8] = {
  {0,0,0,0,0,0,0,0},{0x18,0x18,0x18,0x18,0x18,0,0x18,0},
  {0x6C,0x6C,0,0,0,0,0,0},{0x36,0x7F,0x36,0x36,0x7F,0x36,0,0},
  {0x0C,0x3E,0x03,0x1E,0x30,0x1F,0x0C,0},{0,0x63,0x30,0x18,0x0C,0x63,0,0},
  {0x1C,0x36,0x1C,0x6E,0x3B,0x33,0x6E,0},{0x06,0x06,0x03,0,0,0,0,0},
  {0x18,0x0C,0x06,0x06,0x06,0x0C,0x18,0},{0x06,0x0C,0x18,0x18,0x18,0x0C,0x06,0},
  {0,0x66,0x3C,0xFF,0x3C,0x66,0,0},{0,0x0C,0x0C,0x3F,0x0C,0x0C,0,0},
  {0,0,0,0,0,0x0C,0x0C,0x06},{0,0,0,0x3F,0,0,0,0},
  {0,0,0,0,0,0x0C,0x0C,0},{0x60,0x30,0x18,0x0C,0x06,0x03,0x01,0},
  {0x3E,0x63,0x73,0x7B,0x6F,0x67,0x3E,0},{0x0C,0x0E,0x0C,0x0C,0x0C,0x0C,0x3F,0},
  {0x1E,0x33,0x30,0x1C,0x06,0x33,0x3F,0},{0x1E,0x33,0x30,0x1C,0x30,0x33,0x1E,0},
  {0x38,0x3C,0x36,0x33,0x7F,0x30,0x78,0},{0x3F,0x03,0x1F,0x30,0x30,0x33,0x1E,0},
  {0x1C,0x06,0x03,0x1F,0x33,0x33,0x1E,0},{0x3F,0x33,0x30,0x18,0x0C,0x0C,0x0C,0},
  {0x1E,0x33,0x33,0x1E,0x33,0x33,0x1E,0},{0x1E,0x33,0x33,0x3E,0x30,0x18,0x0E,0},
  {0,0x0C,0x0C,0,0,0x0C,0x0C,0},{0,0x0C,0x0C,0,0,0x0C,0x0C,0x06},
  {0x18,0x0C,0x06,0x03,0x06,0x0C,0x18,0},{0,0,0x3F,0,0,0x3F,0,0},
  {0x06,0x0C,0x18,0x30,0x18,0x0C,0x06,0},{0x1E,0x33,0x30,0x18,0x0C,0,0x0C,0},
  {0x3E,0x63,0x7B,0x7B,0x7B,0x03,0x1E,0},{0x0C,0x1E,0x33,0x33,0x3F,0x33,0x33,0},
  {0x3F,0x66,0x66,0x3E,0x66,0x66,0x3F,0},{0x3C,0x66,0x03,0x03,0x03,0x66,0x3C,0},
  {0x1F,0x36,0x66,0x66,0x66,0x36,0x1F,0},{0x7F,0x46,0x16,0x1E,0x16,0x46,0x7F,0},
  {0x7F,0x46,0x16,0x1E,0x16,0x06,0x0F,0},{0x3C,0x66,0x03,0x03,0x73,0x66,0x7C,0},
  {0x33,0x33,0x33,0x3F,0x33,0x33,0x33,0},{0x1E,0x0C,0x0C,0x0C,0x0C,0x0C,0x1E,0},
  {0x78,0x30,0x30,0x30,0x33,0x33,0x1E,0},{0x67,0x66,0x36,0x1E,0x36,0x66,0x67,0},
  {0x0F,0x06,0x06,0x06,0x46,0x66,0x7F,0},{0x63,0x77,0x7F,0x7F,0x6B,0x63,0x63,0},
  {0x63,0x67,0x6F,0x7B,0x73,0x63,0x63,0},{0x1C,0x36,0x63,0x63,0x63,0x36,0x1C,0},
  {0x3F,0x66,0x66,0x3E,0x06,0x06,0x0F,0},{0x1E,0x33,0x33,0x33,0x3B,0x1E,0x38,0},
  {0x3F,0x66,0x66,0x3E,0x36,0x66,0x67,0},{0x1E,0x33,0x07,0x0E,0x38,0x33,0x1E,0},
  {0x3F,0x2D,0x0C,0x0C,0x0C,0x0C,0x1E,0},{0x33,0x33,0x33,0x33,0x33,0x33,0x3F,0},
  {0x33,0x33,0x33,0x33,0x33,0x1E,0x0C,0},{0x63,0x63,0x63,0x6B,0x7F,0x77,0x63,0},
  {0x63,0x63,0x36,0x1C,0x1C,0x36,0x63,0},{0x33,0x33,0x33,0x1E,0x0C,0x0C,0x1E,0},
  {0x7F,0x61,0x30,0x18,0x0C,0x43,0x7F,0}
};

void drawText(int x, int y, const char* s,
              uint8_t col, int sc) {
  for (int i = 0; s[i] != '\0'; i++) {
    char c = toupper(s[i]);
    int idx = (c >= 32 && c <= 90) ? (c - 32) : 0;
    for (int r = 0; r < 8; r++) {
      uint8_t row = font8x8[idx][r];
      for (int bit = 0; bit < 8; bit++) {
        if (row & (1 << bit))
          graphics.fillRect(
            x + (i * 8 + bit) * sc,
            y + r * sc, sc, sc, col);
      }
    }
  }
}

void drawGrid(int step, uint8_t bg, uint8_t fg, bool cr) {
  graphics.fillRect(0, 0, XRES, YRES, bg);
  for (int y = 0; y < YRES; y += step)
    hLine(0, y, XRES, fg);
  hLine(0, YRES - 1, XRES, fg);
  for (int x = 0; x < XRES; x += step)
    vLine(x, 0, YRES, fg);
  vLine(XRES - 1, 0, YRES, fg);
  if (cr) {
    hLine(0, YRES / 2, XRES, C_RED);
    vLine(XRES / 2, 0, YRES, C_RED);
  }
}

void drawPM5544(bool wide169) {
  drawGrid(21, C_GRAY, C_WHITE, false);
  for (int x = 0; x < XRES; x += 21) {
    uint8_t c = ((x / 21) % 2 == 0) ? C_WHITE : C_BLACK;
    graphics.fillRect(x, 0, 21, 6, c);
    graphics.fillRect(x, YRES - 6, 21, 6, c);
  }
  for (int y = 0; y < YRES; y += 20) {
    uint8_t c = ((y / 20) % 2 == 0) ? C_WHITE : C_BLACK;
    graphics.fillRect(0, y, 7, 20, c);
    graphics.fillRect(XRES - 7, y, 7, 20, c);
  }
  int cx = XRES / 2, cy = YRES / 2, r = 96;
  float sc = wide169 ? 0.78f : 1.05f;
  const uint8_t ebu[6] = {
    C_YELLOW, C_CYAN, C_GREEN, C_MAGENTA, C_RED, C_BLUE
  };
  for (int y = cy - r; y <= cy + r; y++) {
    int dy = y - cy;
    int hw = (int)(sqrt((float)(r * r - dy * dy)) * sc);
    int x0 = max(0, cx - hw);
    int x1 = min(XRES - 1, cx + hw);
    int sp = x1 - x0 + 1;
    if (y < cy - 52) {
      hLine(x0, y, sp, C_WHITE);
      int bw = (int)(28 * sc);
      hLine(cx - bw, y, bw * 2, C_BLACK);
    } else if (y < cy - 22) {
      for (int i = 0; i < 6; i++)
        hLine(x0 + (i * sp) / 6, y, sp / 6 + 1, ebu[i]);
    } else if (y < cy + 8) {
      for (int i = 0; i < 12; i++)
        hLine(x0 + (i * sp) / 12, y, sp / 12 + 1,
              (i % 2 == 0) ? C_WHITE : C_BLACK);
    } else if (y < cy + 36) {
      for (int i = 0; i < 6; i++)
        hLine(x0 + (i * sp) / 6, y, sp / 6 + 1,
              (uint8_t)((i * 15) / 5));
    } else if (y < cy + 62) {
      hLine(x0, y, sp, C_YELLOW);
      int rw = (int)(18 * sc);
      hLine(cx - rw, y, rw * 2, C_RED);
    } else {
      hLine(x0, y, sp, C_BLACK);
      int ww = (int)(24 * sc);
      hLine(cx - ww, y, ww * 2, C_WHITE);
    }
    hLine(x0, y, 2, C_WHITE);
    hLine(x1 - 1, y, 2, C_WHITE);
  }
  graphics.fillRect(cx - 24, cy - 1, 49, 3, C_WHITE);
  graphics.fillRect(cx - 1, cy - 22, 3, 45, C_WHITE);
}
void drawSMPTE() {
  const uint8_t topC[7] = {
    C_LTGRAY, C_YELLOW, C_CYAN, C_GREEN,
    C_MAGENTA, C_RED, C_BLUE
  };
  const uint8_t midC[7] = {
    C_BLUE, C_BLACK, C_MAGENTA, C_BLACK,
    C_CYAN, C_BLACK, C_LTGRAY
  };
  int tH = (YRES * 2) / 3, mH = tH + (YRES / 12);
  for (int i = 0; i < 7; i++) {
    int x0 = (i * XRES) / 7;
    int w = ((i + 1) * XRES) / 7 - x0;
    graphics.fillRect(x0, 0, w, tH, topC[i]);
    graphics.fillRect(x0, tH, w, mH - tH, midC[i]);
  }
  int bH = YRES - mH;
  graphics.fillRect(0, mH, XRES / 4, bH, C_DKGRAY);
  graphics.fillRect(XRES / 4, mH, XRES / 4, bH, C_WHITE);
  graphics.fillRect(XRES / 2, mH, XRES / 4, bH, C_GRAY);
  graphics.fillRect((XRES * 3) / 4, mH, XRES / 4, bH, C_BLACK);
}

void drawEBU() {
  const uint8_t cols[8] = {
    C_WHITE, C_YELLOW, C_CYAN, C_GREEN,
    C_MAGENTA, C_RED, C_BLUE, C_BLACK
  };
  for (int i = 0; i < 8; i++) {
    int x0 = (i * XRES) / 8;
    int w = ((i + 1) * XRES) / 8 - x0;
    graphics.fillRect(x0, 0, w, YRES, cols[i]);
  }
}

void drawFuBK(bool palPlus) {
  drawGrid(21, C_GRAY, C_WHITE, true);
  const uint8_t cols[8] = {
    C_WHITE, C_YELLOW, C_CYAN, C_GREEN,
    C_MAGENTA, C_RED, C_BLUE, C_BLACK
  };
  for (int i = 0; i < 8; i++) {
    int x0 = 42 + (i * (XRES - 84)) / 8;
    int w = 42 + ((i + 1) * (XRES - 84)) / 8 - x0;
    graphics.fillRect(x0, 16, w, 32, cols[i]);
  }
  for (int i = 0; i < 16; i++) {
    int x0 = 42 + (i * (XRES - 84)) / 16;
    int w = 42 + ((i + 1) * (XRES - 84)) / 16 - x0;
    graphics.fillRect(x0, YRES - 48, w, 32, (uint8_t)i);
  }
  int cx = XRES / 2, cy = YRES / 2, r = 74;
  float sc = palPlus ? 0.78f : 1.05f;
  for (int y = cy - r; y <= cy + r; y++) {
    int dy = y - cy;
    int hw = (int)(sqrt((float)(r * r - dy * dy)) * sc);
    hLine(cx - hw, y, 2, C_WHITE);
    hLine(cx + hw - 1, y, 2, C_WHITE);
  }
  if (palPlus) {
    graphics.fillRect(8, 56, 20, YRES - 112, C_BLACK);
    graphics.fillRect(XRES - 28, 56, 20, YRES - 112, C_BLACK);
  }
}

void drawDots(uint8_t bg, uint8_t dot) {
  graphics.fillRect(0, 0, XRES, YRES, bg);
  for (int y = 10; y < YRES; y += 20)
    for (int x = 10; x < XRES; x += 21)
      graphics.fillRect(x, y, 2, 2, dot);
}

void drawGrayRamp() {
  for (int i = 0; i < 16; i++) {
    int x0 = (i * XRES) / 16;
    int w = ((i + 1) * XRES) / 16 - x0;
    graphics.fillRect(x0, 0, w, YRES, (uint8_t)i);
  }
}

void drawOverlayText() {
  if (!showTextOverlay || stationText[0] == '\0') return;
  char lines[6][32];
  int cnt = 0, len = 0, maxL = 0;
  for (int i = 0; ; i++) {
    char c = stationText[i];
    if (c == '#' || c == '\0') {
      lines[cnt][len] = '\0';
      if (len > maxL) maxL = len;
      cnt++;
      len = 0;
      if (c == '\0' || cnt >= 6) break;
    } else if (len < 30) {
      lines[cnt][len++] = c;
    }
  }
  int sc = (maxL > 18) ? 1 : 2;
  int cw = 8 * sc, lh = (8 * sc) + 4;
  int bw = min(XRES - 12, (maxL * cw) + 14);
  int bh = (cnt * lh) + 8;
  int bx = (XRES - bw) / 2, by = (YRES - bh) / 2;

  uint8_t txtCol = C_WHITE;
  if (currentMire == 1) {
    txtCol = C_BLACK;
  } else if (currentMire > 1) {
    graphics.fillRect(bx, by, bw, bh, C_BLACK);
    drawBox(bx, by, bw, bh, C_WHITE);
  }

  for (int i = 0; i < cnt; i++) {
    int lw = strlen(lines[i]) * cw;
    int px = max(6, (XRES - lw) / 2);
    drawText(px, by + 5 + (i * lh), lines[i], txtCol, sc);
  }
}

void handleButtons() {
  unsigned long now = millis();
  bool st = digitalRead(BTN_MIRE);
  if (st == LOW && btnMireLast == HIGH) {
    btnMireTime = now;
    btnMireLongDone = false;
  } else if (st == LOW && !btnMireLongDone &&
             (now - btnMireTime >= LONG_MS)) {
    btnMireLongDone = true;
    showTextOverlay = !showTextOverlay;
    preferences.putBool("overlay", showTextOverlay);
    lastMireBtn = now;
    mireOsdVisible = true;
    textOsdMode = true;
    needRedraw = true;
  } else if (st == HIGH && btnMireLast == LOW) {
    if (!btnMireLongDone && (now - btnMireTime > 40)) {
      currentMire = (currentMire + 1) % TOTAL_MIRES;
      preferences.putInt("mire", currentMire);
      lastMireBtn = now;
      mireOsdVisible = true;
      textOsdMode = false;
      needRedraw = true;
    }
  }
  btnMireLast = st;

  if (mireOsdVisible && (now - lastMireBtn >= 2000)) {
    mireOsdVisible = false;
    needRedraw = true;
  }

  if (digitalRead(BTN_AUDIO) == LOW &&
      (now - lastAudioBtn > DEBOUNCE_MS)) {
    lastAudioBtn = now;
    currentAudioMode =
      (currentAudioMode + 1) % TOTAL_AUDIO_MODES;
    preferences.putInt("audio", currentAudioMode);
    applyAudioMode();
    audioOsdVisible = true;
    needRedraw = true;
  }
  if (audioOsdVisible && (now - lastAudioBtn >= 2000)) {
    audioOsdVisible = false;
    needRedraw = true;
  }
}

void handleSerial() {
  if (Serial.available() <= 0) return;
  String in = Serial.readStringUntil('\n');
  in.trim();
  if (in.length() == 0) return;

  if (in == "GET") {
    Serial.printf(
      "CFG:%d|%d|%d|%d|%d|%d|%d|%s\n",
      currentMire, showTextOverlay ? 1 : 0,
      cwFreq, cwWpm, tone1Freq, tone2Freq,
      currentAudioMode, stationText
    );
    return;
  }
  if (in.startsWith("MIRE=")) {

    currentMire = constrain(
      in.substring(5).toInt(), 0, TOTAL_MIRES - 1);
    preferences.putInt("mire", currentMire);
    needRedraw = true;
  } else if (in.startsWith("AUDIO=")) {
    currentAudioMode = constrain(
      in.substring(6).toInt(), 0, TOTAL_AUDIO_MODES - 1);
    preferences.putInt("audio", currentAudioMode);
    applyAudioMode();
    needRedraw = true;
  } else if (in.startsWith("OVL=")) {
    showTextOverlay = (in.substring(4).toInt() == 1);
    preferences.putBool("overlay", showTextOverlay);
    needRedraw = true;
  } else if (in.startsWith("CWF=")) {
    cwFreq = constrain(in.substring(4).toInt(), 300, 2000);
    preferences.putInt("cwf", cwFreq);
  } else if (in.startsWith("WPM=")) {
    cwWpm = constrain(in.substring(4).toInt(), 5, 40);
    dotMs = 1200 / cwWpm;
    preferences.putInt("wpm", cwWpm);
    updateAudioLabels();
    needRedraw = true;
  } else if (in.startsWith("T1=")) {
    tone1Freq = constrain(
      in.substring(3).toInt(), 100, 3000);
    preferences.putInt("t1", tone1Freq);
    updateAudioLabels();
    applyAudioMode();
    needRedraw = true;
  } else if (in.startsWith("T2=")) {
    tone2Freq = constrain(
      in.substring(3).toInt(), 100, 3000);
    preferences.putInt("t2", tone2Freq);
    updateAudioLabels();
    applyAudioMode();
    needRedraw = true;
  } else if (in.startsWith("TXT=")) {
    in.substring(4).toCharArray(
      stationText, sizeof(stationText));
    preferences.putString("text", stationText);
    buildMorseSequence();
    needRedraw = true;
  } else {
    in.toCharArray(stationText, sizeof(stationText));
    preferences.putString("text", stationText);
    buildMorseSequence();
    needRedraw = true;
  }
  Serial.println("OK");
}

void setup() {
  Serial.begin(115200);

  preferences.begin("atv_gen", false);
  String saved = preferences.getString(
    "text", DEFAULT_TEXT);
  saved.toCharArray(stationText, sizeof(stationText));

  if (FORCE_DEFAULTS_ON_BOOT) {
    currentMire = DEFAULT_MIRE % TOTAL_MIRES;
    currentAudioMode =
      DEFAULT_AUDIO_MODE % TOTAL_AUDIO_MODES;
    cwFreq = CW_TONE_FREQ;
    cwWpm = CW_SPEED_WPM;
    tone1Freq = TONE_1_FREQ;
    tone2Freq = TONE_2_FREQ;
  } else {
    currentMire = preferences.getInt(
      "mire", DEFAULT_MIRE) % TOTAL_MIRES;
    currentAudioMode = preferences.getInt(
      "audio", DEFAULT_AUDIO_MODE) % TOTAL_AUDIO_MODES;
    cwFreq = preferences.getInt("cwf", CW_TONE_FREQ);
    cwWpm = preferences.getInt("wpm", CW_SPEED_WPM);
    tone1Freq = preferences.getInt("t1", TONE_1_FREQ);
    tone2Freq = preferences.getInt("t2", TONE_2_FREQ);
  }
  dotMs = 1200 / max(5, cwWpm);
  showTextOverlay =
    preferences.getBool("overlay", true);

  updateAudioLabels();

  #if ESP_ARDUINO_VERSION >= ESP_ARDUINO_VERSION_VAL(3,0,0)
    ledcAttach(PIN_AUDIO, 1000, AUDIO_RES);
    ledcWrite(PIN_AUDIO, 0);
  #else
    ledcSetup(AUDIO_CH, 1000, AUDIO_RES);
    ledcAttachPin(PIN_AUDIO, AUDIO_CH);
    ledcWrite(AUDIO_CH, 0);
  #endif

  composite.init();
  graphics.init();

  pinMode(BTN_MIRE, INPUT_PULLUP);
  pinMode(BTN_AUDIO, INPUT_PULLUP);

  buildMorseSequence();
  applyAudioMode();
  needRedraw = true;
}

void loop() {
  handleSerial();
  handleButtons();
  handleMorseCW();

  if (needRedraw) {
    graphics.begin(0);
    switch (currentMire) {
      case 0: graphics.fillRect(0,0,XRES,YRES,C_BLACK); break;
      case 1: graphics.fillRect(0,0,XRES,YRES,C_WHITE); break;
      case 2: drawPM5544(false); break;
      case 3: drawPM5544(true); break;
      case 4: drawSMPTE(); break;
      case 5: drawEBU(); break;
      case 6: drawFuBK(false); break;
      case 7: drawFuBK(true); break;
      case 8: drawDots(C_BLACK, C_WHITE); break;
      case 9: drawDots(C_WHITE, C_BLACK); break;
      case 10: drawGrayRamp(); break;
    }
    drawOverlayText();

    if (mireOsdVisible) {
      graphics.fillRect(10, 218, 130, 14, C_BLUE);
      if (textOsdMode) {
        drawText(14, 221,
          showTextOverlay ? "TEXTE: ON" : "TEXTE: OFF",
          C_WHITE, 1);
      } else {
        drawText(14, 221, mireNames[currentMire],
                 C_WHITE, 1);
      }
    }

    if (audioOsdVisible) {
      graphics.fillRect(190, 218, 136, 14, C_BLUE);
      drawText(194, 221, audioNames[currentAudioMode],
               C_WHITE, 1);
    }

    graphics.end();
    composite.sendFrameHalfResolution(&graphics.frame);
    needRedraw = false;
  }
}
