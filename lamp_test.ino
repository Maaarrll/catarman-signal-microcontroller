// Lamp test for the Catarman Signal Diorama (ESP32 38-pin)
// Lights each lamp one at a time and prints its name to the Serial Monitor (115200 baud),
// then runs all of them together for 2 s. Repeats forever.
//
// N-S heads (NW + SE): Green GPIO25, Yellow GPIO26, Red GPIO27
// E-W heads (NE + SW): Green GPIO14, Yellow GPIO12, Red GPIO13

struct Lamp { int pin; const char *name; };

Lamp lamps[] = {
  {27, "N-S RED    (NW + SE, orange wire)"},
  {26, "N-S YELLOW (NW + SE, white wire)"},
  {25, "N-S GREEN  (NW + SE, gray wire)"},
  {13, "E-W RED    (NE + SW, orange wire)"},
  {12, "E-W YELLOW (NE + SW, white wire)"},
  {14, "E-W GREEN  (NE + SW, gray wire)"},
};
const int N = sizeof(lamps) / sizeof(lamps[0]);

void allOff() {
  for (int i = 0; i < N; i++) digitalWrite(lamps[i].pin, LOW);
}

void setup() {
  Serial.begin(115200);
  for (int i = 0; i < N; i++) {
    pinMode(lamps[i].pin, OUTPUT);
    digitalWrite(lamps[i].pin, LOW);
  }
  delay(500);
  Serial.println();
  Serial.println("Lamp test starting...");
}

void loop() {
  for (int i = 0; i < N; i++) {
    allOff();
    digitalWrite(lamps[i].pin, HIGH);
    Serial.print("ON: ");
    Serial.println(lamps[i].name);
    delay(1500);
  }

  allOff();
  Serial.println("ALL ON");
  for (int i = 0; i < N; i++) digitalWrite(lamps[i].pin, HIGH);
  delay(2000);

  allOff();
  Serial.println("ALL OFF");
  delay(1000);

}
