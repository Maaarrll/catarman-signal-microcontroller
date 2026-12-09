# Catarman Signal: guide for Claude

This is a student traffic-light diorama run by an ESP32. Classmates open this project to ask which breadboard cell a wire goes in, or why a part is not working. **`README.md` has every cell, pin and resistor. Read it before answering, and never guess a cell.**

## How to help

- People here are hardware beginners. Keep replies short, use plain words, and give exact cells in a small table.
- Give one step at a time when something is broken, and wait for the result.
- If they ask "what cell", just give the cells.
- If something they see disagrees with the README, believe what they see and ask for a photo. Cells may have moved.
- Before any wiring change, tell them to unplug USB.

## Getting oriented

Hold the breadboard with **row a nearest you** and column 1 on the left.

```
   far red (+) and far blue (-) rails    = B+ / B-
   rows j i h g f                        (the ESP32 is in row j)
   ===== middle gap =====
   rows e d c b a
   near blue (-) and near red (+) rails  = T- / T+
                  YOU
```

- In one column, f-g-h-i-j are joined, and a-b-c-d-e are joined. The two halves are not joined.
- Any hole on the named rail works. The printed rail numbers do not always line up, and some holes are covered by the ESP32.
- The ESP32's row j side is 3V3 (column 30) to 5V (column 48), so column 36 = P32, 37 = P33, 38 = P25, 39 = P26, 40 = P27, 41 = P14, 42 = P12, 43 = GND, 44 = P13.
- Its other row hangs off the board. Counting from the column-1 end: 2nd = P23, 3rd = P22, 6th = P21, 8th = P19, 9th = P18, 10th = P5. Check the label under the board.
- Two OLEDs: OLED 1 (1.3" SH1106, system monitor) on P21/P22, OLED 2 (0.96" SSD1306, sensors) on SDA P23 / SCL P19 with VCC e24 and GND B-15. OLED 2 uses software I2C: after replugging it, press EN.

## Do not damage the ESP32

- Sonic **ECHO is 5 V**. It must go through its 1k / 2k resistors, never straight to the ESP32.
- The **water sensor and OLED use 3.3 V** (column 24), not the far red rail.
- Each lamp LED needs a 220 ohm resistor.
- Leave the ESP32 pins D0-D3, CMD and CLK empty.
- Do not connect the 9 V battery or MB102. That wiring is untested. With the MB102 in, USB power flowed backward into it.
- If the ESP32 keeps restarting, or anything gets hot or smells: unplug USB first, then look for a short.

## Problems we already solved

| Symptom | Cause |
|---|---|
| Several parts fail at once, or sensors drop out | **Loose ground jumper (f43 to near blue). Check this first.** |
| Uploads fail or lamps act strangely after moving the ESP32 | The wrong ESP32 row was in the breadboard. 3V3 must be in j30 and 5V in j48. |
| A sonic is stuck around 80-100 cm whatever is in front of it | ECHO is not reaching the ESP32. The reading is electrical noise, not a bad sensor. Check its resistors and jumper. |
| A sonic says NO SIGNAL | Usually a loose VCC or GND wire. Sonic 1's wires have been loose before. |
| SW red lamp is dark | Its LED was suspected broken, and a replacement is not confirmed. |
| OLED is blank | The loaded program may not use it. Load `traffic_signal`. |
| OLED 2 dark, or log says "OLED2 ok" while it is dark | P16/P17 do not work on this board. SDA/SCL were swapped once; the code now matches the wires. The screen itself works. |
| Water reads wet when dry | Wipe the sensor, then check that its wires do not touch. |

Resistor bands (5-band blue): 220 ohm = red red black black brown. 1k = brown black black brown brown. 2k = red black black brown brown. 100 ohm (brown black black black brown) looks like 1k: do not use it. Two 1k in a row make 2k.

Wire colors: lamps use gray = green, white = yellow, orange = red. Sonics use orange = VCC, white = TRIG, purple = ECHO, brown = GND. Water uses gray = 3.3 V, purple = signal, brown = ground.

## Loading code

- Board: ESP32 Dev Module, at 115200 upload speed. Library: U8g2.
- If it says "Wrong boot mode" or will not connect, try again. If it still fails: hold BOOT, press and release EN, let go of BOOT, then upload.
- The "Core dump data check failed" line at startup is harmless.
- Do not upload without asking. It replaces the program on the ESP32.

## Not finished

- The IR sensor was dropped. Sonic 2 replaced it.
- All four lamps are wired, but not every color has been confirmed.
- The water percentage needs calibrating in the final cup.
