#ifdef T_EMBED_1101
#include "nexus_voice.h"
#include "core/display.h"
#include "core/mykeyboard.h"
#include "core/scrollableTextArea.h"
#include "core/utils.h"
#include "modules/others/audio.h"
#include "nexus_bridge.h"
#include "nexus_runtime.h"
#include <WiFi.h>
bool primeRecord(int16_t *, size_t &, bool (*)(int16_t *, size_t));
bool primePlay(int16_t *, size_t, bool (*)(int16_t *, size_t));

namespace {
using S = NexusService;
bool listening, aborted, released;
size_t total;
uint32_t drawn;
tft_sprite *screen;
bool confirmVoice(const char *title, const char *action) {
    bool yes = false;
    std::vector<Option> v = {
        {"Annuler", []() {}              },
        {action,    [&]() { yes = true; }}
    };
    loopOptions(v, MENU_TYPE_SUBMENU, title);
    return yes && !nexusIsLocked() && !isSleeping && !isScreenOff;
}
void showVoice(const String &body) {
    if (!body.length() || nexusIsLocked()) return;
    ScrollableTextArea view("PRIME AI");
    view.fromString(body);
    view.show(true);
}
void coreFrame(int peak, size_t count) {
    auto &c = *screen;
    float t = millis() * 0.002f;
    uint16_t color = listening ? 0xd31f : 0x07ff;
    c.fillSprite(0x0042);
    c.setTextColor(color, 0x0042);
    c.setTextSize(1);
    c.drawString(listening ? "MIC ACTIF   /   LOCAL" : "VOIX SYNTHETIQUE   /   MAC", 10, 8, 1);
    c.drawString("PRIME AI", 253, 8, 1);
    c.drawFastHLine(10, 22, 300, 0x1287);
    for (int ring = 0; ring < 7; ring++) {
        float a = t + ring * 0.4488f;
        int px = 0, py = 0;
        for (int i = 0; i <= 40; i++) {
            float u = i * 0.15708f, r = 42 + peak / 22.f;
            float x = r * cosf(u), y = r * sinf(u) * sinf(a), z = r * sinf(u) * cosf(a);
            float scale = 155 / (180 - z);
            int nx = 100 + scale * (x * cosf(t) - y * sinf(t)), ny = 83 + scale * (x * sinf(t) + y * cosf(t));
            if (i) c.drawLine(px, py, nx, ny, z > 0 ? color : 0x2910);
            px = nx;
            py = ny;
        }
    }
    c.fillCircle(100, 83, 4 + peak / 32, 0xffff);
    c.setTextColor(0xe7ff, 0x0042);
    c.setTextSize(2);
    c.drawString(String(count / 16000.f, 1) + " s", 188, 55, 1);
    c.setTextSize(1);
    for (int i = 0; i < 16; ++i) c.fillRect(188 + 7 * i, 89, 5, 14, i * 16 < peak ? color : 0x11a5);
    c.drawString(listening ? "CLIC / TERMINER" : "CLIC / ARRETER", 188, 116, 1);
    c.fillRect(10, 141, 300 * count / total, 2, color);
    c.drawString("RETOUR / ANNULER", 10, 151, 1);
    c.pushSprite(0, 0);
}
bool progressVoice(int16_t *pcm, size_t n) {
    aborted = check(EscPress) || nexusIsLocked() || isSleeping || isScreenOff;
    if (aborted) return false;
    if (digitalRead(0) == HIGH) released = true;
    if (check(SelPress) && released) return false;
    int peak = 0;
    for (int i = 0; i < 800; i++) peak = std::max(peak, abs(int(pcm[i])));
    peak = std::min(255, 12 + peak / 32);
    nexusVoiceLevelSet(peak);
    if (millis() - drawn >= 75) {
        drawn = millis();
        coreFrame(peak, n);
    }
    return true;
}
bool audioSession(bool record) {
    if (isAudioPlaying() || nexusBridgeBusy()) return false;
    tft_sprite canvas(&tft);
    if (!canvas.createSprite(320, 170)) return false;
    screen = &canvas;
    listening = record;
    released = aborted = false;
    total = record ? 96000 : primeLength / 2;
    check(SelPress);
    check(EscPress);
    nexusAiSetState(record ? NexusAiState::Listening : NexusAiState::Speaking);
    coreFrame(0, 0);
    drawn = millis();
    auto *pcm = reinterpret_cast<int16_t *>(primeBuffer);
    size_t n = 0;
    bool ok = record ? primeRecord(pcm, n, progressVoice) : primePlay(pcm, total, progressVoice);
    if (record) primeLength = n * 2;
    nexusVoiceLevelSet(0);
    nexusAiSetState(NexusAiState::Idle);
    canvas.deleteSprite();
    screen = nullptr;
    tft.fillScreen(0);
    return ok && !aborted;
}
bool readyVoice() {
    if (!nexusAiReady() || !WiFi.isConnected() || nexusBridgeBusy() || tftWidth != 320 || tftHeight != 170) {
        displayWarning("Verifier pont, WiFi et paysage", true);
        return false;
    }
    if (!primeBuffer) primeBuffer = (uint8_t *)ps_malloc(primeCapacity);
    if (!primeBuffer) {
        displayError("PSRAM indisponible", true);
        return false;
    }
    primeErase();
    return true;
}
void speakVoice(const String &answer) {
    if (!answer.length() || answer.length() > 720 || nexusIsLocked()) return;
    if (!answer.startsWith("Error ") && !answer.startsWith("Rate limit") &&
        !answer.startsWith("Mac unreachable")) {
        nexusRemember(answer);
        if (bruceConfig.soundEnabled && bruceConfig.soundVolume && readyVoice()) {
            primeLength = answer.length();
            memcpy(primeBuffer, answer.c_str(), primeLength);
            String status = nexusCall(S::Speech, "ok");
            if (status == "PCM") {
                if (!audioSession(false) && !aborted) displayWarning("Audio indisponible", true);
            } else if (status.length()) showVoice(status);
            if (!nexusBridgeBusy()) primeErase();
        }
    }
    showVoice(answer);
}
void dialogue() {
    if (!readyVoice() || !confirmVoice("Capture locale 6 s", "Activer le micro")) return;
    if (!audioSession(true) || primeLength < 16000) {
        primeErase();
        if (!aborted) displayWarning("Micro ou capture trop courte", true);
        return;
    }
    if (!confirmVoice("Audio prive / Mac", "Transcrire sur mon Mac")) {
        primeErase();
        return;
    }
    String transcript = nexusCall(S::Transcribe, "ok");
    if (!nexusBridgeBusy()) primeErase();
    if (!transcript.startsWith("TXT ")) {
        showVoice(transcript);
        return;
    }
    String words = transcript.substring(4);
    showVoice(words);
    if (words == "musique" || words == "silence" || words == "etat du mac") {
        if (words == "etat du mac") showVoice(nexusCall(S::Mac));
        else if (
            confirmVoice("Commande Mac", words == "musique" ? "Basculer lecture / pause" : "Basculer le son")
        )
            showVoice(nexusCall(words == "musique" ? S::Play : S::Mute, "ok"));
        return;
    }
    if (words.startsWith("note ")) {
        if (confirmVoice("Notes.txt", "Ajouter sur le Mac"))
            showVoice(nexusCall(S::Note, words.substring(5)));
        return;
    }
    if (confirmVoice("API payante / texte", "Envoyer a OpenAI + lire")) speakVoice(nexusCall(S::Ask, words));
}
void liveVoice() {
    const char *names[] = {"ISS", "Seisme", "Kp", "Soleil", "Asteroides", "Meteo", "Air"};
    const char *keys[] = {"iss", "quake", "solar", "sun", "asteroid", "weather", "air"};
    std::vector<Option> v;
    for (int i = 0; i < 7; ++i)
        v.emplace_back(names[i], [&, i]() {
            if (readyVoice() && confirmVoice("API payante", "Expliquer les donnees + lire"))
                speakVoice(nexusCall(S::Live, keys[i]));
        });
    v.emplace_back("Retour", []() {});
    loopOptions(v, MENU_TYPE_SUBMENU, "AI LIVE / SOURCE");
}
} // namespace
void nexusVoiceMenu() {
    std::vector<Option> v = {
        {"Parler / 6 secondes",    dialogue },
        {"AI Live / 7 sources",    liveVoice},
        {"Aide commandes vocales",
         []() {
             showVoice(
                 "Dire musique, silence, etat du Mac ou note suivie du texte. Verifier la transcription. "
                 "Toute autre phrase peut devenir une question apres confirmation."
             );
         }                                  },
        {"Retour",                 []() {}  }
    };
    loopOptions(v, MENU_TYPE_SUBMENU, "PRIME VOICE");
    if (!nexusBridgeBusy()) {
        primeErase();
        free(primeBuffer);
        primeBuffer = nullptr;
    }
}
#endif
