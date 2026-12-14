#ifdef T_EMBED_1101
#include "core/display.h"
#include "core/led_control.h"
#include "core/nexus_runtime.h"
#include "core/sd_functions.h"
#include "core/utils.h"
#include "modules/NRF24/nrf_common.h"
#include "modules/others/mic.h"
#include <esp_random.h>
#include <mbedtls/md.h>
#include <mbedtls/platform_util.h>

namespace {
// Star topology. A Pod chooses a fresh challenge on each poll.
// Only a matching authenticated answer may drive the temporary LED layer.
struct Frame {
    uint8_t version, type, slot, level, scene, phase, battery, reserved;
    uint8_t challenge[12], mac[12];
};
static_assert(sizeof(Frame) == 32, "RF24 packet size");
struct Group {
    uint8_t key[32]{};
    ~Group() { mbedtls_platform_zeroize(key, sizeof key); }
    bool load() {
        if (!sdcardMounted && !setupSdCard()) return false;
        File f = SD.open("/nexus_pods.key", FILE_READ);
        return f && f.size() == sizeof key && f.read(key, sizeof key) == sizeof key;
    }
    bool sign(Frame &p, bool verify) {
        unsigned char out[32];
        auto md = mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
        if (!md || mbedtls_md_hmac(md, key, sizeof key, (const uint8_t *)&p, 20, out) != 0) return false;
        if (!verify) {
            memcpy(p.mac, out, 12);
            return true;
        }
        unsigned diff = 0;
        for (int i = 0; i < 12; i++) diff |= out[i] ^ p.mac[i];
        return diff == 0;
    }
};
constexpr uint32_t hues[] = {0x00caff, 0x98ff46, 0xbb43ff, 0xff8210};
const char *scenes[] = {"PULSE", "CASCADE", "AURORE", "BRAISE"};
uint32_t color(int scene, int phase) { return scene == 2 ? hues[(phase / 8) % 4] : hues[scene]; }
int level(int scene, int phase, int slot) {
    int i = (phase + (scene == 1 ? 32 - 4 * slot : 0)) % 32;
    return 1 + (i < 16 ? i : 31 - i) / 2;
}
void runPods(int slot, bool audio = false) {
    Group group;
    if (!group.load()) {
        displayWarning("SD / nexus_pods.key requis", true);
        return;
    }
    if (bruceConfigPins.NRF24_bus.checkConflict(GPIO_NUM_NC) || !nrf_start(NRF_MODE_SPI)) {
        displayError("nRF24 SPI indisponible", true);
        return;
    }
    auto &r = NRFradio;
    uint8_t addr[5] = {0xD6, 0x71, 0xC2, 0xAF, 0x25};
    r.stopListening();
    r.setChannel(68);
    r.setPALevel(RF24_PA_LOW);
    r.setDataRate(RF24_1MBPS);
    r.setCRCLength(RF24_CRC_16);
    r.setAutoAck(false);
    r.disableDynamicPayloads();
    r.setPayloadSize(sizeof(Frame));
    r.openWritingPipe(addr);
    r.openReadingPipe(1, addr);
    r.flush_rx();
    r.flush_tx();
    r.startListening();
    auto send = [&](Frame &p) {
        if (!group.sign(p, false)) return;
        r.stopListening();
        r.write(&p, sizeof p);
        r.startListening();
    };
    uint32_t seen[5]{}, lastPoll = 0, nextDelay = 0, lastDraw = 0, lastBattery = millis() - 5000;
    uint8_t battery[5]{};
    Frame poll{};
    bool pending = false;
    int scene = 0, brightness = 0;
    uint32_t lastMic = millis() - 250;
    int meter = 0;
    if (audio) displayTextLine("MICRO ACTIF / LEDs", false);
    check(EscPress);
    check(SelPress);
    drainRotarySteps();
    while (!nexusIsLocked() && !isSleeping && !isScreenOff && !check(EscPress)) {
        uint32_t now = millis();
        int d = drainRotarySteps() % 4;
        check(NextPress);
        check(PrevPress);
        if (!slot) scene = (scene + 4 + d) % 4;
        if (audio && now - lastMic >= 250) {
            lastMic = now;
            int16_t *pcm = nullptr;
            uint32_t rate = 0;
            if (!mic_capture_samples(256, 16000, 1, &pcm, &rate) || !pcm) {
                free(pcm);
                displayError("Micro indisponible", true);
                break;
            }
            int low = 32767, high = -32768;
            for (int i = 0; i < 256; i++) {
                if (pcm[i] < low) low = pcm[i];
                if (pcm[i] > high) high = pcm[i];
            }
            free(pcm);
            meter = 0;
            while (meter < 8 && high - low > (128 << meter)) ++meter;
        }
        if (slot && now - lastBattery >= 5000) {
            battery[slot] = getBattery();
            lastBattery = now;
        }
        if (slot && now - lastPoll >= nextDelay) {
            poll = {};
            poll.version = 7;
            poll.type = 1;
            poll.slot = slot;
            poll.battery = battery[slot];
            esp_fill_random(poll.challenge, sizeof poll.challenge);
            send(poll);
            pending = true;
            lastPoll = now;
            nextDelay = 190 + esp_random() % 80;
        }
        for (int i = 0; i < 3 && r.available(); i++) {
            Frame p{};
            r.read(&p, sizeof p);
            if (p.version != 7 || p.slot < 1 || p.slot > 4 || !group.sign(p, true)) continue;
            if (!slot && p.type == 1 && p.battery <= 100) {
                seen[p.slot] = now;
                battery[p.slot] = p.battery;
                p.type = 2;
                p.scene = scene;
                p.phase = (now / 100) % 32;
                p.level = audio ? meter : level(scene, p.phase, p.slot);
                delay(2);
                send(p);
            } else if (
                slot && p.slot == slot && p.type == 2 && pending && p.scene < 4 && p.level <= 8 &&
                memcmp(p.challenge, poll.challenge, 12) == 0
            ) {
                pending = false;
                seen[slot] = now;
                scene = p.scene;
                brightness = p.level;
                nexusLabLights(color(scene, p.phase), brightness);
            }
        }
        if (!slot)
            nexusLabLights(color(scene, (now / 100) % 32), audio ? meter : level(scene, (now / 100) % 32, 0));
        else if (now - seen[slot] > 1600) nexusLabLights(0, 0);
        if (!lastDraw || now - lastDraw >= 330) {
            lastDraw = now;
            tft.fillScreen(0x0042);
            tft.setTextSize(1);
            tft.setTextColor(0x271f, 0x0042);
            tft.drawCentreString(
                slot    ? "NEXUS / POD"
                : audio ? "MICRO ACTIF / LEDs"
                        : "SWARM / MAITRE",
                160,
                9,
                1
            );
            tft.setTextSize(2);
            tft.drawCentreString(scenes[scene], 160, 31, 1);
            tft.setTextSize(1);
            for (int j = 1; j <= 4; j++) {
                if (slot && j != slot) continue;
                int x = slot ? 160 : 38 + 81 * (j - 1);
                bool live = seen[j] && now - seen[j] < 1600;
                uint16_t c = live ? 0xaff0 : 0x7411;
                tft.drawLine(160, 55, x, 74, c);
                tft.drawCircle(x, 91, 16, c);
                tft.setTextColor(c, 0x0042);
                tft.drawCentreString(String(j), x, 87, 1);
                String state = live ? (battery[j] ? String(battery[j]) + "%" : "OK") : "--";
                tft.drawCentreString(state, x, 115, 1);
            }
            tft.setTextColor(0xe7ff, 0x0042);
            tft.drawCentreString(
                slot ? "Retour / Arreter" : "Molette / Scene   Retour / Arreter", 160, 149, 1
            );
        }
        delay(3);
    }
    r.stopListening();
    r.powerDown();
    nexusLabLights(0, 0);
}
} // namespace
void nexusPods() {
    std::vector<Option> v = {
        {"Annuler",           []() {}             },
        {"Maitre / Swarm",    []() { runPods(0); }},
        {"Swarm audio / MIC", []() {
             std::vector<Option> v = {
                 {"Annuler", []() {}}, {"Activer micro et partager niveau LED", []() { runPods(0, true); }}
             };
             loopOptions(v, MENU_TYPE_SUBMENU, "Sans enregistrement");
         }                     }
    };
    for (int i = 1; i <= 4; i++) v.emplace_back(String("Pod ") + i, [i]() { runPods(i); });
    loopOptions(v, MENU_TYPE_SUBMENU, "PODS / CLE PARTAGEE");
}
#endif
