# Catarman Signal Microcontroller

ESP32 (38-pin) code for the Catarman traffic signal diorama.

| Sketch | What it does |
|---|---|
| `traffic_signal/traffic_signal.ino` | Main program: runs the traffic lights and shows a system monitor on the OLED |
| `lamp_test.ino` | Lights each lamp one at a time to check the wiring |

Needs the ESP32 board package and the **U8g2** library. Board: **ESP32 Dev Module**. Serial Monitor: **115200** baud.

## Pins

| Part | ESP32 pin |
|---|---|
| NW + SE lamps: green / yellow / red | 25 / 26 / 27 |
| NE + SW lamps: green / yellow / red | 14 / 12 / 13 |
| Sonic 1 (HC-SR04): TRIG / ECHO | 5 / 18 |
| Sonic 2 (HC-SR04): TRIG / ECHO | 33 / 32 |
| OLED (SSD1306, 128x64): SDA / SCL | 21 / 22 |
| Water level sensor | 34 |

- Each lamp LED needs its own **220 ohm** resistor.
- Each sonic's **ECHO** must go through a **1k / 2k** voltage divider. It is 5 V and can damage the ESP32.
- Power the OLED and the water sensor from **3.3 V**, and the sonics from **5 V**.

## Known limits

- The lights run on a fixed timer. The sensors do not control them yet.
- The water percentage is a rough estimate until it is calibrated in the final cup.
