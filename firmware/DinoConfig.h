#pragma once

#include <Arduino.h>

#define DINO_PROFILE_REX 1
#define DINO_PROFILE_SPIKE 2

// Change this value to select the dinosaur built by this sketch.
#define DINO_PROFILE DINO_PROFILE_REX

#if DINO_PROFILE == DINO_PROFILE_REX
static constexpr char DINO_NAME[] = "Rex";
static constexpr uint16_t DINO_EYE_COLOR = 0x659E;  // RGB565 soft blue
static constexpr uint32_t DINO_REUNION_BOUNCE_SEGMENT_MS = 200;
static constexpr int DINO_REUNION_GLANCE_PIXELS = 6;
static constexpr uint32_t DINO_REUNION_GLANCE_START_MS = 420;
static constexpr uint32_t DINO_REUNION_GLANCE_DURATION_MS = 380;
static constexpr uint32_t DINO_REUNION_SPARKLE_INTERVAL_MS = 200;
static constexpr int DINO_REUNION_SQUASH_PIXELS = 0;
static constexpr uint32_t DINO_REUNION_SQUASH_CYCLE_MS = 700;
static constexpr uint16_t DINO_GREETING_NOTES_HZ[] = {1700, 2200};
static constexpr uint16_t DINO_GREETING_NOTE_DURATIONS_MS[] = {55, 75};
static constexpr uint16_t DINO_GREETING_NOTE_GAP_MS = 20;
#elif DINO_PROFILE == DINO_PROFILE_SPIKE
static constexpr char DINO_NAME[] = "Spike";
static constexpr uint16_t DINO_EYE_COLOR = 0x9772;  // RGB565 soft green
static constexpr uint32_t DINO_REUNION_BOUNCE_SEGMENT_MS = 200;
static constexpr int DINO_REUNION_GLANCE_PIXELS = 0;
static constexpr uint32_t DINO_REUNION_GLANCE_START_MS = 0;
static constexpr uint32_t DINO_REUNION_GLANCE_DURATION_MS = 0;
static constexpr uint32_t DINO_REUNION_SPARKLE_INTERVAL_MS = 120;
static constexpr int DINO_REUNION_SQUASH_PIXELS = 30;
static constexpr uint32_t DINO_REUNION_SQUASH_CYCLE_MS = 700;
static constexpr uint16_t DINO_GREETING_NOTES_HZ[] = {850, 1250, 1800};
static constexpr uint16_t DINO_GREETING_NOTE_DURATIONS_MS[] = {80, 90, 110};
static constexpr uint16_t DINO_GREETING_NOTE_GAP_MS = 25;
#else
#error "DINO_PROFILE must be DINO_PROFILE_REX or DINO_PROFILE_SPIKE"
#endif

static constexpr uint8_t DINO_GREETING_NOTE_COUNT =
  sizeof(DINO_GREETING_NOTES_HZ) / sizeof(DINO_GREETING_NOTES_HZ[0]);
static constexpr uint32_t DINO_FRIEND_EXCITEMENT_DURATION_MS = 3000;
static constexpr int DINO_FRIEND_EXCITEMENT_BOUNCE_PIXELS = 9;
