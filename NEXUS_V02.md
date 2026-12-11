# NEXUS 0.2 — native prototype

Build target used by upstream for T-Embed CC1101: `lilygo-t-embed-cc1101`. Confirm the Plus hardware revision before flashing. This branch is a source prototype, not a validated binary.

- Native RGB notifications: boot PIN red, battery warning below configurable 35% by default (slow red/orange pulses become deeper red and more frequent as charge falls), then AI state, then Bruce's normal animation. Interactive RGB previews retain control. Normal blue breathe is applied once at first NEXUS setup. Existing firmware functions may temporarily suspend the LED renderer; the prototype needs hardware coexistence tests.
- PIN: choose four digits locally at first boot (ESC skips initial enrollment), or use NEXUS Settings. No shared or hardcoded PIN; a salted digest is stored in ESP32 NVS, not on the SD card. This is a basic local UI lock, not secure boot, encrypted storage, a password vault or protection against reflashing/physical access. Five failed attempts trigger a delay; there is no remote authentication claim.
- AI: native question, reply and LED preview screens, persistent background and wake-phrase preferences (off by default), an optional backend interface with a single-slot bounded request/reply queue. No actual model, HTTP service, microphone capture, local speech recognizer or wake-word listener is included. No credentials committed. The visual demo does not record audio.
- Future assistant backend: attach once before starting its worker; consume requests using nexusAiTakeRequest (provide at least 257 bytes), publish bounded replies using nexusAiPublishReply, update LED state using nexusAiSetState, and read settings with nexusAiReadConfig. Respect the background and wake opt-in; acquire/release audio resources and pause when locked or another app owns the mic. Keep voice activation local and visible; do not transmit ambient audio by default. Offline wake-word detection requires a compatible model and microphone integration; offline full AI is not promised.

## Validation checklist

1. Compile this branch separately for the selected board. Check RAM/flash and warnings.
2. On confirmed compatible hardware, first boot: set a temporary PIN, reboot, test wrong/correct PIN and cancel. Check power-off/on (not merely display sleep). Verify original menus still work.
3. Check red lock indicator, normal blue animation and configurable battery threshold; verify unknown battery does not raise an alert, and settings persist. Check previews, master LED off and resource coexistence.
4. Verify AI status explicitly says no backend, LED previews work without mic use, and background/wake settings persist without activating recording.
5. Keep original backup and never enter real account passwords into this prototype.
