// Catarman INT-01: traffic signal with an OLED status screen, two HC-SR04s and a water sensor
#include <Wire.h>
#include <U8g2lib.h>
U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, 22, 21);

// Each ECHO goes through its own 1k/2k divider
const int TRIG[] = {5, 33}, ECHO[] = {18, 32}, WATER = 34;
const int SHOW_CM = 50, FLOOD_PCT = 80;
// shortcut: 700 = the highest dip seen so far, recalibrate in the final cup
const int WET = 150, FULL = 700;

// Signal cycle. Colours: 0 red, 1 yellow, 2 green. The two roads are never both non-red.
const int NS[] = {27, 26, 25}, EW[] = {13, 12, 14};
struct Phase { int color[2]; unsigned long ms; };  // color = {N-S, E-W}
const Phase PHASES[] = {{{0, 0}, 2000}, {{2, 0}, 6000}, {{1, 0}, 2000}, {{0, 0}, 2000}, {{0, 2}, 6000}, {{0, 1}, 2000}};
const int NPHASES = sizeof PHASES / sizeof PHASES[0];
int phase = 0;
unsigned long phaseStart = 0;

float hist[2][3] = {{-1, -1, -1}, {-1, -1, -1}};  // last three readings, -1 = no echo
float dist[2] = {-1, -1};
int water = 0, turn = 0, hi = 0;
bool shown = false;
unsigned long nextLog = 0, nextDraw = 0;

void setLamps() {
  const Phase &p = PHASES[phase];
  for (int c = 0; c < 3; c++) {
    if (c != p.color[0]) digitalWrite(NS[c], LOW);
    if (c != p.color[1]) digitalWrite(EW[c], LOW);
  }
  digitalWrite(NS[p.color[0]], HIGH);
  digitalWrite(EW[p.color[1]], HIGH);
}

void runSignal() {
  if (millis() - phaseStart < PHASES[phase].ms) return;
  phase = (phase + 1) % NPHASES;
  phaseStart = millis();
  setLamps();
  Serial.printf("PHASE %d ns=%d ew=%d\n", phase, PHASES[phase].color[0], PHASES[phase].color[1]);
}

// Seconds until this road's light changes colour
int secondsLeft(int road) {
  unsigned long used = millis() - phaseStart, ms = PHASES[phase].ms;
  ms = used < ms ? ms - used : 0;
  for (int i = 1; i < NPHASES; i++) {
    const Phase &p = PHASES[(phase + i) % NPHASES];
    if (p.color[road] != PHASES[phase].color[road]) break;
    ms += p.ms;
  }
  return (ms + 999) / 1000;
}

float median(const float *h) {  // rejects a single bad echo
  return max(min(h[0], h[1]), min(max(h[0], h[1]), h[2]));
}

void readSensor(int i) {
  digitalWrite(TRIG[i], HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG[i], LOW);
  unsigned long us = pulseIn(ECHO[i], HIGH, 30000);
  hist[i][hi] = us > 115 ? us * 0.0343 / 2 : -1;
  dist[i] = median(hist[i]);
}

void right(const char *s, int x, int y) { oled.drawStr(x - oled.getStrWidth(s), y, s); }
void center(const char *s, int x, int y) { oled.drawStr(x - oled.getStrWidth(s) / 2, y, s); }

void row(int i, const char *label, const char *value) {
  int y = 19 + i * 9;
  oled.drawStr(0, y, label);
  right(value, 128, y);
}

void draw(int pct) {
  const char *STATE[] = {"RED", "YELLOW", "GREEN"};
  bool flood = pct >= FLOOD_PCT, fault = dist[0] < 0 || dist[1] < 0;
  char s[24];
  oled.clearBuffer();
  oled.setFont(u8g2_font_5x7_tr);
  oled.drawBox(0, 0, 128, 10);
  oled.setDrawColor(0);
  oled.drawStr(2, 8, "SYSTEM MONITOR");
  right(flood ? "ALERT" : fault ? "CHECK" : "OK", 126, 8);
  oled.setDrawColor(1);

  for (int r = 0; r < 2; r++) {
    snprintf(s, sizeof s, "%s %2ds", STATE[PHASES[phase].color[r]], secondsLeft(r));
    row(r, r ? "E-W LIGHT" : "N-S LIGHT", s);
  }
  for (int i = 0; i < 2; i++) {
    if (dist[i] < 0) strcpy(s, "NO SIGNAL");
    else if (dist[i] > SHOW_CM) strcpy(s, "CLEAR");
    else snprintf(s, sizeof s, "%.0f cm", dist[i]);
    row(2 + i, i ? "SONIC 2" : "SONIC 1", s);
  }
  if (pct == 0) strcpy(s, "DRY");
  else snprintf(s, sizeof s, "%s%d%%", flood ? "HIGH " : "", pct);
  row(4, "WATER", s);
  unsigned long up = millis() / 1000;
  snprintf(s, sizeof s, "%02lu:%02lu:%02lu", up / 3600, up / 60 % 60, up % 60);
  row(5, "UPTIME", s);
  oled.sendBuffer();
}

void splash() {
  oled.clearBuffer();
  oled.setFont(u8g2_font_helvB14_tr);
  center("CATARMAN", 64, 30);
  oled.drawHLine(24, 37, 80);
  oled.setFont(u8g2_font_5x7_tr);
  center("SYSTEM MONITOR", 64, 50);
  oled.sendBuffer();
  delay(1500);
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 2; i++) {
    pinMode(TRIG[i], OUTPUT);
    digitalWrite(TRIG[i], LOW);
    pinMode(ECHO[i], INPUT);
  }
  for (int c = 0; c < 3; c++) {
    pinMode(NS[c], OUTPUT);
    pinMode(EW[c], OUTPUT);
  }
  setLamps();
  delay(300);
  Serial.println("\nTraffic signal starting...");
  Wire.begin(21, 22);
  phaseStart = millis();
}

void loop() {
  runSignal();
  readSensor(turn);  // one at a time, so the sensors can't hear each other
  turn = !turn;
  if (!turn) hi = (hi + 1) % 3;
  water = (water * 7 + analogRead(WATER)) / 8;
  int pct = water < WET ? 0 : constrain(water * 100 / FULL, 0, 100);

  unsigned long t = millis();
  if (t >= nextDraw) {
    nextDraw = t + 100;
    Wire.beginTransmission(0x3C);
    bool ok = Wire.endTransmission() == 0;
    if (ok && !shown) { oled.begin(); splash(); }  // also restarts a screen that was unplugged
    shown = ok;
    if (ok) draw(pct);
  }
  if (t >= nextLog) {
    nextLog = t + 500;
    Serial.printf("OLED %s | S1 %.0f | S2 %.0f | water %d (%d%%)\n", shown ? "ok" : "MISSING", dist[0], dist[1], water, pct);
  }
  delay(40);
}
