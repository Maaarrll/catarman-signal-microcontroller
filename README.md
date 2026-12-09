# Catarman Signal Microcontroller

ESP32 (38-pin) code for the Catarman traffic signal diorama.

| Sketch | What it does |
|---|---|
| `traffic_signal/traffic_signal.ino` | Main program: runs the traffic lights and shows a system monitor on two OLEDs |
| `lamp_test.ino` | Lights each lamp one at a time to check the wiring |

Needs the ESP32 board package and the **U8g2** library. Board: **ESP32 Dev Module**. Serial Monitor: **115200** baud.

## Pins

| Part | ESP32 pin |
|---|---|
| NW + SE lamps: green / yellow / red | 25 / 26 / 27 |
| NE + SW lamps: green / yellow / red | 14 / 12 / 13 |
| Sonic 1 (HC-SR04): TRIG / ECHO | 5 / 18 |
| Sonic 2 (HC-SR04): TRIG / ECHO | 33 / 32 |
| OLED 1, system monitor (1.3" SH1106, 128x64): SDA / SCL | 21 / 22 |
| OLED 2, sensors (0.96" SSD1306, 128x64): SDA / SCL | 23 / 19 |
| Water level sensor | 34 |

- Each lamp LED needs its own **220 ohm** resistor.
- Each sonic's **ECHO** must go through a **1k / 2k** voltage divider. It is 5 V and can damage the ESP32.
- Power the OLED and the water sensor from **3.3 V**, and the sonics from **5 V**.

## Breadboard cells

Hold the breadboard with **row a nearest you** and column 1 on the left.

- **Near blue / near red** = the rails beside row a (T- / T+)
- **Far blue / far red** = the rails beside row j (B- / B+)
- Any hole on the named rail works. Blue is ground. Far red is 5 V.

Unplug USB before changing any wire.

### ESP32 and power

| Part | From | To |
|---|---|---|
| ESP32 | 3V3 pin in j30 | 5V pin in j48 |
| Ground | f43 | Near blue |
| Join the grounds | Near blue (T-23) | Far blue (B-23) |
| 5 V | f48 | Far red (B+51) |
| 3.3 V | h30 | a24 |

USB-C points right, away from column 1. The other ESP32 pin row hangs off the board past row j; wires to it use female jumpers. The 9 V battery and MB102 are not connected.

### Lamps

| Lamp | Green | Yellow | Red | Ground |
|---|---|---|---|---|
| NW | a51 | a53 | a55 | Near blue |
| SE | a52 | a54 | a56 | Near blue |
| NE | a58 | a60 | a62 | Near blue |
| SW | a59 | a61 | a63 | Near blue |

| Color | NW + SE jumper | SE link | NE + SW jumper | SW link |
|---|---|---|---|---|
| Green | f38 to j51 | g51 to g52 | f41 to j58 | g58 to g59 |
| Yellow | f39 to j53 | g53 to g54 | f42 to j60 | g60 to g61 |
| Red | f40 to j55 | g55 to g56 | f44 to j62 | g62 to g63 |

220 ohm resistors: row e to row f in columns 51-56 and 58-63.

### Ultrasonic sensors

| Part | Sonic 1 | Sonic 2 |
|---|---|---|
| VCC | Far red | Far red |
| GND | Far blue | Far blue |
| TRIG | ESP32 pin P5 | f37 |
| ECHO | j16 | b28 |
| 1k resistor | g16 to g20 | d28 to d32 |
| 2k resistor | h20 to far blue | a32 to near blue |
| Jumper to ESP32 | f20 to pin P18 | e32 to f36 |

### Water level sensor and OLED

| Water pin | Cell | OLED pin | Cell |
|---|---|---|---|
| + | c24 (3.3 V) | VCC | d24 (3.3 V) |
| - | Near blue | GND | Near blue |
| S | g34 | SDA | ESP32 pin P21 |
| | | SCL | ESP32 pin P22 |

| OLED 2 pin | Cell |
|---|---|
| VCC | e24 (3.3 V) |
| GND | Far blue (B-15) |
| SDA | ESP32 pin P23 (2nd on the hanging row) |
| SCL (may say SCK) | ESP32 pin P19 (8th on the hanging row) |

## How the sensors control the lights

Sonic 1 watches the N-S road and Sonic 2 watches the E-W road. A car is anything within 10 cm. The rules follow the team's build-guide artifact.

| Mode | When | What the lights do |
|---|---|---|
| L2 presence | Both sonics working | Green ends 3 seconds after the last car on the green road (gap-out), and never lasts more than 10 seconds |
| L3 fixed timer | A sonic stops replying | Every green lasts 10 seconds |
| L4 flood | Water touches the sensor for 5 seconds | All lights flash yellow (amber) until the sensor has been dry for 30 seconds |

Every change goes through 3 seconds of yellow, then 2 seconds of all red. The OLEDs only show information; they do not change the lights.

## Known limits

- The water percentage is a rough estimate until it is calibrated in the final cup.
