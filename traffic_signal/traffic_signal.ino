// Catarman INT-01: sensor-controlled traffic signal with an OLED status screen, two HC-SR04s and a water sensor
#include <Wire.h>
#include <U8g2lib.h>
U8G2_SH1106_128X64_NONAME_F_HW_I2C oled(U8G2_R0, U8X8_PIN_NONE, 22, 21);  // OLED 1: traffic, 1.3" SH1106
// OLED 2: sensors. Software I2C: it answered on Wire1 but stayed dark. Pins not 16/17: on some boards they are PSRAM.
U8G2_SSD1306_128X64_NONAME_F_SW_I2C oled2(U8G2_R0, /*clock=*/19, /*data=*/23, U8X8_PIN_NONE);

// Each ECHO goes through its own 1k/2k divider
const int TRIG[] = {5, 33}, ECHO[] = {18, 32}, WATER = 34;
const int SHOW_CM = 50, CAR_CM = 10;
// shortcut: 700 = the highest dip seen so far, recalibrate in the final cup
const int WET = 150, FULL = 700;

// Roads: 0 = N-S (NW + SE lamps, Sonic 1), 1 = E-W (NE + SW lamps, Sonic 2). Lamp pins: red, yellow, green.
const int LAMP[2][3] = {{27, 26, 25}, {13, 12, 14}};
// Timings from the build-guide artifact: 10 s green max, 3 s yellow, 2 s all-red,
// flood = 5 s wet to enter Flashing Amber, 30 s dry to leave it.
const unsigned long GREEN_MAX = 10000, GAP_MS = 3000, YELLOW_MS = 3000, RED_MS = 2000;
const unsigned long FLOOD_IN_MS = 5000, FLOOD_OUT_MS = 30000;

// L2 presence with gap-out: green ends 3 s after the green road's last car, never past 10 s.
// lastCarMs = ms into the green when that road last saw a car (0 = none yet). A failed sonic drops to L3 fixed timer.
constexpr unsigned long gapOutEnd(unsigned long lastCarMs, bool faulted) {
  return faulted || lastCarMs + GAP_MS > GREEN_MAX ? GREEN_MAX : lastCarMs + GAP_MS;
}
static_assert(gapOutEnd(0, false) == 3000, "no car on the green road: gap out after 3 s");
static_assert(gapOutEnd(5000, false) == 8000, "each car pushes the end 3 s past it");
static_assert(gapOutEnd(9000, false) == GREEN_MAX, "never longer than 10 s");
static_assert(gapOutEnd(0, true) == GREEN_MAX, "sensor fault: fixed 10 s timer");

enum State { ALL_RED, GREEN, YELLOW, FLOOD };
const char *STATE_NAME[] = {"ALL_RED", "GREEN", "YELLOW", "FLOOD"};
int state = ALL_RED, road = 0;  // road = the one that has, or is about to get, the green
unsigned long stateStart = 0;
int cycles = 0;  // completed green phases, shown on OLED 1

bool car[2] = {false, false}, flooded = false;
unsigned long lastCar[2] = {0, 0}, lastEcho[2] = {0, 0}, wetSince = 0, drySince = 0;

float hist[2][3] = {{-1, -1, -1}, {-1, -1, -1}};  // last three readings, -1 = no echo
float dist[2] = {-1, -1};
int water = 0, turn = 0, hi = 0;
bool shown[2] = {false, false};
unsigned long nextLog = 0, nextDraw = 0;

// A sensor that stops replying puts the signal on the L3 fixed timer
bool fault(int i) { return millis() - lastEcho[i] > 3000; }
int level() { return state == FLOOD ? 4 : fault(0) || fault(1) ? 3 : 2; }

// When the current green ends, in ms after it started
unsigned long greenEnd() {
  unsigned long seen = lastCar[road] > stateStart ? lastCar[road] - stateStart : 0;
  return gapOutEnd(seen, fault(0) || fault(1));
}

// 0 red, 1 yellow, 2 green, -1 dark. Only `road` can ever be non-red; flood flashes amber on both.
int colorOf(int r) {
  if (state == FLOOD) return (millis() - stateStart) / 500 % 2 ? -1 : 1;
  if (r != road) return 0;
  return state == GREEN ? 2 : state == YELLOW ? 1 : 0;
}

void setLamps() {
  int want[] = {colorOf(0), colorOf(1)};
  for (int on = 0; on < 2; on++)  // everything off first, then on
    for (int r = 0; r < 2; r++)
      for (int c = 0; c < 3; c++)
        if ((c == want[r]) == on) digitalWrite(LAMP[r][c], on);
}

void go(int next) {
  state = next;
  if (next == GREEN) cycles++;
  stateStart = millis();
  Serial.printf("STATE %s road=%s car1=%d car2=%d\n", STATE_NAME[state], road ? "E-W" : "N-S", car[0], car[1]);
}

void runSignal() {
  if (flooded && state != FLOOD) go(FLOOD);  // L4 overrides everything at once
  unsigned long ms = millis() - stateStart;
  switch (state) {
    case ALL_RED:
      if (ms >= RED_MS) go(GREEN);
      break;
    case GREEN:
      if (ms >= greenEnd()) go(YELLOW);
      break;
    case YELLOW:
      if (ms >= YELLOW_MS) {
        road = !road;
        go(ALL_RED);
      }
      break;
    case FLOOD:
      if (!flooded) go(ALL_RED);
      break;
  }
  setLamps();
}

void checkFlood(bool wet) {  // 5 s wet enters the flood mode, 30 s dry leaves it
  unsigned long now = millis();
  if (wet) drySince = now;
  else wetSince = now;
  if (!flooded && now - wetSince >= FLOOD_IN_MS) flooded = true;
  if (flooded && now - drySince >= FLOOD_OUT_MS) flooded = false;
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
  unsigned long now = millis();
  if (dist[i] >= 0) lastEcho[i] = now;
  if (dist[i] >= 0 && dist[i] <= CAR_CM) lastCar[i] = now, car[i] = true;
  else if (now - lastCar[i] > 1000) car[i] = false;  // ride out short dropouts
}

void right(U8G2 &d, const char *s, int x, int y) { d.drawStr(x - d.getStrWidth(s), y, s); }
void center(U8G2 &d, const char *s, int x, int y) { d.drawStr(x - d.getStrWidth(s) / 2, y, s); }

void header(U8G2 &d, const char *title) {
  d.clearBuffer();
  d.setFont(u8g2_font_5x7_tr);
  d.drawBox(0, 0, 128, 10);
  d.setDrawColor(0);
  d.drawStr(2, 8, title);
  right(d, flooded ? "ALERT" : fault(0) || fault(1) ? "CHECK" : "OK", 126, 8);
  d.setDrawColor(1);
}

bool blink() { return millis() / 400 % 2; }

// One health tile; a problem tile flashes inverted
void tile(int i, const char *label, const char *value, bool bad) {
  int x = i * 32;
  bool fill = bad && blink();
  if (fill) oled.drawRBox(x, 12, 31, 21, 3);
  else oled.drawRFrame(x, 12, 31, 21, 3);
  oled.setDrawColor(!fill);
  center(oled, label, x + 15, 20);
  center(oled, value, x + 15, 30);
  oled.setDrawColor(1);
}

void miniLight(int x, const char *name, int c) {  // red, yellow, green dots in a row
  oled.drawStr(x, 43, name);
  for (int i = 0; i < 3; i++)
    if (i == c) oled.drawDisc(x + 22 + i * 8, 40, 3);
    else oled.drawCircle(x + 22 + i * 8, 40, 3);
}

void drawSystem(int pct) {
  char s[24];
  header(oled, "SYSTEM MONITOR");
  if (blink()) {  // heartbeat: the program is alive
    oled.setDrawColor(0);
    oled.drawDisc(82, 4, 2);
    oled.drawDisc(86, 4, 2);
    oled.drawTriangle(80, 5, 89, 5, 84, 9);
    oled.setDrawColor(1);
  }

  for (int i = 0; i < 2; i++) tile(i, i ? "SON 2" : "SON 1", fault(i) ? "ERR" : car[i] ? "CAR" : "OK", fault(i));
  if (pct == 0) strcpy(s, "DRY");
  else snprintf(s, sizeof s, "%d%%", pct);
  tile(2, "WATER", flooded ? "FLOOD" : s, flooded);
  const char *MODE[] = {"", "", "L2 SNS", "L3 FIX", "L4 FLD"};
  tile(3, "MODE", MODE[level()], level() != 2);

  miniLight(0, "N-S", colorOf(0));
  miniLight(52, "E-W", colorOf(1));
  unsigned long ms = millis() - stateStart;
  unsigned long limit = state == GREEN ? greenEnd() : state == YELLOW ? YELLOW_MS : RED_MS;
  if (state == FLOOD) strcpy(s, "--");
  else snprintf(s, sizeof s, "%lus", ms < limit ? (limit - ms + 999) / 1000 : 0);
  right(oled, s, 128, 43);

  oled.drawHLine(0, 47, 128);
  snprintf(s, sizeof s, "CHIP %.0fC", temperatureRead());
  oled.drawStr(0, 55, s);
  snprintf(s, sizeof s, "RAM %uK", ESP.getFreeHeap() / 1024);
  right(oled, s, 128, 55);
  unsigned long up = millis() / 1000;
  snprintf(s, sizeof s, "UP %02lu:%02lu:%02lu", up / 3600, up / 60 % 60, up % 60);
  oled.drawStr(0, 63, s);
  snprintf(s, sizeof s, "CYCLE %d", cycles);
  right(oled, s, 128, 63);
  oled.sendBuffer();
}

void carIcon(U8G2 &d, int x, int y) {  // y = top
  d.drawBox(x + 3, y, 7, 3);
  d.drawRBox(x, y + 3, 14, 5, 1);
  d.drawDisc(x + 3, y + 8, 1);
  d.drawDisc(x + 10, y + 8, 1);
}

void drawSensors(int pct) {
  char s[24];
  header(oled2, "SENSORS");
  for (int i = 0; i < 2; i++) {
    int y = 14 + i * 14;  // top of the row
    oled2.drawStr(0, y + 7, i ? "E-W" : "N-S");
    oled2.drawFrame(18, y, 56, 9);  // fuller bar = closer object
    bool seen = !fault(i) && dist[i] >= 0 && dist[i] <= SHOW_CM;
    if (seen) oled2.drawBox(20, y + 2, (SHOW_CM - dist[i]) * 52 / SHOW_CM, 5);
    if (fault(i)) strcpy(s, "ERR");
    else if (!seen) strcpy(s, "--");
    else snprintf(s, sizeof s, "%.0fcm", dist[i]);
    if (car[i] && !fault(i)) carIcon(oled2, 82, y);
    else right(oled2, s, 98, y + 7);
  }

  // Water cup that fills up; it blinks when the road is flooded
  oled2.drawLine(104, 14, 107, 60);
  oled2.drawLine(124, 14, 121, 60);
  oled2.drawHLine(107, 60, 15);
  int h = pct * 44 / 100;
  if (h && !(flooded && !blink())) oled2.drawBox(107, 60 - h, 15, h);

  oled2.setFont(u8g2_font_helvB10_tr);
  if (pct == 0) strcpy(s, "DRY");
  else snprintf(s, sizeof s, "%d%%", pct);
  oled2.drawStr(0, 54, flooded ? "FLOOD" : "WATER");
  right(oled2, s, 98, 54);
  oled2.setFont(u8g2_font_5x7_tr);
  unsigned long up = millis() / 1000;
  snprintf(s, sizeof s, "UP %02lu:%02lu:%02lu", up / 3600, up / 60 % 60, up % 60);
  oled2.drawStr(0, 63, s);
  oled2.sendBuffer();
}

// One frame of the start-up animation: a light goes red, yellow, green, the name types itself, and a car drives off
// typed = draw only the first n characters of s, centred on x 74
void typed(U8G2 &d, const char *s, int n, int y) {
  char buf[24];
  snprintf(buf, sizeof buf, "%.*s", constrain(n, 0, (int)strlen(s)), s);
  d.drawStr(74 - d.getStrWidth(s) / 2, y, buf);
}

// team = a line typed above the name (the big OLED shows the team), or nullptr
void splashFrame(U8G2 &d, const char *subtitle, int f, const char *team) {
  d.clearBuffer();
  d.drawRFrame(4, 4, 16, 40, 4);
  for (int i = 0; i < 3; i++)
    if (i == min(f / 5, 2)) d.drawDisc(12, 12 + i * 12, 4);
    else d.drawCircle(12, 12 + i * 12, 4);

  if (team) {  // "Team MaPhangHee" then "Catarman", one letter per frame
    d.setFont(u8g2_font_helvB08_tr);
    typed(d, team, f - 4, 13);
    d.setFont(u8g2_font_helvB12_tr);
    typed(d, "Catarman", f - 4 - (int)strlen(team), 30);
    int line = constrain((f - 26) * 8, 0, 84);
    d.drawHLine(74 - line / 2, 34, line);
    d.setFont(u8g2_font_5x7_tr);
    typed(d, subtitle, f - 28, 45);
  } else {
    d.setFont(u8g2_font_helvB12_tr);
    typed(d, "CATARMAN", f - 8, 26);
    int line = constrain((f - 16) * 8, 0, 84);
    d.drawHLine(74 - line / 2, 31, line);
    d.setFont(u8g2_font_5x7_tr);
    typed(d, subtitle, f - 18, 43);
  }

  d.drawHLine(0, 62, 128);  // road
  if (f >= 10) carIcon(d, (f - 10) * 5, 52);  // starts at x 0: U8g2 coordinates cannot be negative
  d.sendBuffer();
}

// Plays the animation on both screens at once, about 2.5 s.
// Frame number comes from the clock, so the slow software-I2C screen skips frames instead of slowing both down.
void splash(bool one, bool two) {
  unsigned long t0 = millis();
  for (int f = 0; f <= 40; f = (millis() - t0) / 50) {
    if (one) splashFrame(oled, "SYSTEM", f, "Team MaPhangHee");
    if (two) splashFrame(oled2, "SENSORS", f, nullptr);
    delay(10);
  }
  delay(400);
}

// Screensaver on OLED 1 after 15 s with no car: the start-up scene on a loop. The car drives laps and stops on red.
const int IDLE_MS = 15000;
unsigned long lastActive = 0;  // last time a car, flood or sensor fault was seen
int carX[2] = {0, 60};

void drawIdle(U8G2 &d, int n) {
  const char *MSG[] = {"DRIVE SAFE!", "NO CARS YET...", "ROAD IS CLEAR", "zzz..."};
  unsigned long t = millis();
  int light = (t / 1000 + n) % 4;  // green, green, yellow, red
  int c = light < 2 ? 2 : light == 2 ? 1 : 0;
  d.clearBuffer();
  d.drawRFrame(4, 4, 16, 40, 4);
  for (int i = 0; i < 3; i++)
    if (i == c) d.drawDisc(12, 12 + i * 12, 4);
    else d.drawCircle(12, 12 + i * 12, 4);

  d.setFont(u8g2_font_helvB08_tr);
  center(d, "Team MaPhangHee", 74, 13);
  d.setFont(u8g2_font_helvB12_tr);
  center(d, "Catarman", 74, 30);
  d.drawHLine(32, 34, 84);
  d.setFont(u8g2_font_5x7_tr);
  center(d, MSG[(t / 3000 + n) % 4], 74, 43);

  d.drawHLine(0, 62, 128);  // road, with lane marks sliding past while the car moves
  for (int x = 128 - carX[n] * 2 % 16; x > 0; x -= 16) d.drawHLine(x, 63, 6);
  if (c != 0) carX[n] = (carX[n] + 3) % 140;  // stop on red
  carIcon(d, carX[n], 52);
  if (c != 0 && t / 400 % 8 == 0) d.drawStr(min(carX[n], 100), 51, "BEEP!");
  d.sendBuffer();
}

bool present(TwoWire &w) {
  w.beginTransmission(0x3C);
  return w.endTransmission() == 0;
}

// Starts any screen that just appeared (animating new ones together), then draws both.
// shortcut: OLED 2 (software I2C) is assumed present, so it is only started at boot; replug needs EN.
void refresh(int pct) {
  bool ok[2] = {present(Wire), true};
  bool fresh[2] = {ok[0] && !shown[0], ok[1] && !shown[1]};
  if (fresh[0]) oled.begin();
  if (fresh[1]) oled2.begin();
  if (fresh[0] || fresh[1]) splash(fresh[0], fresh[1]);
  shown[0] = ok[0];
  shown[1] = ok[1];
  // Screensaver only when nothing needs attention; a car, flood or sensor fault brings the monitor straight back
  if (car[0] || car[1] || flooded || fault(0) || fault(1)) lastActive = millis();
  bool idle = millis() - lastActive > IDLE_MS;
  if (ok[0]) idle ? drawIdle(oled, 0) : drawSystem(pct);
  if (ok[1]) drawSensors(pct);  // OLED 2 always shows live readings
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < 2; i++) {
    pinMode(TRIG[i], OUTPUT);
    digitalWrite(TRIG[i], LOW);
    pinMode(ECHO[i], INPUT);
  }
  for (int c = 0; c < 3; c++) {
    pinMode(LAMP[0][c], OUTPUT);
    pinMode(LAMP[1][c], OUTPUT);
  }
  setLamps();
  delay(300);
  Serial.println("\nTraffic signal starting...");
  Wire.begin(21, 22);
  stateStart = wetSince = drySince = millis();
}

void loop() {
  runSignal();
  readSensor(turn);  // one at a time, so the sensors can't hear each other
  turn = !turn;
  if (!turn) hi = (hi + 1) % 3;
  water = (water * 7 + analogRead(WATER)) / 8;
  int pct = water < WET ? 0 : constrain(water * 100 / FULL, 0, 100);
  checkFlood(pct > 0);

  unsigned long t = millis();
  if (t >= nextDraw) {
    nextDraw = t + 100;
    refresh(pct);
  }
  if (t >= nextLog) {
    nextLog = t + 500;
    Serial.printf("OLED1 %s | OLED2 %s | S1 %.0f | S2 %.0f | water %d (%d%%)\n", shown[0] ? "ok" : "MISSING",
                  shown[1] ? "ok" : "MISSING", dist[0], dist[1], water, pct);
  }
  delay(40);
}
