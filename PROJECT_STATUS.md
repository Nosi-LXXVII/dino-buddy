# Dino Buddy Project Status

Last updated: 2026-12-20

## Release status

The current firmware has been committed and pre-released. No release tag or
version number is recorded here; check the repository releases for the published
pre-release details.

## Completed milestones

- **Core companion behavior:** animated eyes, startup greeting, dinosaur
  identity, happy and angry moods, sleep mode, and shake-triggered dizzy mode.
- **Shared Rex/Spike firmware:** one `Desk_Buddy.ino` sketch with identity,
  eye color, and personality settings selected in `DinoConfig.h`.
- **Touch interaction:** CST816T input, ordinary touch reactions and wake-up,
  plus the long-press DinoMail menu.
- **Friend discovery:** ESP-NOW HELLO broadcasts, friend identification by
  station MAC, and missing-friend timeout.
- **DinoMail transport:** versioned HELLO, EMOJI, and ACK packets; message
  validation, sequence tracking, duplicate suppression, and acknowledgements.
- **DinoMail reactions:** all six incoming emoji codes have reactions. The
  reactions are non-blocking and defer to dizzy mode.
- **DinoMail touchscreen menu:** six vector icons in a 3-by-2 grid, message
  sending, send feedback, outside-tap cancellation, and inactivity timeout.
- **Profile-specific reunion:** Rex and Spike have distinct eye colors,
  reunion animations, sparkle timing, and greeting sounds.

## Current hardware and firmware

- Board: Waveshare ESP32-S3-Touch-LCD-1.69
- Display: ST7789, 240 x 280
- Motion sensor: QMI8658
- Touch controller: CST816T
- Buzzer: GPIO42
- ESP-NOW operates without joining a Wi-Fi access point.
- Arduino ESP32 Core 4.0.0 builds have been verified for both profiles.

Select `DINO_PROFILE_REX` or `DINO_PROFILE_SPIKE` in
`firmware/DinoConfig.h`, then upload the shared sketch to each board with its
own profile.

## Next milestone

Implement a friendship system that gives the dinosaurs a persistent or
longer-term sense of their relationship. Keep random idle personality behaviors
as a separate follow-up; they are not part of the current reunion personalities.

## Not yet implemented

- Friendship meter and relationship progression
- Persistent friendship or settings
- Random idle behaviors driven by each dinosaur's personality
