// RoboEyes_QMI8658_Full_Sketch_ShakeOnlyDizzy.ino
// - LCD pins locked to your board
// - QMI8658 on I2C: SDA=11, SCL=10
// - Profile-colored happy eyes, ANGRY (red + micro-shake) after 10 min idle, SLEEP after 15 min idle
// - DIZZY requires a REAL shake (tap-resistant), green spirals on black (no blocks)
// - Smooth blink easing, minimal redraw (no flicker), backlight breath in sleep

#include <Arduino.h>
#include "DinoMailTypes.h"
#include "DinoConfig.h"
#include <Wire.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_mac.h>
#include <Arduino_GFX_Library.h>
#include <Arduino_DriveBus_Library.h>
#include <QMI8658.h>
#include <math.h>
#include <memory>
#include <string.h>
#include <stdlib.h>

String dinoName = DINO_NAME;
String dinoVersion = "0.2.0";

/* ===================== HELPERS ===================== */
static inline int clampi(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }
static inline uint32_t randBetween(uint32_t a, uint32_t b) { return a + (uint32_t)random((long)(b - a + 1)); }

/* ===================== LCD (LOCKED) ===================== */
#define LCD_DC   4
#define LCD_CS   5
#define LCD_SCK  6
#define LCD_MOSI 7
#define LCD_RST  8
#define LCD_BL   15

#define LCD_WIDTH  240
#define LCD_HEIGHT 280
#define ROTATION 0
#define X_OFFSET 0
#define Y_OFFSET 20

/* ===================== BUZZER ===================== */
#define BUZZER_PIN 42

/* ===================== QMI8658 (YOUR CHART) ===================== */
#define QMI_SCL 10
#define QMI_SDA 11

/* ===================== TOUCH ===================== */
static constexpr uint8_t TOUCH_I2C_ADDRESS = 0x15;
static constexpr uint8_t TP_RST = 13;
static constexpr uint8_t TP_INT = 14;

/* ===================== COLORS (avoid GREEN/RED macro collisions) ===================== */
static const uint16_t COL_BG     = 0x0000;
static const uint16_t COL_HAPPY  = DINO_EYE_COLOR;
static const uint16_t COL_TEXT   = 0xFFFF;
static const uint16_t COL_ANGRY  = 0xF800; // red
static const uint16_t COL_RING   = 0xFFFF; // optional ring
static const uint16_t COL_SPIRAL = 0x07E0; // spiral green

/* ===================== DISPLAY ===================== */
Arduino_DataBus *bus = new Arduino_ESP32SPI(
  LCD_DC, LCD_CS, LCD_SCK, LCD_MOSI, GFX_NOT_DEFINED, 0
);
Arduino_GFX *gfx = new Arduino_ST7789(
  bus, LCD_RST, ROTATION, true,
  LCD_WIDTH, LCD_HEIGHT,
  X_OFFSET, Y_OFFSET
);

/* ===================== IMU ===================== */
QMI8658 imu;
bool imuOK = false;

/* ===================== TOUCH ===================== */
std::shared_ptr<Arduino_IIC_DriveBus> IIC_Bus =
  std::make_shared<Arduino_HWIIC>(QMI_SDA, QMI_SCL, &Wire);

static void Arduino_IIC_Touch_Interrupt(void);
std::unique_ptr<Arduino_IIC> CST816T(
  new Arduino_CST816x(IIC_Bus, TOUCH_I2C_ADDRESS, TP_RST, TP_INT,
                      Arduino_IIC_Touch_Interrupt)
);
static bool touchOK = false;
static const uint32_t TOUCH_POLL_INTERVAL_MS = 20;
static bool touchGestureDown = false;
static bool touchGestureConsumed = false;
static bool touchGestureStartedInMenu = false;
static uint32_t touchGestureStartedAt = 0;
static uint32_t lastTouchPollMs = 0;
static int16_t touchGestureX = 0;
static int16_t touchGestureY = 0;

static void Arduino_IIC_Touch_Interrupt(void) {
  CST816T->IIC_Interrupt_Flag = true;
}

static bool readTouchSample(uint32_t now, bool &isPressed,
                            int16_t &touchX, int16_t &touchY) {
  if (!touchOK ||
      (!CST816T->IIC_Interrupt_Flag && now - lastTouchPollMs < TOUCH_POLL_INTERVAL_MS)) {
    return false;
  }

  CST816T->IIC_Interrupt_Flag = false;
  lastTouchPollMs = now;

  int32_t fingers = CST816T->IIC_Read_Device_Value(
    CST816T->Arduino_IIC_Touch::Value_Information::TOUCH_FINGER_NUMBER
  );
  if (fingers < 0) return false;
  isPressed = fingers > 0;
  if (!isPressed) return true;

  int32_t rawX = CST816T->IIC_Read_Device_Value(
    CST816T->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_X
  );
  int32_t rawY = CST816T->IIC_Read_Device_Value(
    CST816T->Arduino_IIC_Touch::Value_Information::TOUCH_COORDINATE_Y
  );
  if (rawX < 0 || rawY < 0) return false;

  touchX = constrain((int16_t)rawX, 0, LCD_WIDTH - 1);
  touchY = constrain((int16_t)rawY, 0, LCD_HEIGHT - 1);
  return true;
}

/* ===================== BACKLIGHT PWM (ESP32 core v3-safe) ===================== */
static bool blPWM = false;
static uint8_t blNow = 255;

static void backlightInit() {
  blPWM = (ledcAttach(LCD_BL, 20000, 8) != 0);
  if (!blPWM) {
    pinMode(LCD_BL, OUTPUT);
    digitalWrite(LCD_BL, HIGH);
  } else {
    ledcWrite(LCD_BL, 255);
  }
  blNow = 255;
}
static void setBacklight(uint8_t v) {
  if (v == blNow) return;
  blNow = v;
  if (blPWM) ledcWrite(LCD_BL, v);
  else digitalWrite(LCD_BL, v ? HIGH : LOW);
}

/* ===================== BEEP ===================== */
static void beepStop() { noTone(BUZZER_PIN); }
static void beepHappy() { tone(BUZZER_PIN, 1100, 90); delay(110); tone(BUZZER_PIN, 1400, 110); delay(130); beepStop(); }
static void beepAngry() { tone(BUZZER_PIN, 220, 140); delay(160); tone(BUZZER_PIN, 180, 170); delay(190); beepStop(); }
static void beepDizzy() { tone(BUZZER_PIN, 900, 60); delay(70); tone(BUZZER_PIN, 700, 70); delay(90); beepStop(); }

/* ===================== MOOD ===================== */
#define MOOD_HAPPY 0
#define MOOD_ANGRY 1
#define MOOD_SLEEP 2
#define MOOD_DIZZY 3

uint8_t mood = MOOD_HAPPY;
uint8_t prevMood = 255;

/* ===================== TIMING ===================== */
static const uint32_t ANGRY_AFTER_MS = 10UL * 60UL * 1000UL;  // 10 minutes
static const uint32_t SLEEP_AFTER_MS = 15UL * 60UL * 1000UL;  // 15 minutes

static const uint32_t DIZZY_DURATION_MS = 6000;
static uint32_t dizzyUntil = 0;

static const uint32_t FRAME_MS_AWAKE = 22;
static const uint32_t FRAME_MS_SLEEP = 45;
static const uint32_t FRAME_MS_DIZZY = 18;

/* ===================== EYES ===================== */
static const int EYE_SIZE = 78;
static const int EYE_GAP  = 14;
static const int EYE_RAD  = 16;

/* ===================== LOOK ===================== */
static const int LOOK_X_MAX = 18;
static const int LOOK_Y_MAX = 10;
static const int LOOK_STEP  = 1;

static int curX=0, curY=0, tgtX=0, tgtY=0;
static int prevX=0, prevY=0;

static void pickNewLook() { tgtX = random(-LOOK_X_MAX, LOOK_X_MAX + 1); tgtY = random(-LOOK_Y_MAX, LOOK_Y_MAX + 1); }
static void stepLook() {
  if (curX < tgtX) curX += LOOK_STEP;
  if (curX > tgtX) curX -= LOOK_STEP;
  if (curY < tgtY) curY += LOOK_STEP;
  if (curY > tgtY) curY -= LOOK_STEP;
}

/* ===================== Angry micro-shake ===================== */
static int shakeX = 0, shakeY = 0;
static int prevShakeX = 0, prevShakeY = 0;
static uint32_t nextShakeMs = 0;

static void updateAngryShake(uint32_t now) {
  if (mood != MOOD_ANGRY) {
    shakeX = shakeY = 0;
    prevShakeX = prevShakeY = 0;
    nextShakeMs = now;
    return;
  }
  if (now < nextShakeMs) return;
  nextShakeMs = now + randBetween(35, 70);
  prevShakeX = shakeX; prevShakeY = shakeY;
  shakeX = (int)random(-1, 2);
  shakeY = (int)random(-1, 2);
}

/* ===================== BLINK (smooth) ===================== */
enum BlinkState { OPEN, CLOSING, HOLDING, OPENING };
BlinkState blinkState = OPEN;
uint32_t phaseStart = 0;
uint32_t nextBlink  = 0;
int prevOpenPct = -1;

static float easeInOut01(float x) {
  if (x < 0.0f) x = 0.0f;
  if (x > 1.0f) x = 1.0f;
  return 0.5f - 0.5f * cosf(3.14159265f * x);
}
static void scheduleNextBlink(uint32_t now) {
  if (mood == MOOD_ANGRY) nextBlink = now + randBetween(1800, 4500);
  else                   nextBlink = now + randBetween(5000, 15000);
}
static int blinkOpenPct(uint32_t now) {
  uint32_t dt = now - phaseStart;
  uint32_t closeMs = (mood == MOOD_ANGRY) ? 110 : 140;
  uint32_t holdMs  = (mood == MOOD_ANGRY) ?  60 :  80;
  uint32_t openMs  = (mood == MOOD_ANGRY) ? 130 : 160;

  switch (blinkState) {
    case OPEN:     return 100;
    case CLOSING:  return (int)(100.0f * (1.0f - easeInOut01((float)dt / (float)closeMs)));
    case HOLDING:  return 0;
    case OPENING:  return (int)(100.0f * (easeInOut01((float)dt / (float)openMs)));
  }
  return 100;
}

/* ===================== DRAW (NORMAL) ===================== */
static void clearEyeRegion(int offX, int offY) {
  int w = gfx->width(), h = gfx->height();
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (w - pairW) / 2 + offX;
  int baseY = (h - EYE_SIZE) / 2 + offY;
  const int PAD = 10;
  gfx->fillRect(baseX - PAD, baseY - PAD, pairW + PAD*2, EYE_SIZE + PAD*2, COL_BG);
}

// Used ONLY on mode switches (removes leftover rounded-rect pads before dizzy circles)
static void clearFullEyePads() {
  int w = gfx->width(), h = gfx->height();
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (w - pairW) / 2;
  int baseY = (h - EYE_SIZE) / 2;
  const int PAD = 16;
  gfx->fillRect(baseX - PAD, baseY - PAD, pairW + PAD*2, EYE_SIZE + PAD*2, COL_BG);
}

static void drawHappyRectEyes(int eyeH, int offX, int offY, uint16_t color) {
  eyeH = clampi(eyeH, 1, EYE_SIZE);
  int w = gfx->width(), h = gfx->height();
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (w - pairW) / 2 + offX;
  int baseY = (h - EYE_SIZE) / 2 + offY + (EYE_SIZE - eyeH);
  int rad = min(EYE_RAD, eyeH / 2);
  gfx->fillRoundRect(baseX, baseY, EYE_SIZE, eyeH, rad, color);
  gfx->fillRoundRect(baseX + EYE_SIZE + EYE_GAP, baseY, EYE_SIZE, eyeH, rad, color);
}

static void drawFriendSparkle(int cx, int cy, uint16_t color) {
  int width = gfx->width();
  int height = gfx->height();
  if (cx < 4 || cy < 4 || cx >= width - 4 || cy >= height - 4) return;

  gfx->drawLine(cx - 4, cy, cx + 4, cy, color);
  gfx->drawLine(cx, cy - 4, cx, cy + 4, color);
  gfx->drawLine(cx - 2, cy - 2, cx + 2, cy + 2, color);
  gfx->drawLine(cx - 2, cy + 2, cx + 2, cy - 2, color);
}

static void drawFriendSparkles(int offX, int offY, int eyeH,
                               uint8_t phase, uint16_t color) {
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (gfx->width() - pairW) / 2 + offX;
  int eyeTop = (gfx->height() - EYE_SIZE) / 2 + offY + EYE_SIZE - eyeH;

  if (phase == 0) {
    drawFriendSparkle(baseX + 12, eyeTop - 5, color);
    drawFriendSparkle(baseX + pairW - 12, eyeTop - 5, color);
  } else {
    drawFriendSparkle(baseX - 5, eyeTop + eyeH / 3, color);
    drawFriendSparkle(baseX + pairW + 5, eyeTop + eyeH / 3, color);
  }
}

static void drawAngryRectEyes(int eyeH, int offX, int offY, uint16_t color) {
  eyeH = clampi(eyeH, 1, EYE_SIZE);
  int w = gfx->width(), h = gfx->height();
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int leftX  = (w - pairW) / 2 + offX;
  int rightX = leftX + EYE_SIZE + EYE_GAP;
  int baseY = (h - EYE_SIZE) / 2 + offY + (EYE_SIZE - eyeH);
  int rad = min(EYE_RAD, eyeH / 2);

  gfx->fillRoundRect(leftX,  baseY, EYE_SIZE, eyeH, rad, color);
  gfx->fillRoundRect(rightX, baseY, EYE_SIZE, eyeH, rad, color);

  int sl = max(10, EYE_SIZE / 4);
  int sh = max(8,  eyeH / 2);
  gfx->fillTriangle(leftX + EYE_SIZE - sl, baseY, leftX + EYE_SIZE, baseY, leftX + EYE_SIZE, baseY + sh, COL_BG);
  gfx->fillTriangle(rightX, baseY, rightX + sl, baseY, rightX, baseY + sh, COL_BG);
}

static void drawSleepLines(int lineH, int offX, int offY, uint16_t color) {
  lineH = clampi(lineH, 2, 10);
  int w = gfx->width(), h = gfx->height();
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (w - pairW) / 2 + offX;
  int baseY = (h - EYE_SIZE) / 2 + offY;
  int y = baseY + (EYE_SIZE / 2) - (lineH / 2);
  int rad = min(EYE_RAD, lineH / 2);
  gfx->fillRoundRect(baseX, y, EYE_SIZE, lineH, rad, color);
  gfx->fillRoundRect(baseX + EYE_SIZE + EYE_GAP, y, EYE_SIZE, lineH, rad, color);
}

/* ===================== DIZZY (GREEN SPIRALS, BLACK BG, NO BLOCKS) ===================== */
static void drawSpiralClipped(int cx, int cy, int turns, int rMax, float phaseRad, int clipR, uint16_t col) {
  const int SEG = 120;
  float aStart = phaseRad;
  float aEnd   = phaseRad + (float)turns * 2.0f * 3.14159265f;

  float px = (float)cx, py = (float)cy;

  for (int i = 0; i <= SEG; i++) {
    float t = (float)i / (float)SEG;
    float a = aStart + (aEnd - aStart) * t;
    float r = (float)rMax * t;

    float x = (float)cx + cosf(a) * r;
    float y = (float)cy + sinf(a) * r;

    float dx = x - (float)cx;
    float dy = y - (float)cy;

    if ((dx*dx + dy*dy) <= (float)(clipR*clipR)) {
      gfx->drawLine((int)px, (int)py, (int)x, (int)y, col);
      gfx->drawLine((int)px + 1, (int)py, (int)x + 1, (int)y, col);
    }

    px = x; py = y;
  }
  gfx->fillCircle(cx, cy, 2, col);
}

static void clearDizzyCircles(int offX, int offY) {
  int w = gfx->width(), h = gfx->height();
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (w - pairW) / 2 + offX;
  int baseY = (h - EYE_SIZE) / 2 + offY;

  int leftCX  = baseX + EYE_SIZE / 2;
  int rightCX = baseX + EYE_SIZE + EYE_GAP + EYE_SIZE / 2;
  int cY      = baseY + EYE_SIZE / 2;

  int R = (EYE_SIZE / 2) - 2;
  gfx->fillCircle(leftCX,  cY, R, COL_BG);
  gfx->fillCircle(rightCX, cY, R, COL_BG);
}

static void drawDizzyEyes(uint32_t now, int offX, int offY) {
  int w = gfx->width(), h = gfx->height();
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (w - pairW) / 2 + offX;
  int baseY = (h - EYE_SIZE) / 2 + offY;

  int leftCX  = baseX + EYE_SIZE / 2;
  int rightCX = baseX + EYE_SIZE + EYE_GAP + EYE_SIZE / 2;
  int cY      = baseY + EYE_SIZE / 2;

  int R     = (EYE_SIZE / 2) - 2;
  int clipR = R - 3;
  int rMax  = clipR - 2;

  // optional thin ring (white). comment out if you want ring gone.
  gfx->drawCircle(leftCX,  cY, R,   COL_RING);
  gfx->drawCircle(leftCX,  cY, R-1, COL_RING);
  gfx->drawCircle(rightCX, cY, R,   COL_RING);
  gfx->drawCircle(rightCX, cY, R-1, COL_RING);

  float phase = (float)now * 0.010f;
  int turns = 3;

  drawSpiralClipped(leftCX,  cY, turns, rMax,  phase, clipR, COL_SPIRAL);
  drawSpiralClipped(rightCX, cY, turns, rMax, -phase, clipR, COL_SPIRAL);
}

/* ===================== ACCEL SAMPLING ===================== */
static uint32_t lastAccelPoll = 0;
static bool accelInit = false;
static float lastAx = 0, lastAy = 0, lastAz = 0;

// Wake is still fairly easy (for sleep). Dizzy is HARD (shake-only).
static const float WAKE_DELTA_MS2  = 0.18f;
static const float WAKE_DELTA_MG   = 35.0f;

// Tougher spikes so taps won’t trigger
static const float SHAKE_DELTA_MS2 = 0.95f;
static const float SHAKE_DELTA_MG  = 220.0f;

static bool sampleAccel(uint32_t now, uint32_t pollMs,
                        float &ax, float &ay, float &az,
                        float &dsum, bool &looksMg)
{
  dsum = 0.0f;
  looksMg = false;

  if (!imuOK) return false;
  if (now - lastAccelPoll < pollMs) return false;
  lastAccelPoll = now;

  bool ok = imu.readAccel(ax, ay, az);
  if (!ok) return false;

  float mag = fabsf(ax) + fabsf(ay) + fabsf(az);
  looksMg = (mag > 200.0f);

  if (!accelInit) {
    lastAx = ax; lastAy = ay; lastAz = az;
    accelInit = true;
    dsum = 0.0f;
    return true;
  }

  float dx = fabsf(ax - lastAx);
  float dy = fabsf(ay - lastAy);
  float dz = fabsf(az - lastAz);

  // baseline smoothing
  lastAx = 0.85f * lastAx + 0.15f * ax;
  lastAy = 0.85f * lastAy + 0.15f * ay;
  lastAz = 0.85f * lastAz + 0.15f * az;

  dsum = dx + dy + dz;
  return true;
}

/* ===================== APP ===================== */
uint32_t lastActive = 0;
uint32_t sleepStarted = 0;

static int prevEyeH = -999;
static uint16_t prevEyeColor = 0;

static void forceRedraw() {
  prevMood = 255;
  prevOpenPct = -1;
  prevEyeH = -999;
  prevEyeColor = 0;
  prevShakeX = prevShakeY = 0;
}

/* ===================== ESP-NOW FRIEND DISCOVERY ===================== */
static const uint32_t FRIEND_HELLO_INTERVAL_MS = 5000;
static const uint32_t FRIEND_TIMEOUT_MS = 20000;
static const uint8_t DINOMAIL_PROTOCOL_VERSION = 1;
static const uint8_t DINOMAIL_EMOJI_COUNT = 6;
static const uint8_t FRIEND_BROADCAST_ADDRESS[6] = {0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF};
static const uint8_t DINOMAIL_RX_QUEUE_CAPACITY = 8;
static const uint8_t DINOMAIL_SEEN_CACHE_CAPACITY = 16;
static const uint8_t DINOMAIL_PENDING_ACK_CAPACITY = 4;
static const uint8_t DINOMAIL_REACTION_QUEUE_CAPACITY = 8;
static const uint32_t DINOMAIL_ACK_TIMEOUT_MS = 10000;

static bool friendDiscoveryReady = false;
static bool friendFound = false;
static bool friendMacValid = false;
static bool friendReunionPending = false;
static bool friendExcitementPending = false;
static bool friendExcitementActive = false;
static bool friendExcitementPaused = false;
static bool friendExcitementDrawn = false;
static char friendName[32] = {};
static uint32_t friendLastSeenMs = 0;
static uint32_t lastFriendHelloMs = 0;
static uint32_t friendExcitementUntil = 0;
static uint32_t friendExcitementStarted = 0;
static uint32_t friendExcitementPauseStarted = 0;
static int friendExcitementEyeX = 0;
static int friendExcitementEyeY = 0;
static int friendExcitementEyeHeight = EYE_SIZE;
static uint8_t friendExcitementSparklePhase = 0;
static bool friendGreetingActive = false;
static uint8_t friendGreetingNextNote = 0;
static uint32_t friendGreetingNextNoteAt = 0;
static uint8_t localMac[6] = {};
static uint8_t friendMac[6] = {};
static uint32_t dinoMailSequence = 0;
static portMUX_TYPE friendRxMux = portMUX_INITIALIZER_UNLOCKED;
static DinoMailRxEntry dinoMailRxQueue[DINOMAIL_RX_QUEUE_CAPACITY] = {};
static uint8_t dinoMailRxHead = 0;
static uint8_t dinoMailRxTail = 0;
static uint8_t dinoMailRxCount = 0;
static uint32_t dinoMailRxDropped = 0;
static DinoMailSeenEntry dinoMailSeen[DINOMAIL_SEEN_CACHE_CAPACITY] = {};
static uint8_t dinoMailSeenNext = 0;
static DinoMailPendingAck dinoMailPendingAcks[DINOMAIL_PENDING_ACK_CAPACITY] = {};
static char dinoMailSerialLine[24] = {};
static uint8_t dinoMailSerialLength = 0;
static bool dinoMailSerialOverflow = false;
static bool dinoMailSerialPreviousWasCR = false;
static uint8_t dinoMailReactionQueue[DINOMAIL_REACTION_QUEUE_CAPACITY] = {};
static uint8_t dinoMailReactionHead = 0;
static uint8_t dinoMailReactionTail = 0;
static uint8_t dinoMailReactionCount = 0;
static uint8_t dinoMailReactionCode = 0;
static uint32_t dinoMailReactionStarted = 0;
static bool dinoMailReactionPaused = false;
static uint32_t dinoMailReactionPauseStarted = 0;
static bool dinoMailReactionDrawn = false;
static int dinoMailReactionEyeX = 0;
static int dinoMailReactionEyeY = 0;
static int dinoMailReactionEyeHeight = EYE_SIZE;
static bool dinoMailReactionSoundActive = false;
static uint8_t dinoMailReactionSoundStep = 0;
static uint32_t dinoMailReactionSoundNextAt = 0;
static bool dinoMailMenuOpen = false;
static bool dinoMailMenuDrawn = false;
static bool dinoMailMenuConfirming = false;
static uint32_t dinoMailMenuLastActivityMs = 0;
static uint32_t dinoMailMenuConfirmUntil = 0;

static uint32_t nextDinoMailSequence() {
  dinoMailSequence++;
  if (dinoMailSequence == 0) dinoMailSequence++;
  return dinoMailSequence;
}

static DinoMailPacket makeDinoMailPacket(uint8_t type, uint8_t emojiCode,
                                         uint32_t sequence, const uint8_t *recipientMac) {
  DinoMailPacket packet = {};
  packet.version = DINOMAIL_PROTOCOL_VERSION;
  packet.type = type;
  packet.emojiCode = emojiCode;
  packet.sequence = sequence;
  memcpy(packet.senderMac, localMac, sizeof(localMac));
  memcpy(packet.recipientMac, recipientMac, sizeof(packet.recipientMac));

  size_t nameLength = dinoName.length();
  if (nameLength >= sizeof(packet.senderName)) nameLength = sizeof(packet.senderName) - 1;
  memcpy(packet.senderName, dinoName.c_str(), nameLength);
  return packet;
}

static bool ensureDinoMailPeer(const uint8_t *mac) {
  if (esp_now_is_peer_exist(mac)) return true;

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, sizeof(peer.peer_addr));
  peer.channel = 0;
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;
  esp_err_t result = esp_now_add_peer(&peer);
  if (result != ESP_OK) {
    Serial.printf("DinoMail peer setup failed: %d\n", (int)result);
    return false;
  }
  return true;
}

static bool sendDinoMailPacket(const uint8_t *destinationMac, uint8_t type,
                               uint8_t emojiCode, uint32_t sequence) {
  if (!ensureDinoMailPeer(destinationMac)) return false;

  DinoMailPacket packet = makeDinoMailPacket(type, emojiCode, sequence, destinationMac);
  esp_err_t result = esp_now_send(destinationMac, (const uint8_t *)&packet, sizeof(packet));
  if (result != ESP_OK) {
    Serial.printf("DinoMail send failed (type %u): %d\n", (unsigned)type, (int)result);
    return false;
  }
  return true;
}

static void onFriendMessageReceived(const esp_now_recv_info_t *info,
                                   const uint8_t *data, int dataLength) {
  if (!info || !info->src_addr || !data ||
      dataLength != (int)sizeof(DinoMailPacket)) return;

  DinoMailRxEntry entry = {};
  memcpy(&entry.packet, data, sizeof(entry.packet));
  memcpy(entry.sourceMac, info->src_addr, sizeof(entry.sourceMac));

  portENTER_CRITICAL(&friendRxMux);
  if (dinoMailRxCount < DINOMAIL_RX_QUEUE_CAPACITY) {
    dinoMailRxQueue[dinoMailRxTail] = entry;
    dinoMailRxTail = (dinoMailRxTail + 1) % DINOMAIL_RX_QUEUE_CAPACITY;
    dinoMailRxCount++;
  } else {
    dinoMailRxDropped++;
  }
  portEXIT_CRITICAL(&friendRxMux);
}

static bool takeDinoMailMessage(DinoMailRxEntry &entry) {
  bool available = false;
  portENTER_CRITICAL(&friendRxMux);
  if (dinoMailRxCount > 0) {
    entry = dinoMailRxQueue[dinoMailRxHead];
    dinoMailRxHead = (dinoMailRxHead + 1) % DINOMAIL_RX_QUEUE_CAPACITY;
    dinoMailRxCount--;
    available = true;
  }
  portEXIT_CRITICAL(&friendRxMux);
  return available;
}

static bool isDinoMailPacketValid(const DinoMailRxEntry &entry) {
  const DinoMailPacket &packet = entry.packet;
  if (packet.version != DINOMAIL_PROTOCOL_VERSION || packet.sequence == 0 ||
      packet.reserved != 0 ||
      memcmp(packet.senderMac, entry.sourceMac, sizeof(packet.senderMac)) != 0 ||
      memcmp(packet.senderMac, localMac, sizeof(packet.senderMac)) == 0 ||
      memchr(packet.senderName, '\0', sizeof(packet.senderName)) == NULL ||
      packet.senderName[0] == '\0') return false;

  if (packet.type == DINOMAIL_TYPE_HELLO) {
    return packet.emojiCode == 0 &&
      memcmp(packet.recipientMac, FRIEND_BROADCAST_ADDRESS,
             sizeof(packet.recipientMac)) == 0;
  }

  if (packet.type != DINOMAIL_TYPE_EMOJI && packet.type != DINOMAIL_TYPE_ACK) return false;
  return packet.emojiCode >= 1 && packet.emojiCode <= DINOMAIL_EMOJI_COUNT &&
    memcmp(packet.recipientMac, localMac, sizeof(packet.recipientMac)) == 0;
}

static bool hasSeenDinoMailEmoji(const uint8_t *senderMac, uint32_t sequence) {
  for (uint8_t i = 0; i < DINOMAIL_SEEN_CACHE_CAPACITY; i++) {
    if (dinoMailSeen[i].valid && dinoMailSeen[i].sequence == sequence &&
        memcmp(dinoMailSeen[i].senderMac, senderMac, sizeof(dinoMailSeen[i].senderMac)) == 0) {
      return true;
    }
  }
  return false;
}

static void rememberDinoMailEmoji(const uint8_t *senderMac, uint32_t sequence) {
  DinoMailSeenEntry &entry = dinoMailSeen[dinoMailSeenNext];
  entry.valid = true;
  memcpy(entry.senderMac, senderMac, sizeof(entry.senderMac));
  entry.sequence = sequence;
  dinoMailSeenNext = (dinoMailSeenNext + 1) % DINOMAIL_SEEN_CACHE_CAPACITY;
}

static void queueDinoMailEmojiReaction(uint8_t emojiCode) {
  if (dinoMailReactionCount >= DINOMAIL_REACTION_QUEUE_CAPACITY) {
    Serial.printf("DinoMail reaction queue full; dropped code %u\n",
                  (unsigned)emojiCode);
    return;
  }

  dinoMailReactionQueue[dinoMailReactionTail] = emojiCode;
  dinoMailReactionTail = (dinoMailReactionTail + 1) % DINOMAIL_REACTION_QUEUE_CAPACITY;
  dinoMailReactionCount++;
}

static void processDinoMailHello(const DinoMailRxEntry &entry, uint32_t now) {
  if (!ensureDinoMailPeer(entry.sourceMac)) return;

  bool sameFriend = friendFound && friendMacValid &&
    memcmp(friendMac, entry.packet.senderMac, sizeof(friendMac)) == 0;
  memcpy(friendName, entry.packet.senderName, sizeof(entry.packet.senderName));
  friendName[sizeof(entry.packet.senderName)] = '\0';
  memcpy(friendMac, entry.packet.senderMac, sizeof(friendMac));
  friendMacValid = true;
  friendLastSeenMs = now;

  if (!sameFriend) {
    friendFound = true;
    friendReunionPending = true;
    Serial.printf("Friend found: %s\n", friendName);
  }
}

static void processDinoMailEmoji(const DinoMailRxEntry &entry) {
  const DinoMailPacket &packet = entry.packet;
  if (hasSeenDinoMailEmoji(packet.senderMac, packet.sequence)) return;
  rememberDinoMailEmoji(packet.senderMac, packet.sequence);

  if (packet.emojiCode == DINOMAIL_EMOJI_CODE_5) {
    friendReunionPending = true;
  } else {
    queueDinoMailEmojiReaction(packet.emojiCode);
  }

  Serial.printf("DinoMail received emoji code %u from %s (seq %lu)\n",
                (unsigned)packet.emojiCode, packet.senderName, (unsigned long)packet.sequence);
  sendDinoMailPacket(packet.senderMac, DINOMAIL_TYPE_ACK,
                     packet.emojiCode, packet.sequence);
}

static void processDinoMailAck(const DinoMailRxEntry &entry) {
  const DinoMailPacket &packet = entry.packet;
  for (uint8_t i = 0; i < DINOMAIL_PENDING_ACK_CAPACITY; i++) {
    DinoMailPendingAck &pending = dinoMailPendingAcks[i];
    if (pending.active && pending.sequence == packet.sequence &&
        pending.emojiCode == packet.emojiCode &&
        memcmp(pending.peerMac, entry.sourceMac, sizeof(pending.peerMac)) == 0) {
      pending.active = false;
      Serial.printf("DinoMail ACK received for code %u (seq %lu)\n",
                    (unsigned)packet.emojiCode, (unsigned long)packet.sequence);
      return;
    }
  }
  Serial.printf("DinoMail unmatched ACK ignored (seq %lu)\n",
                (unsigned long)packet.sequence);
}

static void processFriendDiscovery(uint32_t now) {
  DinoMailRxEntry entry;
  while (takeDinoMailMessage(entry)) {
    if (!isDinoMailPacketValid(entry)) continue;

    if (entry.packet.type == DINOMAIL_TYPE_HELLO) {
      processDinoMailHello(entry, now);
    } else if (entry.packet.type == DINOMAIL_TYPE_EMOJI) {
      processDinoMailEmoji(entry);
    } else if (entry.packet.type == DINOMAIL_TYPE_ACK) {
      processDinoMailAck(entry);
    }
  }

  uint32_t dropped = 0;
  portENTER_CRITICAL(&friendRxMux);
  dropped = dinoMailRxDropped;
  dinoMailRxDropped = 0;
  portEXIT_CRITICAL(&friendRxMux);
  if (dropped > 0) Serial.printf("DinoMail RX queue dropped %lu packet(s)\n",
                                 (unsigned long)dropped);

  if (friendFound && now - friendLastSeenMs >= FRIEND_TIMEOUT_MS) {
    Serial.printf("Friend missing: %s\n", friendName);
    friendFound = false;
  }

  if (friendDiscoveryReady && now - lastFriendHelloMs >= FRIEND_HELLO_INTERVAL_MS) {
    lastFriendHelloMs = now;
    sendDinoMailPacket(FRIEND_BROADCAST_ADDRESS, DINOMAIL_TYPE_HELLO, 0,
                       nextDinoMailSequence());
  }
}

static void expireDinoMailPendingAcks(uint32_t now) {
  for (uint8_t i = 0; i < DINOMAIL_PENDING_ACK_CAPACITY; i++) {
    DinoMailPendingAck &pending = dinoMailPendingAcks[i];
    if (pending.active && now - pending.sentAt >= DINOMAIL_ACK_TIMEOUT_MS) {
      pending.active = false;
      Serial.printf("DinoMail ACK timeout (seq %lu)\n",
                    (unsigned long)pending.sequence);
    }
  }
}

static bool sendTestDinoMailEmoji(uint8_t emojiCode, uint32_t now) {
  if (!friendFound || !friendMacValid) {
    Serial.println("DinoMail test unavailable: friend not found");
    return false;
  }

  int pendingIndex = -1;
  for (uint8_t i = 0; i < DINOMAIL_PENDING_ACK_CAPACITY; i++) {
    if (!dinoMailPendingAcks[i].active) {
      pendingIndex = i;
      break;
    }
  }
  if (pendingIndex < 0) {
    Serial.println("DinoMail test unavailable: waiting for ACKs");
    return false;
  }

  uint32_t sequence = nextDinoMailSequence();
  if (!sendDinoMailPacket(friendMac, DINOMAIL_TYPE_EMOJI, emojiCode, sequence)) return false;

  DinoMailPendingAck &pending = dinoMailPendingAcks[pendingIndex];
  pending.active = true;
  memcpy(pending.peerMac, friendMac, sizeof(pending.peerMac));
  pending.sequence = sequence;
  pending.sentAt = now;
  pending.emojiCode = emojiCode;
  Serial.printf("DinoMail test sent code %u to %s (seq %lu)\n",
                (unsigned)emojiCode, friendName, (unsigned long)sequence);
  return true;
}

static void processDinoMailSerialCommands(uint32_t now) {
  while (Serial.available() > 0) {
    int input = Serial.read();
    if (input < 0) break;
    char ch = (char)input;

    if (ch == '\n' && dinoMailSerialPreviousWasCR) {
      dinoMailSerialPreviousWasCR = false;
      continue;
    }

    if (ch == '\r' || ch == '\n') {
      dinoMailSerialPreviousWasCR = ch == '\r';
      if (dinoMailSerialOverflow) {
        Serial.println("DinoMail command too long (maximum 23 characters)");
      } else if (dinoMailSerialLength > 0) {
        dinoMailSerialLine[dinoMailSerialLength] = '\0';
        if (strncmp(dinoMailSerialLine, "emoji ", 6) != 0) {
          Serial.printf("DinoMail invalid command \"%s\"; use emoji 1..6\n",
                        dinoMailSerialLine);
        } else {
          char *argument = dinoMailSerialLine + 6;
          char *numberEnd = NULL;
          long code = strtol(argument, &numberEnd, 10);
          if (numberEnd == argument) {
            Serial.printf("DinoMail invalid command \"%s\"; use emoji 1..6\n",
                          dinoMailSerialLine);
          } else {
            while (*numberEnd == ' ' || *numberEnd == '\t') numberEnd++;
            if (*numberEnd != '\0') {
              Serial.printf("DinoMail invalid command \"%s\"; use emoji 1..6\n",
                            dinoMailSerialLine);
            } else if (code < 1 || code > DINOMAIL_EMOJI_COUNT) {
              Serial.printf("DinoMail emoji code %ld is out of range; use 1..6\n", code);
            } else {
              sendTestDinoMailEmoji((uint8_t)code, now);
            }
          }
        }
      }

      dinoMailSerialLength = 0;
      dinoMailSerialOverflow = false;
      continue;
    }

    dinoMailSerialPreviousWasCR = false;
    if (!dinoMailSerialOverflow &&
        dinoMailSerialLength < sizeof(dinoMailSerialLine) - 1) {
      dinoMailSerialLine[dinoMailSerialLength++] = ch;
    } else {
      dinoMailSerialOverflow = true;
    }
  }
}

static void startFriendDiscovery() {
  if (!WiFi.mode(WIFI_STA)) {
    Serial.println("ESP-NOW Wi-Fi mode setup failed");
    return;
  }

  esp_err_t macResult = esp_read_mac(localMac, ESP_MAC_WIFI_STA);
  if (macResult != ESP_OK) {
    Serial.printf("DinoMail station MAC read failed: %d\n", (int)macResult);
    return;
  }

  bool macAvailable = false;
  for (uint8_t i = 0; i < sizeof(localMac); i++) {
    if (localMac[i] != 0) macAvailable = true;
  }
  if (!macAvailable) {
    Serial.println("DinoMail local MAC unavailable");
    return;
  }
  Serial.printf("DinoMail local MAC: %02X:%02X:%02X:%02X:%02X:%02X\n",
                (unsigned)localMac[0], (unsigned)localMac[1],
                (unsigned)localMac[2], (unsigned)localMac[3],
                (unsigned)localMac[4], (unsigned)localMac[5]);
  dinoMailSequence = esp_random();

  esp_err_t result = esp_now_init();
  if (result != ESP_OK) {
    Serial.printf("ESP-NOW init failed: %d\n", (int)result);
    return;
  }

  result = esp_now_register_recv_cb(onFriendMessageReceived);
  if (result != ESP_OK) {
    Serial.printf("ESP-NOW receive callback setup failed: %d\n", (int)result);
    return;
  }

  if (!ensureDinoMailPeer(FRIEND_BROADCAST_ADDRESS)) return;

  friendDiscoveryReady = true;
  lastFriendHelloMs = millis() - FRIEND_HELLO_INTERVAL_MS;
  Serial.println("ESP-NOW DinoMail ready");
  Serial.println("DinoMail test command: emoji 1..6");
}

static void clearFriendExcitementFrame() {
  drawFriendSparkles(friendExcitementEyeX, friendExcitementEyeY,
                     friendExcitementEyeHeight, friendExcitementSparklePhase, COL_BG);
  drawHappyRectEyes(friendExcitementEyeHeight, friendExcitementEyeX,
                    friendExcitementEyeY, COL_BG);
}

static void startFriendExcitement(uint32_t now) {
  if (friendExcitementDrawn) clearFriendExcitementFrame();
  friendExcitementPending = false;
  friendExcitementActive = true;
  friendExcitementPaused = false;
  friendExcitementDrawn = false;
  friendExcitementStarted = now;
  friendExcitementUntil = now + DINO_FRIEND_EXCITEMENT_DURATION_MS;
}

static void startFriendGreeting(uint32_t now) {
  friendGreetingActive = true;
  friendGreetingNextNote = 0;
  friendGreetingNextNoteAt = now;
}

static void updateFriendGreeting(uint32_t now) {
  if (!friendGreetingActive ||
      (int32_t)(now - friendGreetingNextNoteAt) < 0) return;

  if (now - friendGreetingNextNoteAt > 100) {
    friendGreetingActive = false;
    return;
  }

  uint8_t note = friendGreetingNextNote;
  tone(BUZZER_PIN, DINO_GREETING_NOTES_HZ[note],
       DINO_GREETING_NOTE_DURATIONS_MS[note]);
  friendGreetingNextNote++;
  if (friendGreetingNextNote >= DINO_GREETING_NOTE_COUNT) {
    friendGreetingActive = false;
  } else {
    friendGreetingNextNoteAt = now + DINO_GREETING_NOTE_DURATIONS_MS[note] +
                               DINO_GREETING_NOTE_GAP_MS;
  }
}

static void clearDinoMailReactionFrame() {
  if (!dinoMailReactionDrawn) return;
  clearEyeRegion(dinoMailReactionEyeX, dinoMailReactionEyeY);
  dinoMailReactionDrawn = false;
}

static void drawDinoMailHeartEyes(int offX, int offY) {
  int pairW = EYE_SIZE * 2 + EYE_GAP;
  int baseX = (gfx->width() - pairW) / 2 + offX;
  int centerY = (gfx->height() - EYE_SIZE) / 2 + offY + EYE_SIZE / 2;
  int leftCenterX = baseX + EYE_SIZE / 2;
  int rightCenterX = baseX + EYE_SIZE + EYE_GAP + EYE_SIZE / 2;

  gfx->fillCircle(leftCenterX - 9, centerY - 8, 13, COL_HAPPY);
  gfx->fillCircle(leftCenterX + 9, centerY - 8, 13, COL_HAPPY);
  gfx->fillTriangle(leftCenterX - 23, centerY - 1,
                    leftCenterX + 23, centerY - 1,
                    leftCenterX, centerY + 27, COL_HAPPY);
  gfx->fillCircle(rightCenterX - 9, centerY - 8, 13, COL_HAPPY);
  gfx->fillCircle(rightCenterX + 9, centerY - 8, 13, COL_HAPPY);
  gfx->fillTriangle(rightCenterX - 23, centerY - 1,
                    rightCenterX + 23, centerY - 1,
                    rightCenterX, centerY + 27, COL_HAPPY);
}

static void drawDinoMailSurpriseEyes(int offX, int offY) {
  const int eyeWidth = 86;
  const int eyeHeight = 96;
  const int eyeGap = EYE_GAP;
  int pairW = eyeWidth * 2 + eyeGap;
  int baseX = (gfx->width() - pairW) / 2 + offX;
  int baseY = (gfx->height() - eyeHeight) / 2 + offY;
  int radius = 20;

  gfx->fillRoundRect(baseX, baseY, eyeWidth, eyeHeight, radius, COL_HAPPY);
  gfx->fillRoundRect(baseX + eyeWidth + eyeGap, baseY,
                     eyeWidth, eyeHeight, radius, COL_HAPPY);
}

static uint32_t dinoMailReactionDuration(uint8_t emojiCode) {
  switch (emojiCode) {
    case DINOMAIL_EMOJI_CODE_1:
    case DINOMAIL_EMOJI_CODE_4:
      return 3000;
    case DINOMAIL_EMOJI_CODE_2:
    case DINOMAIL_EMOJI_CODE_3:
    case DINOMAIL_EMOJI_CODE_6:
      return 2000;
    default:
      return 0;
  }
}

static void startDinoMailReaction(uint8_t emojiCode, uint32_t now) {
  dinoMailReactionCode = emojiCode;
  dinoMailReactionStarted = now;
  dinoMailReactionPaused = false;
  dinoMailReactionDrawn = false;
  dinoMailReactionSoundActive = true;
  dinoMailReactionSoundStep = 0;
  dinoMailReactionSoundNextAt = now;
}

static void updateDinoMailReactionSound(uint32_t now) {
  if (!dinoMailReactionSoundActive ||
      (int32_t)(now - dinoMailReactionSoundNextAt) < 0) return;

  if (dinoMailReactionCode == DINOMAIL_EMOJI_CODE_3) {
    if (dinoMailReactionSoundStep >= 8) {
      dinoMailReactionSoundActive = false;
      return;
    }

    uint16_t frequency = 700 + dinoMailReactionSoundStep * 150;
    tone(BUZZER_PIN, frequency, 35);
    dinoMailReactionSoundStep++;
    dinoMailReactionSoundNextAt = now + 22;
    return;
  }

  static const uint16_t loveFrequencies[] = {780, 1040};
  static const uint16_t loveDurations[] = {100, 130};
  static const uint16_t giggleFrequencies[] = {1400, 1750, 1500};
  static const uint16_t giggleDurations[] = {45, 55, 70};
  static const uint16_t sleepyFrequencies[] = {650, 480};
  static const uint16_t sleepyDurations[] = {170, 220};
  static const uint16_t roarFrequencies[] = {240, 150};
  static const uint16_t roarDurations[] = {130, 180};

  const uint16_t *frequencies = NULL;
  const uint16_t *durations = NULL;
  uint8_t noteCount = 0;
  uint16_t noteGap = 40;
  switch (dinoMailReactionCode) {
    case DINOMAIL_EMOJI_CODE_1:
      frequencies = loveFrequencies;
      durations = loveDurations;
      noteCount = sizeof(loveFrequencies) / sizeof(loveFrequencies[0]);
      noteGap = 75;
      break;
    case DINOMAIL_EMOJI_CODE_2:
      frequencies = giggleFrequencies;
      durations = giggleDurations;
      noteCount = sizeof(giggleFrequencies) / sizeof(giggleFrequencies[0]);
      noteGap = 30;
      break;
    case DINOMAIL_EMOJI_CODE_4:
      frequencies = sleepyFrequencies;
      durations = sleepyDurations;
      noteCount = sizeof(sleepyFrequencies) / sizeof(sleepyFrequencies[0]);
      noteGap = 110;
      break;
    case DINOMAIL_EMOJI_CODE_6:
      frequencies = roarFrequencies;
      durations = roarDurations;
      noteCount = sizeof(roarFrequencies) / sizeof(roarFrequencies[0]);
      noteGap = 45;
      break;
    default:
      dinoMailReactionSoundActive = false;
      return;
  }

  if (dinoMailReactionSoundStep >= noteCount) {
    dinoMailReactionSoundActive = false;
    return;
  }

  uint8_t note = dinoMailReactionSoundStep++;
  tone(BUZZER_PIN, frequencies[note], durations[note]);
  dinoMailReactionSoundNextAt = now + durations[note] + noteGap;
}

static void processDinoMailReactions(uint32_t now) {
  bool blocked = mood == MOOD_DIZZY || friendExcitementActive;
  if (dinoMailReactionCode != 0 && blocked && !dinoMailReactionPaused) {
    clearDinoMailReactionFrame();
    dinoMailReactionPaused = true;
    dinoMailReactionPauseStarted = now;
  } else if (dinoMailReactionCode != 0 && !blocked && dinoMailReactionPaused) {
    uint32_t pausedMs = now - dinoMailReactionPauseStarted;
    dinoMailReactionStarted += pausedMs;
    dinoMailReactionSoundNextAt += pausedMs;
    dinoMailReactionPaused = false;
  }

  if (dinoMailReactionCode != 0 && !dinoMailReactionPaused &&
      now - dinoMailReactionStarted >= dinoMailReactionDuration(dinoMailReactionCode)) {
    clearDinoMailReactionFrame();
    dinoMailReactionCode = 0;
    dinoMailReactionSoundActive = false;
    forceRedraw();
  }

  if (dinoMailReactionCode == 0 && !blocked && dinoMailReactionCount > 0) {
    uint8_t emojiCode = dinoMailReactionQueue[dinoMailReactionHead];
    dinoMailReactionHead = (dinoMailReactionHead + 1) % DINOMAIL_REACTION_QUEUE_CAPACITY;
    dinoMailReactionCount--;
    startDinoMailReaction(emojiCode, now);
  }

  if (dinoMailReactionCode != 0 && !dinoMailReactionPaused) {
    updateDinoMailReactionSound(now);
  }
}

static void drawDinoMailReactionFrame(uint32_t elapsedMs) {
  int eyeX = 0;
  int eyeY = 0;
  int eyeHeight = EYE_SIZE;

  switch (dinoMailReactionCode) {
    case DINOMAIL_EMOJI_CODE_2:
      eyeY = (elapsedMs / 240) % 2 == 0 ? -5 : 5;
      break;
    case DINOMAIL_EMOJI_CODE_3: {
      uint8_t phase = (elapsedMs / 110) % 4;
      eyeX = (phase == 0 || phase == 3) ? -4 : 4;
      eyeY = (phase < 2) ? -3 : 3;
      eyeHeight = 96;
      break;
    }
    case DINOMAIL_EMOJI_CODE_4: {
      const uint32_t halfDuration = 1500;
      if (elapsedMs < halfDuration) {
        float progress = easeInOut01((float)elapsedMs / halfDuration);
        eyeHeight = EYE_SIZE - (int)(progress * (EYE_SIZE - 4));
      } else {
        float progress = easeInOut01((float)(elapsedMs - halfDuration) / halfDuration);
        eyeHeight = 4 + (int)(progress * (EYE_SIZE - 4));
      }
      break;
    }
    case DINOMAIL_EMOJI_CODE_6: {
      uint8_t phase = (elapsedMs / 90) % 4;
      eyeX = (phase == 0 || phase == 3) ? -3 : 3;
      eyeY = (phase < 2) ? -2 : 2;
      break;
    }
    default:
      break;
  }

  if (dinoMailReactionDrawn &&
      eyeX == dinoMailReactionEyeX && eyeY == dinoMailReactionEyeY &&
      eyeHeight == dinoMailReactionEyeHeight) return;

  if (dinoMailReactionDrawn) {
    clearDinoMailReactionFrame();
  } else {
    clearEyeRegion(curX, curY);
    if (curX != 0 || curY != 0) clearEyeRegion(0, 0);
  }

  switch (dinoMailReactionCode) {
    case DINOMAIL_EMOJI_CODE_1:
      drawDinoMailHeartEyes(eyeX, eyeY);
      break;
    case DINOMAIL_EMOJI_CODE_2:
      drawSleepLines(10, eyeX, eyeY, COL_HAPPY);
      break;
    case DINOMAIL_EMOJI_CODE_3:
      drawDinoMailSurpriseEyes(eyeX, eyeY);
      break;
    case DINOMAIL_EMOJI_CODE_4:
      drawHappyRectEyes(eyeHeight, eyeX, eyeY, COL_HAPPY);
      break;
    case DINOMAIL_EMOJI_CODE_6:
      drawAngryRectEyes(EYE_SIZE, eyeX, eyeY, COL_HAPPY);
      break;
    default:
      return;
  }

  dinoMailReactionEyeX = eyeX;
  dinoMailReactionEyeY = eyeY;
  dinoMailReactionEyeHeight = eyeHeight;
  dinoMailReactionDrawn = true;
}

static int friendBounceOffset(uint32_t elapsedMs) {
  if (DINO_REUNION_SQUASH_PIXELS > 0) return 0;

  const uint32_t BOUNCE_MS = DINO_REUNION_BOUNCE_SEGMENT_MS;
  if (elapsedMs >= BOUNCE_MS * 2) return 0;

  uint32_t phase = elapsedMs % BOUNCE_MS;
  uint32_t halfBounce = BOUNCE_MS / 2;
  if (phase < halfBounce) {
    return -(int)((DINO_FRIEND_EXCITEMENT_BOUNCE_PIXELS * phase) / halfBounce);
  }
  return -(int)((DINO_FRIEND_EXCITEMENT_BOUNCE_PIXELS *
                 (BOUNCE_MS - phase)) / halfBounce);
}

static int friendReunionEyeHeight(uint32_t elapsedMs) {
  if (DINO_REUNION_SQUASH_PIXELS <= 0) return EYE_SIZE;

  const uint32_t cycleMs = DINO_REUNION_SQUASH_CYCLE_MS;
  const uint32_t halfCycleMs = cycleMs / 2;
  uint32_t phase = elapsedMs % cycleMs;
  uint32_t squashPhase = phase < halfCycleMs ? phase : cycleMs - phase;
  int squash = (int)((DINO_REUNION_SQUASH_PIXELS * squashPhase) / halfCycleMs);
  return EYE_SIZE - squash;
}

static int friendReunionGlanceOffset(uint32_t elapsedMs) {
  if (elapsedMs < DINO_REUNION_GLANCE_START_MS ||
      elapsedMs >= DINO_REUNION_GLANCE_START_MS + DINO_REUNION_GLANCE_DURATION_MS) {
    return 0;
  }
  return DINO_REUNION_GLANCE_PIXELS;
}

/* ===================== SETUP ===================== */
void setup() {

  Serial.begin(115200);
  delay(150);

  Serial.println();
  Serial.println("====================");
  Serial.println("Dino Buddy");
  Serial.print("Name: ");
  Serial.println(dinoName);
  Serial.print("Version: ");
  Serial.println(dinoVersion);
  Serial.println("====================");

  pinMode(BUZZER_PIN, OUTPUT);

  backlightInit();
  setBacklight(255);

  if (!gfx->begin()) while (1) delay(100);

  gfx->fillScreen(COL_BG);

  gfx->setTextColor(COL_TEXT);
  gfx->setTextSize(2);

  gfx->setCursor(70, 110);
  gfx->println("Hi!");

  gfx->setCursor(45, 150);
  gfx->print("I'm ");
  gfx->println(dinoName);

  delay(2000);

  gfx->fillScreen(COL_BG);

  randomSeed((uint32_t)esp_random());

  Wire.begin(QMI_SDA, QMI_SCL);
  Wire.setClock(400000);

  imuOK = imu.begin(QMI_SDA, QMI_SCL);
  Serial.printf("imuOK=%d\n", imuOK ? 1 : 0);

  if (imuOK) {
    imu.enableSensors(QMI8658_ENABLE_ACCEL);
    imu.enableWakeOnMotion(32); // optional
    Serial.println("QMI8658 OK (accel enabled)");
  } else {
    Serial.println("QMI8658 NOT FOUND");
  }

  touchOK = CST816T->begin(400000);
  if (touchOK) {
    CST816T->IIC_Write_Device_State(
      CST816T->Arduino_IIC_Touch::Device::TOUCH_DEVICE_INTERRUPT_MODE,
      CST816T->Arduino_IIC_Touch::Device_Mode::TOUCH_DEVICE_INTERRUPT_PERIODIC
    );
    CST816T->IIC_Interrupt_Flag = false;
  } else {
    Serial.println("CST816T NOT FOUND");
  }

  uint32_t now = millis();
  lastActive = now;

  mood = MOOD_HAPPY;
  blinkState = OPEN;
  phaseStart = now;
  scheduleNextBlink(now);
  pickNewLook();

  clearEyeRegion(0, 0);
  drawHappyRectEyes(EYE_SIZE, 0, 0, COL_HAPPY);

  prevEyeH = EYE_SIZE;
  prevEyeColor = COL_HAPPY;
  prevMood = MOOD_HAPPY;

  beepHappy();
  Serial.print("Hello! I am ");
  Serial.println(dinoName);

  startFriendDiscovery();
}

static const int16_t DINOMAIL_TILE_X[3] = {4, 82, 160};
static const int16_t DINOMAIL_TILE_Y[2] = {36, 132};
static const int16_t DINOMAIL_TILE_W = 76;
static const int16_t DINOMAIL_TILE_H = 88;
static const uint16_t DINOMAIL_ICON_COLORS[6] = {
  0xF81F, 0xFFE0, 0xFD20, 0x07FF, 0xF800, 0x07E0
};

static bool dinoMailMenuHasPriorityConflict() {
  return mood == MOOD_DIZZY || friendExcitementActive ||
         dinoMailReactionCode != 0;
}

static void drawDinoMailIcon(uint8_t code, int16_t cx, int16_t cy,
                             uint16_t color) {
  switch (code) {
    case 1:
      gfx->fillCircle(cx - 8, cy - 5, 9, color);
      gfx->fillCircle(cx + 8, cy - 5, 9, color);
      gfx->fillTriangle(cx - 17, cy, cx + 17, cy, cx, cy + 19, color);
      break;
    case 2:
      gfx->drawCircle(cx, cy, 17, color);
      gfx->fillCircle(cx - 7, cy - 4, 2, color);
      gfx->fillCircle(cx + 7, cy - 4, 2, color);
      gfx->drawLine(cx - 10, cy + 5, cx - 5, cy + 9, color);
      gfx->drawLine(cx - 5, cy + 9, cx, cy + 5, color);
      gfx->drawLine(cx, cy + 5, cx + 5, cy + 9, color);
      gfx->drawLine(cx + 5, cy + 9, cx + 10, cy + 5, color);
      break;
    case 3:
      gfx->drawCircle(cx, cy, 17, color);
      gfx->fillCircle(cx - 6, cy - 5, 3, color);
      gfx->fillCircle(cx + 6, cy - 5, 3, color);
      gfx->drawCircle(cx, cy + 7, 4, color);
      break;
    case 4:
      gfx->fillCircle(cx - 2, cy, 17, color);
      gfx->fillCircle(cx + 8, cy - 6, 16, COL_BG);
      gfx->drawLine(cx + 11, cy - 15, cx + 20, cy - 15, color);
      gfx->drawLine(cx + 20, cy - 15, cx + 11, cy - 6, color);
      gfx->drawLine(cx + 11, cy - 6, cx + 20, cy - 6, color);
      gfx->drawLine(cx + 16, cy + 1, cx + 23, cy + 1, color);
      gfx->drawLine(cx + 23, cy + 1, cx + 16, cy + 8, color);
      gfx->drawLine(cx + 16, cy + 8, cx + 23, cy + 8, color);
      break;
    case 5:
      gfx->fillTriangle(cx, cy - 18, cx - 5, cy - 7, cx + 5, cy - 7, color);
      gfx->fillTriangle(cx + 17, cy - 8, cx + 7, cy - 4, cx + 12, cy + 4, color);
      gfx->fillTriangle(cx - 17, cy + 6, cx - 7, cy + 1, cx - 12, cy - 5, color);
      gfx->fillCircle(cx - 8, cy + 11, 3, color);
      gfx->fillCircle(cx + 9, cy + 9, 3, color);
      gfx->fillCircle(cx + 1, cy - 2, 3, DINOMAIL_ICON_COLORS[1]);
      break;
    case 6:
      gfx->fillRoundRect(cx - 17, cy - 12, 34, 28, 8, color);
      gfx->fillTriangle(cx - 12, cy - 12, cx - 6, cy - 23, cx, cy - 12, color);
      gfx->fillTriangle(cx + 1, cy - 12, cx + 8, cy - 23, cx + 13, cy - 12, color);
      gfx->fillCircle(cx - 7, cy - 3, 2, COL_BG);
      gfx->fillCircle(cx + 7, cy - 3, 2, COL_BG);
      gfx->drawLine(cx - 7, cy + 8, cx + 7, cy + 8, COL_BG);
      break;
  }
}

static void drawDinoMailMenu() {
  clearEyeRegion(curX, curY);
  clearEyeRegion(curX + shakeX, curY + shakeY);
  gfx->fillRect(0, 0, LCD_WIDTH, 30, COL_BG);
  gfx->setTextColor(COL_TEXT);
  gfx->setTextSize(2);
  gfx->setCursor(55, 10);
  gfx->print("DinoMail");

  static const char *labels[6] = {
    "LOVE", "GIGGLE", "BOO", "SLEEPY", "PARTY", "ROAR"
  };
  for (uint8_t code = 1; code <= DINOMAIL_EMOJI_COUNT; code++) {
    uint8_t index = code - 1;
    int16_t x = DINOMAIL_TILE_X[index % 3];
    int16_t y = DINOMAIL_TILE_Y[index / 3];
    gfx->fillRoundRect(x, y, DINOMAIL_TILE_W, DINOMAIL_TILE_H, 8, COL_BG);
    gfx->drawRoundRect(x, y, DINOMAIL_TILE_W, DINOMAIL_TILE_H, 8,
                       DINOMAIL_ICON_COLORS[index]);
    drawDinoMailIcon(code, x + DINOMAIL_TILE_W / 2, y + 31,
                     DINOMAIL_ICON_COLORS[index]);
    gfx->setTextColor(COL_TEXT);
    gfx->setTextSize(1);
    int16_t labelX = x + (DINOMAIL_TILE_W - (int16_t)strlen(labels[index]) * 6) / 2;
    gfx->setCursor(labelX, y + 66);
    gfx->print(labels[index]);
  }

  gfx->fillRect(0, 228, LCD_WIDTH, 52, COL_BG);
  gfx->setTextColor(COL_HAPPY);
  gfx->setTextSize(1);
  gfx->setCursor(21, 244);
  gfx->print("Tap a dino message");
}

static void clearDinoMailMenu() {
  for (uint8_t row = 0; row < 2; row++) {
    for (uint8_t col = 0; col < 3; col++) {
      gfx->fillRect(DINOMAIL_TILE_X[col], DINOMAIL_TILE_Y[row],
                    DINOMAIL_TILE_W, DINOMAIL_TILE_H, COL_BG);
    }
  }
  gfx->fillRect(0, 0, LCD_WIDTH, 30, COL_BG);
  gfx->fillRect(0, 228, LCD_WIDTH, 52, COL_BG);
  clearEyeRegion(curX, curY);
  clearEyeRegion(curX + shakeX, curY + shakeY);
}

static void closeDinoMailMenu() {
  if (!dinoMailMenuOpen) return;
  dinoMailMenuOpen = false;
  dinoMailMenuConfirming = false;
  if (dinoMailMenuDrawn) clearDinoMailMenu();
  dinoMailMenuDrawn = false;
  forceRedraw();
}

static void showDinoMailMenuConfirmation(bool sent, uint32_t now) {
  gfx->fillRect(0, 228, LCD_WIDTH, 52, COL_BG);
  gfx->setTextColor(sent ? COL_HAPPY : DINOMAIL_ICON_COLORS[0]);
  gfx->setTextSize(2);
  gfx->setCursor(sent ? 83 : 53, 242);
  gfx->print(sent ? "SENT!" : "NOT SENT");
  dinoMailMenuConfirming = true;
  dinoMailMenuConfirmUntil = now + 900;
}

static void handleDinoMailMenuTap(int16_t x, int16_t y, uint32_t now) {
  dinoMailMenuLastActivityMs = now;
  if (x < DINOMAIL_TILE_X[0] || x >= DINOMAIL_TILE_X[2] + DINOMAIL_TILE_W ||
      y < DINOMAIL_TILE_Y[0] || y >= DINOMAIL_TILE_Y[1] + DINOMAIL_TILE_H) {
    closeDinoMailMenu();
    return;
  }

  int8_t col = -1;
  int8_t row = -1;
  for (uint8_t i = 0; i < 3; i++) {
    if (x >= DINOMAIL_TILE_X[i] && x < DINOMAIL_TILE_X[i] + DINOMAIL_TILE_W) {
      col = (int8_t)i;
      break;
    }
  }
  for (uint8_t i = 0; i < 2; i++) {
    if (y >= DINOMAIL_TILE_Y[i] && y < DINOMAIL_TILE_Y[i] + DINOMAIL_TILE_H) {
      row = (int8_t)i;
      break;
    }
  }
  if (col < 0 || row < 0) {
    closeDinoMailMenu();
    return;
  }

  uint8_t code = (uint8_t)(row * 3 + col + 1);
  bool sent = sendTestDinoMailEmoji(code, now);
  showDinoMailMenuConfirmation(sent, now);
}

static void processDinoMailTouch(uint32_t now) {
  bool pressed = false;
  int16_t x = 0;
  int16_t y = 0;
  if (!readTouchSample(now, pressed, x, y)) return;

  if (pressed) {
    if (!touchGestureDown) {
      touchGestureDown = true;
      touchGestureStartedAt = now;
      touchGestureX = x;
      touchGestureY = y;
      touchGestureConsumed = false;
      touchGestureStartedInMenu = dinoMailMenuOpen;
      if (dinoMailMenuOpen) dinoMailMenuLastActivityMs = now;
    } else {
      touchGestureX = x;
      touchGestureY = y;
    }

    if (!touchGestureConsumed &&
        now - touchGestureStartedAt >= 800) {
      touchGestureConsumed = true;
      if (!touchGestureStartedInMenu && !dinoMailMenuOpen &&
          !dinoMailMenuHasPriorityConflict()) {
        dinoMailMenuOpen = true;
        dinoMailMenuLastActivityMs = now;
        lastActive = now;
        if (mood == MOOD_SLEEP) {
          mood = MOOD_HAPPY;
          setBacklight(255);
          forceRedraw();
        }
      }
    }
    return;
  }

  if (!touchGestureDown) return;
  touchGestureDown = false;
  if (touchGestureConsumed) return;

  if (dinoMailMenuOpen) {
    if (touchGestureStartedInMenu) {
      handleDinoMailMenuTap(touchGestureX, touchGestureY, now);
    }
    return;
  }

  lastActive = now;
  if (mood == MOOD_SLEEP) {
    mood = MOOD_HAPPY;
    setBacklight(255);
    forceRedraw();
    blinkState = OPEN;
    phaseStart = now;
    scheduleNextBlink(now);
    pickNewLook();
  }
  beepHappy();
}

/* ===================== LOOP ===================== */
void loop() {
  uint32_t now = millis();
  processFriendDiscovery(now);
  expireDinoMailPendingAcks(now);
  processDinoMailSerialCommands(now);
  processDinoMailTouch(now);

  float ax=0, ay=0, az=0, dsum=0;
  bool looksMg = false;

  uint32_t pollMs = (mood == MOOD_SLEEP) ? 25 : 60;
  bool gotSample = sampleAccel(now, pollMs, ax, ay, az, dsum, looksMg);

  /* -------- DIZZY trigger (shake-only, tap resistant) -------- */
  static uint8_t shakeHits = 0;
  static uint32_t shakeWindowStart = 0;
  static uint32_t shakeCooldownUntil = 0;

  const uint32_t SHAKE_WINDOW_MS = 400;     // hits must be tight (shake rhythm)
  const uint32_t SHAKE_COOLDOWN_MS = 1000;   // prevents re-trigger spam
  const uint8_t  SHAKE_REQUIRED_HITS = 7;   // higher = harder to trigger (tap-resistant)

  if (gotSample && (int32_t)(now - shakeCooldownUntil) >= 0) {
    float shakeThr = looksMg ? SHAKE_DELTA_MG : SHAKE_DELTA_MS2;
    bool spike = (dsum > shakeThr);

    if (spike) {
      if (shakeHits == 0) shakeWindowStart = now;
      shakeHits++;

      // If window expired, restart counting (single tap won't accumulate)
      if (now - shakeWindowStart > SHAKE_WINDOW_MS) {
        shakeWindowStart = now;
        shakeHits = 1;
      }
    } else {
      // If we drifted past window with no spikes, reset
      if (shakeHits > 0 && (now - shakeWindowStart > SHAKE_WINDOW_MS)) shakeHits = 0;
    }
  }

  if (shakeHits >= SHAKE_REQUIRED_HITS) {
    shakeHits = 0;
    shakeCooldownUntil = now + SHAKE_COOLDOWN_MS;

    dizzyUntil = now + DIZZY_DURATION_MS;
    if (mood != MOOD_DIZZY) {
      if (friendExcitementDrawn) {
        clearFriendExcitementFrame();
        friendExcitementDrawn = false;
      }
      mood = MOOD_DIZZY;

      // KEY FIX: wipe old rounded-rect pads so there are NO blocks behind spirals
      clearFullEyePads();

      forceRedraw();
      setBacklight(255);
      beepDizzy();
    }
    lastActive = now;
  }

  if (mood == MOOD_DIZZY && (int32_t)(now - dizzyUntil) >= 0) {
    mood = MOOD_HAPPY;
    forceRedraw();
    lastActive = now;
  }

  /* -------- Wake logic (sleep only) -------- */
  static uint8_t motionHits = 0;
  bool motionRaw = false;
  if (gotSample) {
    float wakeThr = looksMg ? WAKE_DELTA_MG : WAKE_DELTA_MS2;
    motionRaw = (dsum > wakeThr);
  }

  // require 2 consecutive hits to wake from sleep (reduces false wakes)
  if (mood == MOOD_SLEEP) motionHits = motionRaw ? (uint8_t)min(2, motionHits + 1) : 0;
  else motionHits = 0;

  bool motion = (mood == MOOD_SLEEP) ? (motionHits >= 2) : motionRaw;

  if (motion) {
    lastActive = now;
    if (mood == MOOD_SLEEP) {
      mood = MOOD_HAPPY;
      setBacklight(255);
      forceRedraw();
      blinkState = OPEN;
      phaseStart = now;
      scheduleNextBlink(now);
      pickNewLook();
      beepHappy();
    }
  }

  /* -------- Mood logic (skip during dizzy) -------- */
  if (mood != MOOD_DIZZY) {
    uint32_t idle = now - lastActive;

    uint8_t newMood;
    if (idle >= SLEEP_AFTER_MS) newMood = MOOD_SLEEP;
    else if (idle >= ANGRY_AFTER_MS) newMood = MOOD_ANGRY;
    else newMood = MOOD_HAPPY;

    if (newMood != mood) {
      mood = newMood;
      forceRedraw();
      if (mood == MOOD_SLEEP) sleepStarted = now;
      else if (mood == MOOD_ANGRY) beepAngry();
    }
  }

  uint32_t reactionNow = millis();
  if (friendReunionPending) {
    friendReunionPending = false;
    startFriendGreeting(reactionNow);
    if (mood == MOOD_DIZZY) friendExcitementPending = true;
    else startFriendExcitement(reactionNow);
  }
  updateFriendGreeting(reactionNow);
  if (friendExcitementPending && mood != MOOD_DIZZY) {
    startFriendExcitement(reactionNow);
  }

  if (friendExcitementActive) {
    if (mood == MOOD_DIZZY && !friendExcitementPaused) {
      friendExcitementPaused = true;
      friendExcitementPauseStarted = reactionNow;
    } else if (mood != MOOD_DIZZY && friendExcitementPaused) {
      uint32_t pausedMs = reactionNow - friendExcitementPauseStarted;
      friendExcitementUntil += pausedMs;
      friendExcitementStarted += pausedMs;
      friendExcitementPaused = false;
    }
  }

  processDinoMailReactions(reactionNow);
  uint32_t excitementNow = millis();

  /* -------- frame pacing -------- */
  uint32_t frameMS =
    (mood == MOOD_SLEEP) ? FRAME_MS_SLEEP :
    (mood == MOOD_DIZZY) ? FRAME_MS_DIZZY :
    FRAME_MS_AWAKE;

  static uint32_t lastDraw = 0;
  if (now - lastDraw < frameMS) return;
  lastDraw = now;

  if (friendExcitementActive && !friendExcitementPaused &&
      (int32_t)(excitementNow - friendExcitementUntil) >= 0) {
    if (friendExcitementDrawn) clearFriendExcitementFrame();
    friendExcitementActive = false;
    friendExcitementDrawn = false;
    forceRedraw();
  }

  if (dinoMailMenuOpen && dinoMailMenuHasPriorityConflict()) {
    closeDinoMailMenu();
  }
  if (dinoMailMenuOpen &&
      ((dinoMailMenuConfirming &&
        (int32_t)(excitementNow - dinoMailMenuConfirmUntil) >= 0) ||
       excitementNow - dinoMailMenuLastActivityMs >= 10000)) {
    closeDinoMailMenu();
  }

  /* ===================== RENDER ===================== */
  if (mood == MOOD_DIZZY) {
    static int prevWobX = 0, prevWobY = 0;

    int wobX = (int)((now / 50) % 3) - 1;
    int wobY = (int)((now / 70) % 3) - 1;

    // clear last frame circles only (fast, no flashing)
    clearDizzyCircles(prevWobX, prevWobY);

    // draw current spirals
    drawDizzyEyes(now, wobX, wobY);

    prevWobX = wobX;
    prevWobY = wobY;

    setBacklight(255);
    return;
  }

  if (friendExcitementActive) {
    uint32_t elapsedMs = excitementNow - friendExcitementStarted;
    int pairW = EYE_SIZE * 2 + EYE_GAP;
    int centeredX = (gfx->width() - pairW) / 2;
    int minEyeX = 10 - centeredX;
    int maxEyeX = gfx->width() - 10 - pairW - centeredX;
    int eyeX = clampi(curX + friendReunionGlanceOffset(elapsedMs), minEyeX, maxEyeX);
    int eyeY = curY + friendBounceOffset(elapsedMs);
    int eyeHeight = friendReunionEyeHeight(elapsedMs);
    uint8_t sparklePhase =
      (uint8_t)((elapsedMs / DINO_REUNION_SPARKLE_INTERVAL_MS) % 2U);

    if (!friendExcitementDrawn) {
      clearEyeRegion(curX, curY);
      friendExcitementDrawn = true;
      friendExcitementEyeX = eyeX;
      friendExcitementEyeY = eyeY;
      friendExcitementEyeHeight = eyeHeight;
      friendExcitementSparklePhase = sparklePhase;
      drawHappyRectEyes(eyeHeight, eyeX, eyeY, COL_HAPPY);
      drawFriendSparkles(eyeX, eyeY, eyeHeight, sparklePhase, COL_HAPPY);
    } else if (eyeX != friendExcitementEyeX || eyeY != friendExcitementEyeY ||
               eyeHeight != friendExcitementEyeHeight) {
      clearFriendExcitementFrame();
      friendExcitementEyeX = eyeX;
      friendExcitementEyeY = eyeY;
      friendExcitementEyeHeight = eyeHeight;
      friendExcitementSparklePhase = sparklePhase;
      drawHappyRectEyes(eyeHeight, eyeX, eyeY, COL_HAPPY);
      drawFriendSparkles(eyeX, eyeY, eyeHeight, sparklePhase, COL_HAPPY);
    } else if (sparklePhase != friendExcitementSparklePhase) {
      drawFriendSparkles(friendExcitementEyeX, friendExcitementEyeY,
                         friendExcitementEyeHeight,
                         friendExcitementSparklePhase, COL_BG);
      friendExcitementSparklePhase = sparklePhase;
      drawFriendSparkles(friendExcitementEyeX, friendExcitementEyeY,
                         friendExcitementEyeHeight, sparklePhase, COL_HAPPY);
    }
    setBacklight(255);
    return;
  }

  if (dinoMailReactionCode != 0 && !dinoMailReactionPaused) {
    drawDinoMailReactionFrame(excitementNow - dinoMailReactionStarted);
    return;
  }

  if (dinoMailMenuOpen) {
    if (!dinoMailMenuDrawn) {
      drawDinoMailMenu();
      dinoMailMenuDrawn = true;
    }
    return;
  }

  if (mood == MOOD_SLEEP) {
    // gentle breathing backlight + thin lines
    float s = 0.5f - 0.5f * cosf(2.0f * 3.14159265f * (float)((now - sleepStarted) % 2200) / 2200.0f);
    int lineH = 3 + (int)(s * 5.0f);
    uint8_t bl = 18 + (uint8_t)(s * 40.0f);
    setBacklight(bl);

    if (lineH != prevEyeH || prevMood != MOOD_SLEEP) {
      clearEyeRegion(curX, curY);
      drawSleepLines(lineH, curX, curY, COL_HAPPY);
      prevEyeH = lineH;
      prevEyeColor = COL_HAPPY;
      prevMood = MOOD_SLEEP;
    }
    return;
  }

  // awake
  setBacklight(255);
  updateAngryShake(now);

  prevX = curX; prevY = curY;
  stepLook();

  int openPct = clampi(blinkOpenPct(now), 0, 100);
  int eyeH = (EYE_SIZE * openPct) / 100;
  uint16_t color = (mood == MOOD_ANGRY) ? COL_ANGRY : COL_HAPPY;

  bool needDraw =
    (openPct != prevOpenPct) ||
    (curX != prevX) || (curY != prevY) ||
    (prevMood != mood) ||
    (prevEyeColor != color) ||
    (shakeX != prevShakeX) || (shakeY != prevShakeY);

  if (needDraw) {
    clearEyeRegion(prevX + prevShakeX, prevY + prevShakeY);

    if (mood == MOOD_ANGRY) {
      int angryH = max(1, (eyeH * 78) / 100);
      drawAngryRectEyes(angryH, curX + shakeX, curY + shakeY, color);
      prevEyeH = angryH;
    } else {
      drawHappyRectEyes(eyeH, curX, curY, color);
      prevEyeH = eyeH;
    }

    prevOpenPct = openPct;
    prevEyeColor = color;
    prevMood = mood;
    prevShakeX = shakeX;
    prevShakeY = shakeY;
  }

  // blink state machine
  uint32_t closeMs = (mood == MOOD_ANGRY) ? 110 : 140;
  uint32_t holdMs  = (mood == MOOD_ANGRY) ?  60 :  80;
  uint32_t openMs  = (mood == MOOD_ANGRY) ? 130 : 160;

  if (blinkState == OPEN && now >= nextBlink) { pickNewLook(); blinkState = CLOSING; phaseStart = now; }
  else if (blinkState == CLOSING && (now - phaseStart) >= closeMs) { blinkState = HOLDING; phaseStart = now; }
  else if (blinkState == HOLDING && (now - phaseStart) >= holdMs) { blinkState = OPENING; phaseStart = now; }
  else if (blinkState == OPENING && (now - phaseStart) >= openMs) { blinkState = OPEN; phaseStart = now; scheduleNextBlink(now); }
}
