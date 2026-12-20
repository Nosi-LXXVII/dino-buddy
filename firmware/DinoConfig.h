#pragma once

#include <Arduino.h>

#define DINO_PROFILE_REX 1
#define DINO_PROFILE_SPIKE 2

// Change this value to select the dinosaur built by this sketch.
#define DINO_PROFILE DINO_PROFILE_REX

#if DINO_PROFILE == DINO_PROFILE_REX
static constexpr char DINO_NAME[] = "Rex";
static constexpr uint16_t DINO_EYE_COLOR = 0x659E;  // RGB565 soft blue
#elif DINO_PROFILE == DINO_PROFILE_SPIKE
static constexpr char DINO_NAME[] = "Spike";
static constexpr uint16_t DINO_EYE_COLOR = 0x9772;  // RGB565 soft green
#else
#error "DINO_PROFILE must be DINO_PROFILE_REX or DINO_PROFILE_SPIKE"
#endif

static constexpr uint32_t DINO_FRIEND_EXCITEMENT_DURATION_MS = 3000;
static constexpr int DINO_FRIEND_EXCITEMENT_BOUNCE_PIXELS = 3;
