#pragma once
#include <Arduino.h>

// Native NEXUS UI and notification state. No network backend or microphone
// recording is enabled by this module.
enum class NexusAiState : uint8_t { Idle, Listening, Thinking, Speaking, Reply };

void nexusInit();
void nexusBootGate();
bool nexusIsLocked();
bool nexusPinConfigured();
bool nexusBatteryEnabled();
int nexusBatteryThreshold();
bool nexusAiLedEnabled();
bool nexusAiBluePalette();
NexusAiState nexusLedAiState();
void nexusAiMenu();
void nexusVoiceMenu();
void nexusRemember(const String &answer);
uint8_t nexusVoiceLevel();
void nexusVoiceLevelSet(uint8_t level);
void nexusSettingsMenu();

// Future, optional assistant backend contract. Attach once before starting a
// worker; all requests/replies are bounded and non-blocking on the UI side.
struct NexusAiConfig {
    bool background;
    bool wakeEnabled;
    String wakePhrase;
};
bool nexusAiAttach();
bool nexusAiReady();
NexusAiConfig nexusAiReadConfig();
enum class NexusService : uint8_t {
    Ask, Health, Quake, Iss, Solar, Sun, Asteroid, Weather, Air, Mac, Play, Mute, Note, Transcribe, Speech, Memory, Live
};
bool nexusAiTakeRequest(char *output, size_t capacity, NexusService &service);
String nexusCall(NexusService service, const String &payload = "");
void nexusAiSetState(NexusAiState state);
void nexusAiPublishReply(const char *text);
void nexusTranslate();
