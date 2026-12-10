# Dino Buddy Status

Date: 08/12/2026

## Current Branch

feature/touch-coordinate-test

## Latest Success

Touchscreen support is working.

Observed output:

Touch X:148 Y:74
Touch X:162 Y:35
Touch X:144 Y:41

## Verified Hardware

- ESP32-S3 Rev 2
- 16 MB Flash
- ST7789 Display
- QMI8658 Accelerometer
- CST816T Touch Controller

## Verified Touch Controller

- Address: 0x15
- SDA: GPIO11
- SCL: GPIO10
- RST: GPIO13
- INT: GPIO14

## Working Features

- Startup greeting
- Dino identity
- Happy mood
- Angry mood
- Sleep mode
- Dizzy mode
- Accelerometer
- Touch coordinate detection

## Next Task

Convert continuous touch reports into single tap events.

Goal:

Touch screen once:

Tap X:123 Y:45

instead of repeated coordinate messages.

After tap detection:

- Happy chirp on tap
- Wake from sleep on tap

## Future Tasks

- Touch gestures
- Petting / hold detection
- ESP-NOW friend discovery
- Friendship system