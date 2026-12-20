#pragma once

#include <Arduino.h>

enum DinoMailType : uint8_t {
  DINOMAIL_TYPE_HELLO = 1,
  DINOMAIL_TYPE_EMOJI = 2,
  DINOMAIL_TYPE_ACK = 3
};

enum DinoMailEmojiCode : uint8_t {
  DINOMAIL_EMOJI_CODE_1 = 1,
  DINOMAIL_EMOJI_CODE_2 = 2,
  DINOMAIL_EMOJI_CODE_3 = 3,
  DINOMAIL_EMOJI_CODE_4 = 4,
  DINOMAIL_EMOJI_CODE_5 = 5,
  DINOMAIL_EMOJI_CODE_6 = 6
};

struct __attribute__((packed)) DinoMailPacket {
  uint8_t version;
  uint8_t type;
  uint8_t emojiCode;
  uint8_t reserved;
  uint32_t sequence;
  uint8_t senderMac[6];
  uint8_t recipientMac[6];
  char senderName[16];
};
static_assert(sizeof(DinoMailPacket) == 36, "Unexpected DinoMail packet size");

struct DinoMailRxEntry {
  DinoMailPacket packet;
  uint8_t sourceMac[6];
};

struct DinoMailSeenEntry {
  bool valid;
  uint8_t senderMac[6];
  uint32_t sequence;
};

struct DinoMailPendingAck {
  bool active;
  uint8_t peerMac[6];
  uint32_t sequence;
  uint32_t sentAt;
  uint8_t emojiCode;
};
