// =========================================================
// === PARAMETRES UTILISATEUR (A MODIFIER ICI) ==============
// =========================================================
// 0. Numero de version affiche au demarrage :
const char* FW_VERSION = "V1.0.0";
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
unsigned long bootTime = 0;
bool bootOsdVisible = true;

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

// Palette couleur PAL calibree (0xTeinteLuminosite)
const uint8_t C_BLACK   = 0x01;
const uint8_t C_DKGRAY  = 0x04;
const uint8_t C_GRAY    = 0x08;
const uint8_t C_LTGRAY  = 0x0C;
const uint8_t C_WHITE   = 0x0F;
const uint8_t C_YELLOW  = 0x1A; // 167 deg (Jaune 75%)
const uint8_t C_RED     = 0x35; // 103 deg (Rouge 75%)
const uint8_t C_MAGENTA = 0x57; // 61 deg  (Magenta 75%)
const uint8_t C_BLUE    = 0x84; // 347 deg (Bleu 75%)
const uint8_t C_CYAN    = 0xA8; // 283 deg (Cyan 75%)
const uint8_t C_GREEN   = 0xC6; // 241 deg (Vert 75%)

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
  uint8_t gCol = (fg == C_WHITE) ? 0x0D : fg;
  graphics.fillRect(0, 0, XRES, YRES, bg);
  for (int y = 0; y < YRES; y += step)
    hLine(0, y, XRES, gCol);
  hLine(0, YRES - 1, XRES, gCol);
  for (int x = 0; x < XRES; x += step)
    graphics.fillRect(x, 0, 2, YRES, gCol);
  graphics.fillRect(XRES - 2, 0, 2, YRES, gCol);
  if (cr) {
    hLine(0, YRES / 2, XRES, C_RED);
    graphics.fillRect(XRES / 2, 0, 2, YRES, C_RED);
  }
}

void drawPM5544(bool wide169) {
  // 1. Grille de fond (16x12 carreaux de 21x20 px)
  int stepX = 21, stepY = 20;
  uint8_t gCol = 0x0D;
  graphics.fillRect(0, 0, XRES, YRES, C_GRAY);
  for (int y = 0; y < YRES; y += stepY)
    hLine(0, y, XRES, gCol);
  hLine(0, YRES - 1, XRES, gCol);
  for (int x = 0; x < XRES; x += stepX)
    graphics.fillRect(x, 0, 2, YRES, gCol);
  graphics.fillRect(XRES - 2, 0, 2, YRES, gCol);

  // 2. Creneaux N&B sur les 4 bords exterieurs
  for (int x = 0; x < XRES; x += stepX) {
    uint8_t c = ((x / stepX) % 2 == 0) ? C_WHITE : C_BLACK;
    graphics.fillRect(x, 0, stepX, 7, c);
    graphics.fillRect(x, YRES - 7, stepX, 7, c);
  }
  for (int y = 0; y < YRES; y += stepY) {
    uint8_t c = ((y / stepY) % 2 == 0) ? C_WHITE : C_BLACK;
    graphics.fillRect(0, y, 8, stepY, c);
    graphics.fillRect(XRES - 8, y, 8, stepY, c);
  }

  // 3. Bandes laterales couleur (angles du schema officiel)
  // Gauche : 270 deg (vert-cyan) / 326 deg (bleu-violet)
  //          90 deg (rose) / 146 deg (jaune-ocre)
  graphics.fillRect(42, 20, 14, 100, 0xB8);
  graphics.fillRect(56, 20, 14, 30, 0x78);
  graphics.fillRect(42, 120, 14, 100, 0x48);
  graphics.fillRect(56, 190, 14, 30, 0x28);

  // Droite : 180 deg (vert olive) / 326 deg (bleu-violet)
  //          0 deg (bleu-indigo) / 146 deg (jaune-ocre)
  graphics.fillRect(280, 20, 14, 100, 0xB6);
  graphics.fillRect(266, 20, 14, 30, 0x78);
  graphics.fillRect(280, 120, 14, 100, 0x97);
  graphics.fillRect(266, 190, 14, 30, 0x28);


  // 4. Grand cercle central PM5544
  int cx = XRES / 2, cy = YRES / 2, r = 104;
  float sc = wide169 ? 0.71f : 0.94f;
  const uint8_t ebu[6] = {
    C_YELLOW, C_CYAN, C_GREEN, C_MAGENTA, C_RED, C_BLUE
  };
  const uint8_t grays[6] = {
    0x00, 0x03, 0x06, 0x09, 0x0B, 0x0D
  };

  for (int y = cy - r; y <= cy + r; y++) {
    if (y < 0 || y >= YRES) continue;
    int dy = y - cy;
    int hw = (int)(sqrt((float)(r * r - dy * dy)) * sc);
    int x0 = max(0, cx - hw);
    int x1 = min(XRES - 1, cx + hw);
    int sp = x1 - x0 + 1;

    if (y < cy - 72) {
      // Zone 1 : Blanc avec encoche noire centree
      hLine(x0, y, sp, C_WHITE);
      if (y >= cy - 92 && y < cy - 76) {
        int nw = (int)(32 * sc);
        hLine(cx - nw, y, nw * 2, C_BLACK);
      }
    } else if (y < cy - 58) {
      // Zone 2 : Blanc + epaulements noirs + trait
      hLine(x0, y, sp, C_WHITE);
      int ew = (int)(54 * sc);
      if (x0 < cx - ew)
        hLine(x0, y, (cx - ew) - x0, C_BLACK);
      if (x1 > cx + ew)
        hLine(cx + ew, y, x1 - (cx + ew) + 1, C_BLACK);
      int tx = cx - (int)(44 * sc);
      if (tx >= x0) graphics.fillRect(tx, y, 2, 1, C_BLACK);
    } else if (y < cy - 42) {
      // Zone 3 : Creneaux gris clair / noir
      for (int i = 0; i < 11; i++) {
        int bx0 = x0 + (i * sp) / 11;
        int bx1 = x0 + ((i + 1) * sp) / 11;
        uint8_t cc = (i % 2 == 0) ? C_LTGRAY : C_BLACK;
        hLine(bx0, y, bx1 - bx0, cc);
      }
    } else if (y < cy - 10) {
      // Zone 4 : 6 barres couleur EBU
      for (int i = 0; i < 6; i++) {
        int bx0 = x0 + (i * sp) / 6;
        int bx1 = x0 + ((i + 1) * sp) / 6;
        hLine(bx0, y, bx1 - bx0, ebu[i]);
      }
    } else if (y < cy + 12) {
      // Zone 5 : Bande noire + croix centrale blanche
      hLine(x0, y, sp, C_BLACK);
      if (y >= cy - 1 && y <= cy) {
        hLine(x0, y, sp, C_WHITE);
      } else {
        for (int gx = cx - 90; gx <= cx + 90; gx += 18) {
          if (gx >= x0 && gx <= x1)
            graphics.fillRect(gx, y, 2, 1, C_WHITE);
        }
      }
    } else if (y < cy + 44) {
      // Zone 6 : Multiburst 4 frequences sur fond noir
      hLine(x0, y, sp, C_BLACK);
      int mw = (int)(84 * sc);
      int mx0 = cx - mw, mspan = mw * 2;
      for (int x = 0; x < mspan; x++) {
        int step = (x < mspan / 4) ? 3 :
                   (x < mspan / 2) ? 2 : 1;
        uint8_t mc = ((x / step) % 2 == 0)
                     ? C_WHITE : C_BLACK;
        graphics.fillRect(mx0 + x, y, 1, 1, mc);
      }
    } else if (y < cy + 62) {
      // Zone 7 : Escalier 6 niveaux de gris
      hLine(x0, y, sp, C_WHITE);
      int gw = (int)(72 * sc);
      int gx0 = cx - gw, gspan = gw * 2;
      for (int i = 0; i < 6; i++) {
        int bx0 = gx0 + (i * gspan) / 6;
        int bx1 = gx0 + ((i + 1) * gspan) / 6;
        hLine(bx0, y, bx1 - bx0, grays[i]);
      }
    } else if (y < cy + 82) {
      // Zone 8 : Barre noire sur blanc + repere gauche
      hLine(x0, y, sp, C_WHITE);
      if (y >= cy + 66 && y < cy + 78) {
        int bw = (int)(54 * sc);
        hLine(cx - bw, y, bw * 2, C_BLACK);
        int rx = cx - (int)(46 * sc);
        graphics.fillRect(rx, y, 2, 1, C_WHITE);
      }
    } else {
      // Zone 9 : Bas du cercle Jaune + carre Rouge centre
      hLine(x0, y, sp, C_YELLOW);
      int rw = (int)(12 * sc);
      hLine(cx - rw, y, rw * 2, C_RED);
    }

    // Double barre verticale blanche au centre (zones 4-6)
    if (y >= cy - 26 && y <= cy + 44) {
      hLine(cx - 5, y, 4, C_BLACK);
      hLine(cx + 2, y, 4, C_BLACK);
      hLine(cx - 1, y, 2, C_WHITE);
    }
  }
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

  int tH = 160;
  int mH = 180;
  int bH = YRES - mH;

  for (int i = 0; i < 7; i++) {
    int x0 = (i * XRES) / 7;
    int w = ((i + 1) * XRES) / 7 - x0;
    graphics.fillRect(x0, 0, w, tH, topC[i]);
    graphics.fillRect(x0, tH, w, mH - tH, midC[i]);
  }

  // 1. Trois blocs gauche (0 a 174 px = sur barre Vert)
  graphics.fillRect(0, mH, 58, bH, 0xA1);      // -I bleu-vert
  graphics.fillRect(58, mH, 58, bH, C_WHITE);  // Blanc 100%
  graphics.fillRect(116, mH, 58, bH, 0x62);    // +Q mauve

  // 2. Fond Noir (0%) de 174 a 240 px
  graphics.fillRect(174, mH, 66, bH, 0x01);

  // 3. PLUGE sous barre Rouge (240 a 288 px = 3x16 px)
  graphics.fillRect(240, mH, 16, bH, 0x00);    // Infra-noir
  graphics.fillRect(256, mH, 16, bH, 0x01);    // Noir (0%)
  graphics.fillRect(272, mH, 16, bH, 0x03);    // Noir (+4%)

  // 4. Noir (0%) sous barre Blanc 75% (288 a 336 px)
  graphics.fillRect(288, mH, 48, bH, 0x01);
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
  // 1. Grille anti cross-color (traits 2px, blanc 0x0D)
  int stepX = 21, stepY = 17;
  uint8_t gridCol = 0x0D;
  graphics.fillRect(0, 0, XRES, YRES, C_DKGRAY);
  for (int y = 2; y < YRES; y += stepY)
    hLine(0, y, XRES, gridCol);
  for (int x = 10; x < XRES; x += stepX)
    graphics.fillRect(x, 0, 2, YRES, gridCol);

  // Coordonnees du bloc central (10x10 carreaux)
  int bx = 63, by = 36, bw = 210, bh = 170;
  int cx = XRES / 2, cy = by + (bh / 2);

  // Bande 1 : 8 barres EBU (y: 36 -> 84)
  const uint8_t ebu[8] = {
    C_LTGRAY, C_YELLOW, C_CYAN, C_GREEN,
    C_MAGENTA, C_RED, C_BLUE, C_BLACK
  };
  for (int i = 0; i < 8; i++) {
    int x0 = bx + (i * bw) / 8;
    int x1 = bx + ((i + 1) * bw) / 8;
    graphics.fillRect(x0, by, x1 - x0, 48, ebu[i]);
  }

  // Bande 2 : Escalier 6 niveaux de gris (y: 84 -> 114)
  const uint8_t grays[6] = {
    0x00, 0x04, 0x07, 0x09, 0x0C, 0x0F
  };
  for (int i = 0; i < 6; i++) {
    int x0 = bx + (i * bw) / 6;
    int x1 = bx + ((i + 1) * bw) / 6;
    graphics.fillRect(x0, by + 48, x1 - x0, 30, grays[i]);
  }

  // Fond blanc pour bandes 3 et 4 (y: 114 -> 174)
  graphics.fillRect(bx, by + 78, bw, 60, C_WHITE);

  // Bande 3 : 2 blocs noirs centres (y: 120 -> 134)
  graphics.fillRect(bx + 42, by + 84, 62, 14, C_BLACK);
  graphics.fillRect(bx + 106, by + 84, 62, 14, C_BLACK);

  // Bande 4 : Multiburst + bloc ocre (y: 138 -> 153)
  int my = by + 102, mh = 15;
  graphics.fillRect(bx + 20, my, 170, mh, C_GRAY);
  for (int x = 0; x < 34; x++) {
    uint8_t c = ((x / 3) % 2 == 0) ? C_WHITE : C_BLACK;
    vLine(bx + 26 + x, my, mh, c);
  }
  for (int x = 0; x < 34; x++) {
    uint8_t c = ((x / 2) % 2 == 0) ? C_WHITE : C_BLACK;
    vLine(bx + 64 + x, my, mh, c);
  }
  for (int x = 0; x < 34; x++) {
    uint8_t c = (x % 2 == 0) ? C_WHITE : C_BLACK;
    vLine(bx + 108 + x, my, mh, c);
  }
  // Bloc jaune-ocre a droite du multiburst
  graphics.fillRect(bx + 144, my, 40, mh, 0x2B);

  // Petit triangle noir sous le centre (y: 153 -> 172)
  for (int dy = 0; dy < 16; dy++) {
    int tw = max(1, (16 - dy) / 3);
    hLine(cx, my + mh + dy, tw, C_BLACK);
  }

    // Bande 5 : Degrades R/B et trames (y: 174 -> 206)
  int b5y = by + 138, b5h = 32;
  int gradW = 136;
  for (int x = 0; x < gradW; x++) {
    uint8_t lum = 9 - ((x * 9) / gradW);
    uint8_t colTop = (lum > 1) ? (0x40 | lum) : C_BLACK;
    uint8_t colBot = (lum > 1) ? (0x80 | lum) : C_BLACK;
    vLine(bx + x, b5y, b5h / 2, colTop);
    vLine(bx + x, b5y + b5h / 2, b5h / 2, colBot);
  }
  // Trames fines a droite de la bande 5
  int trX = bx + gradW, trW = bw - gradW;
  for (int y = 0; y < b5h; y++) {
    uint8_t c1 = (y % 2 == 0) ? C_GRAY : C_DKGRAY;
    uint8_t c2 = (y % 2 == 0) ? 0x88 : C_GRAY;
    hLine(trX, b5y + y, trW / 2, c1);
    hLine(trX + trW / 2, b5y + y, trW / 2, c2);
  }

  // Croix centrale blanche
  hLine(bx, by + 76, bw, C_WHITE);
  vLine(cx, by + 48, 90, C_WHITE);

  // Grand cercle blanc par-dessus le tout
  int r = 108;
  float sc = palPlus ? 0.71f : 0.94f;
  for (int y = cy - r; y <= cy + r; y++) {
    if (y < 0 || y >= YRES) continue;
    int dy = y - cy;
    int hw = (int)(sqrt((float)(r * r - dy * dy)) * sc);
    hLine(cx - hw, y, 2, C_WHITE);
    hLine(cx + hw - 1, y, 2, C_WHITE);
  }

  // Repères latéraux si mode FuBK PALplus (16:9)
  //if (palPlus) {
  //  graphics.fillRect(0, 36, 21, 170, C_BLACK);
  //  graphics.fillRect(XRES - 21, 36, 21, 170, C_BLACK);
  //  hLine(0, YRES / 2, 21, C_WHITE);
  //  hLine(XRES - 21, YRES / 2, 21, C_WHITE);
  //}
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
  Serial.println(FW_VERSION);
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
  bootTime = millis();
  bootOsdVisible = true;
  needRedraw = true;
}

void loop() {
  handleSerial();
  handleButtons();
  handleMorseCW();
  if (bootOsdVisible && (millis() - bootTime >= 4500)) {
    bootOsdVisible = false;
    needRedraw = true;
  }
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
    if (bootOsdVisible) {
      int vw = (strlen(FW_VERSION) * 8) + 8;
      graphics.fillRect(24, 20, vw, 14, C_BLUE);
      drawText(28, 23, FW_VERSION, C_WHITE, 1);
    }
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
