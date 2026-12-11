# NEXUS 0.3

Build target lilygo-t-embed-cc1101, pending compilation and physical Plus board validation.
Native encoder PIN with four cells, current digit visible, previous masked; click advances and Back moves left. Existing PIN NVS retained. First enrollment remains local. No secure-boot claim.

Implemented source: live dashboard (opened from NEXUS), local status and allowlisted actions, single saved protocol up to six actions, local science reference, approximate Moon illumination, foreground relative microphone level meter with optional quick red warning, known Wi-Fi startup switch using Bruce settings. Sound is not calibrated in dB SPL; no continuous background mic, sound classification or recording. Existing LED-off settings override warning. Startup Wi-Fi preference preserved; no automatic reconnect worker added, to avoid competing with existing radio apps.

Prepared only: NEXUS LINK, iPhone and Mac companion integration, external device control, external digital twins, AI remote backend, voice/wake phrase, speech recognition/synthesis, translator provider, update UI (no OTA flash), external actions. Local actions only operate the device itself; no unrestricted remote commands. No credentials in repository. V0.2 retained. Existing menus untouched. Test encoder direction, PIN repeated clicks and back, microphone coexistence, LED restore, low battery, known Wi-Fi and storage before flashing. No binary built by this commit.
