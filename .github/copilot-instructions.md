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

Verified Hardware Report

Chip Model:
- ESP32-S3

Chip Revision:
- 2

CPU Frequency:
- 240 MHz

Flash Size:
- 16 MB

PSRAM:
- ESP.getPsramSize() currently reports 0 bytes.
- Verify Arduino board settings before assuming PSRAM is unavailable.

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


## Verified Working

- Display initialisation
- ST7789 rendering
- Animated eyes
- Sleep mode
- Angry mode
- Dizzy mode
- QMI8658 accelerometer
- Buzzer
- Startup greeting screen
- GitHub repository

## Not Yet Implemented

- Touch support
- Persistent settings
- ESP-NOW communication
- Friendship system
- Personality system

## Repository Layout

firmware/
    Desk_Buddy.ino

docs/
    HARDWARE.md

.github/
    copilot-instructions.md

## Development Approach

This project is actively running on real hardware.

Before performing large refactors:

- Preserve known-working functionality.
- Prefer small commits.
- Prefer incremental changes.
- Ensure code remains uploadable through Arduino IDE.
- Explain architectural changes before implementing them.

## Product Vision

This is not intended to be a dashboard.

This project aims to create two dinosaur companions for children.

The primary objective is emotional interaction and personality.

Technical features should support the illusion that the dinosaurs are alive.

## Next Milestone

Implement ESP-NOW discovery.

Two dinos should broadcast their identity periodically.

When another dino is detected:

- Display excitement
- Play a sound
- Enter a friend mood

This is currently the highest-priority feature.