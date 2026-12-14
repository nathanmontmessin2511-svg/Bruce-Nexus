#ifdef T_EMBED_1101
#include "nexus_mission.h"
#include "core/display.h"
#include "core/led_control.h"
#include "core/mykeyboard.h"
#include "core/nexus_runtime.h"
#include "core/scrollableTextArea.h"
#include "core/utils.h"
#include "modules/others/mic.h"
#include "modules/rf/rf_utils.h"
#include <WiFi.h>
#include <memory>

void nexusPods();
namespace {
using S = NexusService;
using namespace Mission;
void readout(const char *title, const String &body) {
    if (!body.length()) return;
    ScrollableTextArea v(title);
    v.fromString(body);
    v.show(true);
}
bool approve(const char *title, const char *label) {
    bool yes = false;
    std::vector<Option> v = {
        {"Annuler", []() {}                 },
        {label,     [&yes]() { yes = true; }}
    };
    loopOptions(v, MENU_TYPE_SUBMENU, title);
    return yes;
}
void animate(View page, const String &data = "") {
    Model m;
    m.mode = page;
    if (page == Globe) {
        if (!data.length()) return;
        if (sscanf(data.c_str(), "@%f %f %17s %24s", &m.lat, &m.lon, m.tag, m.date) != 4 ||
            !std::isfinite(m.lat) || !std::isfinite(m.lon) || fabsf(m.lat) > 90 || fabsf(m.lon) > 180) {
            readout("EARTH", data);
            return;
        }
    }
    tft_sprite canvas(&tft);
    if (!canvas.createSprite(320, 170)) {
        displayError("Memoire insuffisante", true);
        return;
    }
    Scope<tft_sprite> view{canvas, m};
    if (page == Signal) {
        if (bruceConfigPins.rfModule != CC1101_SPI_MODULE || !initRfModule("rx", bruceConfigPins.rfFreq)) {
            canvas.deleteSprite();
            displayWarning("Verifier CC1101 SPI", true);
            return;
        }
        delay(12);
    }
    check(SelPress);
    check(EscPress);
    drainRotarySteps();
    bool held = true, dirty = true;
    uint32_t previous = millis(), sampleAt = previous - 200, stats = previous - 2000;
    while (!nexusIsLocked() && !isSleeping && !isScreenOff) {
        uint32_t now = millis();
        float dt = (now - previous) / 1000.f;
        previous = now;
        if (check(EscPress)) break;
        int d = bound(drainRotarySteps(), -40, 40);
        check(NextPress);
        check(PrevPress);
        if (d) {
            m.adjust(d);
            dirty = true;
        }
        if (digitalRead(0) == HIGH) held = false;
        if (check(SelPress) && !held) {
            held = true;
            if (page == Globe) {
                readout("SOURCE / UTC", data.substring(data.indexOf('\n') + 1));
                drainRotarySteps();
                check(EscPress);
                previous = millis();
                dt = 0;
            } else m.paused = !m.paused;
            dirty = true;
        }
        if (!m.paused) {
            if (page == Signal) {
                if (now - sampleAt >= uint32_t(m.control[Signal] * 50)) {
                    m.sample(ELECHOUSE_cc1101.getRssi());
                    sampleAt = now;
                    dirty = true;
                }
            } else {
                if (page == Reactor && now - stats >= 2000) {
                    stats = now;
                    m.battery = getBattery();
                    m.heap = ESP.getFreeHeap() / 1024;
                    m.cpu = ESP.getCpuFreqMHz();
                }
                m.t += dt * (page == Reactor ? m.cpu / 240.f : 1.f);
                dirty = true;
            }
        }
        if (dirty) {
            view.draw();
            canvas.pushSprite(0, 0);
            int level = page == Signal && m.samples ? bound((m.trace[(m.samples - 1) % 160] + 115) / 10, 0, 8)
                        : page == Reactor           ? bound((m.battery + 12) / 13, 0, 8)
                                                    : 1 + int(3.5f * (1 + sinf(m.t * 2)));
            nexusLabLights(
                page == Chladni   ? 0xb048ff
                : page == Orbit   ? 0xffaf12
                : page == Reactor ? 0x97ff50
                                  : 0x10daff,
                level
            );
            dirty = false;
        }
        delay(m.paused || page == Signal ? 12 : 30);
    }
    if (page == Signal) deinitRfModule();
    canvas.deleteSprite();
    nexusLabLights(0, 0);
}
void earth() {
    std::vector<Option> v = {
        {"ISS / Globe",             []() { animate(Globe, nexusCall(S::Iss)); }            },
        {"Seisme M4.5+ / Globe",    []() { animate(Globe, nexusCall(S::Quake)); }          },
        {"Indice geomagnetique Kp", []() { readout("NOAA Kp", nexusCall(S::Solar)); }      },
        {"Flux solaire F10.7",      []() { readout("NOAA F10.7", nexusCall(S::Sun)); }     },
        {"Asteroides / 7 jours",    []() { readout("NASA / JPL", nexusCall(S::Asteroid)); }},
        {"Meteo / Globe",           []() { animate(Globe, nexusCall(S::Weather)); }        },
        {"Qualite air / Globe",     []() { animate(Globe, nexusCall(S::Air)); }            },
        {"Retour",                  []() {}                                                }
    };
    loopOptions(v, MENU_TYPE_SUBMENU, "EARTH / PONT MAC 0.7");
}
void mac() {
    std::vector<Option> v = {
        {"Charge CPU et RAM",       []() { readout("MAC", nexusCall(S::Mac)); }},
        {"Musique / Lecture-pause",
         []() {
             if (approve("Apple Music", "Confirmer lecture/pause"))
                 readout("MUSIC", nexusCall(S::Play, "ok"));
         }                                                                     },
        {"Son / Muet ou retablir",
         []() {
             if (approve("Son du Mac", "Confirmer changement")) readout("SON", nexusCall(S::Mute, "ok"));
         }                                                                     },
        {"Envoyer note au Mac",
         []() {
             String s = keyboard("", 160, "Note locale / Mac");
             s.trim();
             if (s.length() && s[0] != 27 && approve("Enregistrer sur Mac", "Envoyer la note"))
                 readout("NOTE", nexusCall(S::Note, s));
         }                                                                     },
        {"Retour",                  []() {}                                    }
    };
    loopOptions(v, MENU_TYPE_SUBMENU, "COMMAND CENTER");
}
void scientist(bool sound) {
    if (!nexusAiReady() || !WiFi.isConnected()) {
        displayWarning("Pont Mac et WiFi requis", true);
        return;
    }
    String result;
    if (sound) {
        if (!approve("Mesure locale / 32 ms", "Activer micro une fois")) return;
        std::unique_ptr<Spectrum> fft(new (std::nothrow) Spectrum{});
        if (!fft) {
            displayError("Memoire insuffisante", true);
            return;
        }
        displayTextLine("MICRO ACTIF / LOCAL", false);
        int16_t *pcm = nullptr;
        uint32_t rate = 0;
        if (!mic_capture_samples(512, 16000, 1, &pcm, &rate) || !pcm || rate != 16000) {
            free(pcm);
            displayError("Micro indisponible", true);
            return;
        }
        fft->sample(pcm);
        free(pcm);
        if (!fft->peak) {
            displayWarning("Aucun pic net", true);
            return;
        }
        result =
            "Pic FFT " + String(fft->peak * 31.25f, 2) + " Hz, 512 points, 16 kHz, Hann. Bande 31-4000 Hz.";
    } else {
        int b = getBattery();
        result = "ESP32-S3, CPU " + String(ESP.getCpuFreqMHz()) + " MHz, tas libre " +
                 String(ESP.getFreeHeap() / 1024) + " KiB";
        if (b > 0) result += ", batterie " + String(b) + "%";
    }
    readout("MESURE LOCALE", result);
    if (approve("Question API payante", "Envoyer ces valeurs a OpenAI")) {
        readout(
            "AI SCIENTIST",
            nexusCall(
                S::Ask,
                "En francais, explique la mesure, ses limites et propose une experience sure. " + result
            )
        );
    }
}
} // namespace
void nexusMission() {
    if (nexusIsLocked()) return;
    if (tftWidth != 320 || tftHeight != 170) {
        displayWarning("Paysage 320 x 170 requis", true);
        return;
    }
    while (!nexusIsLocked()) {
        std::vector<Option> v = {
            {"Reactor Core / 3D",         []() { animate(Reactor); }},
            {"Signal Lab / CC1101",
             []() {
                 String title = String(bruceConfigPins.rfFreq, 2) + " MHz / RX";
                 if (approve(title.c_str(), "Mesure RSSI de mon banc")) animate(Signal);
             }                                                      },
            {"Pods + Swarm / nRF24",      nexusPods                 },
            {"Earth Intelligence / Mac",  earth                     },
            {"Command Center / Mac",      mac                       },
            {"AI Scientist / Systeme",    []() { scientist(false); }},
            {"AI Scientist / Pic micro",  []() { scientist(true); } },
            {"Wave Lab / Interferences",  []() { animate(Wave); }   },
            {"Doppler / Source mobile",   []() { animate(Doppler); }},
            {"Chladni / Plaque vibrante", []() { animate(Chladni); }},
            {"Orbit Lab / Kepler",        []() { animate(Orbit); }  },
            {"Retour",                    []() {}                   }
        };
        int i = loopOptions(v, MENU_TYPE_SUBMENU, "MISSION CONTROL");
        if (i < 0 || i == int(v.size()) - 1) return;
    }
}
#endif
