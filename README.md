# 🤖 Desk Robo

A WiFi-controlled desk robot powered by ESP32 with stepper motors, 
OLED expressions, and a sci-fi web controller UI.

Built by [@rawbotics.io](https://instagram.com/rawbotics.io)

## Features
- WiFi control via browser — no app needed
- Sci-fi dark themed web UI
- D-pad controls — forward, backward, left, right
- Tank-style turning (differential drive)
- Speed control (level 1–10)
- Auto explore mode — wanders randomly
- OLED facial expressions (normal, sleepy, angry, sad, excited, dead)
- Auto blink animation
- Power on/off button

## Hardware
- ESP32 DevKit v1
- 2x 5V stepper motors (28BYJ-48)
- 2x ULN2003 driver boards
- 0.96" SSD1306 OLED display (I2C)

## Wiring

### Motors
| Signal | GPIO |
|--------|------|
| Left IN1–IN4 | 19, 18, 5, 17 |
| Right IN1–IN4 | 16, 4, 2, 15 |

### OLED
| OLED Pin | ESP32 |
|----------|-------|
| VCC | 3.3V |
| GND | GND |
| SDA | GPIO 21 |
| SCL | GPIO 22 |

## Libraries
Install via Arduino Library Manager:
- Adafruit SSD1306
- Adafruit GFX Library

## How to Use
1. Open `desk_robo_v3.ino`
2. Set your WiFi credentials
3. Upload to ESP32
4. Open Serial Monitor — copy the IP address shown
5. Open IP in phone browser on same WiFi
6. Control!

## License
MIT
