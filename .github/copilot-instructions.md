# Dino Buddy Project Instructions

## Project Overview

Dino Buddy is an ESP32-S3-based interactive dinosaur companion for children.

The hardware platform is a Waveshare ESP32-S3-Touch-LCD-1.69.

The project goal is to create two dinosaur companions that:

- Display animated eyes and emotions.
- React to motion using the QMI8658 accelerometer.
- React to touch input.
- Play sounds using the onboard buzzer.
- Develop personalities and emotional states.
- Communicate with each other using ESP-NOW.
- Behave as friendly dinosaur companions rather than technical gadgets.

## Hardware

Board:
- Waveshare ESP32-S3-Touch-LCD-1.69

CPU:
- ESP32-S3 Rev 2
- 240 MHz

Flash:
- 16 MB

PSRAM:
- Not currently detected

Display:
- ST7789
- 240x280

Pins:

```cpp
LCD_DC   = 4
LCD_CS   = 5
LCD_SCK  = 6
LCD_MOSI = 7
LCD_RST  = 8
LCD_BL   = 15

QMI_SDA  = 11
QMI_SCL  = 10

BUZZER   = 42
```

Libraries:
- Arduino_GFX
- QMI8658

## Development Principles

When making changes:

- Preserve existing working functionality.
- Prioritise child-friendly interactions.
- Prefer small incremental changes.
- Keep animations smooth.
- Avoid introducing flicker on the display.
- Avoid blocking delays where possible.
- Keep memory usage reasonable.
- Maintain compatibility with the Waveshare ESP32-S3-Touch-LCD-1.69.

## Current Features

- Animated eyes
- Happy mood
- Angry mood
- Sleep mode
- Dizzy mode
- Motion detection
- Startup greeting
- Dino identity

## Planned Features

v0.3
- Touch interaction

v0.4
- ESP-NOW friend discovery

v0.5
- Friendship meter

v0.6
- Dino personality traits

v1.0
- Two dinos recognise and interact with each other

## Code Quality

Prefer:

- Small functions
- Clear comments
- Minimal duplication
- Separate modules for:
  - Display
  - Mood system
  - ESP-NOW communication
  - Touch handling
  - Sound

When proposing changes, explain the reasoning before generating code.