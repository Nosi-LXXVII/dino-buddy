# Dino Buddy Project Plan

The plan reflects the current shared firmware and its committed pre-release.
Rex and Spike continue to use one sketch, with profile-specific settings in
`firmware/DinoConfig.h`.

## Completed

### v0.1 — Expressive companion

- Animated eyes and happy, angry, sleep, and dizzy moods
- Accelerometer-based motion and shake reactions
- Buzzer sounds and startup greeting

### v0.2 — Dinosaur identity

- Dinosaur name and profile identity
- Shared Rex/Spike firmware with distinct eye colors and reunion personalities

### v0.3 — Touch interaction

- CST816T touch detection and touch reactions
- Touch-to-wake behavior
- 800 ms long-press DinoMail menu with six selectable messages

### v0.4 — Friend discovery

- ESP-NOW discovery using station MAC addresses
- Periodic HELLO broadcasts and missing-friend detection
- Independent reunion celebrations with personality-specific animation and sound

### DinoMail Stages 1–3 — Message exchange and reactions

- Versioned HELLO, EMOJI, and ACK packets
- MAC-address routing, packet validation, acknowledgement handling, and
  duplicate suppression
- Serial test command for message codes 1–6
- Received reactions for all six message codes
- Colorful touchscreen menu, sent feedback, outside-tap cancellation, and
  inactivity close

## Next milestones

### v0.5 — Friendship system

- Add a friendship meter or relationship state
- Define how discovery and messages affect friendship
- Decide whether friendship should persist across reboots before implementing
  storage

### v0.6 — Deeper personality

- Add occasional idle behaviors that distinguish Rex and Spike
- Keep the existing profile-specific reunion animation and sounds
- Keep new idle behaviors non-blocking and subordinate to sleep, dizzy, touch,
  and message reactions

### v1.0 — Two complete companions

- Polish reliable discovery and interaction between both dinosaurs
- Integrate friendship progression and personality into their interactions
- Verify the complete experience on both boards

## Future development

- Add Bluetooth connectivity for phone-linked features
- Add a countdown timer that can be set and controlled from the touchscreen
- React to incoming phone calls and text messages over Bluetooth; investigate
  the phone-side app, operating-system permissions, and Bluetooth support needed
  to deliver these notifications reliably
- Enable firmware updates through a webpage
- Let users customize the buddy's visual style (such as colors, skins, and
  accessories) and personality or behavior

## Out of scope for the current pre-release

- Friendship meter or persistent relationship data
- Random idle personality behaviors
- Additional emoji codes or a different DinoMail packet format
