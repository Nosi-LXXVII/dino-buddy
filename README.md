# Dino Buddy

Dino Buddy is an open-source dinosaur companion built around the Waveshare
ESP32-S3-Touch-LCD-1.69. It is designed to feel like a friendly little
character—not a dashboard—with expressive eyes, touch and motion reactions,
playful sounds, and a way for two dinosaurs to find and message each other.

The firmware is shared by **Rex** and **Spike**. Select a profile in
[`firmware/DinoConfig.h`](firmware/DinoConfig.h); the profile changes the
dinosaur's name, eye color, and reunion style without maintaining separate
sketches.

## What it can do

- Animate expressive eyes and respond with happy, angry, sleep, and dizzy moods.
- React to CST816T touch input, including waking from sleep.
- Detect shaking with the QMI8658 accelerometer.
- Discover another Dino Buddy over ESP-NOW without connecting to a router.
- Exchange six numeric DinoMail messages with acknowledgements and duplicate
  suppression.
- Open a six-message touchscreen menu with an 800 ms press, send a message by
  tapping its icon, or tap outside the grid to close it.
- Celebrate a new or returning friend with a non-blocking, profile-specific
  reunion animation and greeting.

## Rex and Spike

| Profile | Identity | Reunion personality |
| --- | --- | --- |
| Rex | Soft blue eyes | Quick bounces, a playful sideways glance, twinkles, and a short two-note greeting |
| Spike | Soft green eyes | Larger squash-and-stretch movement, dramatic twinkles, and a rising three-note greeting |

Angry eyes remain red and dizzy spirals remain green for both profiles.

## DinoMail messages

The touchscreen menu sends these existing message codes:

| Code | Message |
| ---: | --- |
| 1 | Love |
| 2 | Giggle |
| 3 | Boo / surprise |
| 4 | Sleepy |
| 5 | Party |
| 6 | Roar |

Valid received messages play their corresponding visual and sound reaction.
Dizzy mode and friend-reunion celebrations take priority over the menu and
received-message reactions.

For bench testing, the Serial Monitor also accepts `emoji 1` through `emoji 6`.
Use 115200 baud. The dinosaurs periodically advertise their identity and log
when a friend is found or goes missing.

## Hardware

- Board: Waveshare ESP32-S3-Touch-LCD-1.69
- MCU: ESP32-S3
- Display: ST7789, 240 x 280
- Motion sensor: QMI8658
- Touch controller: CST816T
- Buzzer: GPIO42

The current pin map, touch wiring, and board notes are in
[`docs/HARDWARE.md`](docs/HARDWARE.md).

## Build and upload

1. Install Arduino IDE and the ESP32 Arduino platform. The current firmware has
   been compiled with ESP32 Core 4.0.0 and the `ESP32S3 Dev Module` target.
2. Install the Arduino libraries used by the sketch: Arduino_GFX,
   Arduino_DriveBus, and QMI8658.
3. Open `firmware/Desk_Buddy.ino` in Arduino IDE. Keep `DinoConfig.h` and
   `DinoMailTypes.h` alongside the sketch.
4. Choose `DINO_PROFILE_REX` or `DINO_PROFILE_SPIKE` by changing the
   `DINO_PROFILE` value in `firmware/DinoConfig.h`.
5. Select the ESP32S3 Dev Module and the correct serial port, then compile and
   upload. Configure and upload each dinosaur with its own profile.
6. Open Serial Monitor at 115200 baud. Once both boards run the same firmware,
   wait for the friend-discovery message before sending DinoMail.

ESP-NOW does not require either board to join a Wi-Fi access point. When
updating the devices, discovery and DinoMail are unavailable until both boards
are running compatible firmware.

## Credits and attribution

- **3D model and project inspiration:** [POD Desk Buddy Dinosaur on
  MakerWorld](https://makerworld.com/en/models/2381901-pod-desk-buddy-dinosaur-open-sourse-project?from=search#profileId-2608355).
- **Original firmware:** Chris Palangio (@Cpalangio),
  [Desk_Buddy.ino sketch on Google Drive](https://drive.google.com/file/d/16C_QFULlQm57wSFjaegdW9vBgLdVf42t/view).
  Dino Buddy's shared profiles, ESP-NOW discovery, DinoMail protocol and
  reactions, and touch menu build on this original code.

Please check each linked source for its applicable reuse terms. This repository's
license does not replace or change the terms of the original model or code.

## Project status and roadmap

The current firmware has been committed and pre-released. See
[`PROJECT_STATUS.md`](PROJECT_STATUS.md) for completed milestones and
[`PROJECT_PLAN.md`](PROJECT_PLAN.md) for what remains. The next major feature is
a friendship system; random idle personality behaviors are planned separately.
