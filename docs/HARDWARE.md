# Dino Buddy Hardware

## Board
Waveshare ESP32-S3-Touch-LCD-1.69

## MCU
ESP32-S3 Rev 2

## CPU
240 MHz

## Flash
16 MB

## PSRAM
0 MB reported

## Display
ST7789
240x280

## IMU
QMI8658

## Buzzer
GPIO42

## Tested Arduino Settings

Board:
ESP32S3 Dev Module

Port:
COM12

Baud:
115200

## Dino Profile

Edit `DINO_PROFILE` in `firmware/DinoConfig.h` to select `DINO_PROFILE_REX` or
`DINO_PROFILE_SPIKE`. Rex uses soft blue eyes and quick reunion bounces with a
side glance; Spike uses soft green eyes and a larger squash-and-stretch reunion.
Their greeting notes and sparkle timing also follow the selected profile.

## Libraries

Arduino_GFX
QMI8658

## Current Features

- Happy eyes
- Angry eyes
- Sleep mode
- Shake-to-dizzy mode
- ESP-NOW friend discovery (5-second HELLO broadcasts, 20-second missing timeout)
- DinoMail (versioned HELLO/EMOJI/ACK packets; numeric codes 1-6)
- Touchscreen DinoMail menu (hold for 800 ms, tap a message, or tap outside to close)

## DinoMail Stage 1 Test

Both boards must be running the same DinoMail protocol version. Upload the shared
sketch to Rex on COM12 with `DINO_PROFILE_REX`, then select `DINO_PROFILE_SPIKE`
and upload it to Spike on COM13. During this one-at-a-time update, discovery and
DinoMail messages are unavailable between the old and new firmware; communication
resumes after both boards run the updated sketch.

Open each board's Serial Monitor at 115200 baud with a newline line ending. Wait
for `Friend found: <name>`, then enter `emoji 1` through `emoji 6` on either
board. The sender should report an ACK, and the receiving board reacts to the
message code.

## Touchscreen DinoMail Menu

Press and hold the screen for 800 ms to open the six-message grid. Tap an icon
to send that numeric message to the discovered friend; a brief status is shown
before the eyes return. Tap outside the grid to close it. The menu closes after
10 seconds without interaction. Dizzy, reunion, and received-message reactions
take priority over the menu.

## Planned Features

- Friendship system

## Touch Controller

Controller:
- CST816T

Address:
- 0x15

Pins:
- SDA = GPIO11
- SCL = GPIO10
- RST = GPIO13
- INT = GPIO14

Shared I2C Bus:
- CST816T
- QMI8658
- PCF85063

## Verified Shared I2C Bus

GPIO10 = SCL
GPIO11 = SDA

Devices:

- QMI8658 IMU
- CST816T Touch Controller
- PCF85063 RTC

## Touch Controller

Model:
- CST816T

Address:
- 0x15

Reset:
- GPIO13

Interrupt:
- GPIO14