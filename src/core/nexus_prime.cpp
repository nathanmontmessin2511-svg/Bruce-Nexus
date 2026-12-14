#ifdef T_EMBED_1101
#include "nexus_prime.h"
#include "core/display.h"
#include "core/led_control.h"
#include "core/nexus_runtime.h"
#include "modules/others/mic.h"
#include <memory>
#include <new>

void nexusPrimeLab() {
    if (nexusIsLocked()) return;
    if (tftWidth != 320 || tftHeight != 170) {
        displayWarning("Use 320 x 170 landscape", true);
        return;
    }
    std::unique_ptr<PrimeLab::Lab> lab(new (std::nothrow) PrimeLab::Lab{});
    tft_sprite canvas(&tft);
    if (!lab || !canvas.createSprite(320, 170)) {
        displayError("Prime Lab: memory low", true);
        return;
    }
    PrimeLab::Screen<tft_sprite> ui{canvas, *lab};
    struct Restore {
        ~Restore() { nexusLabLights(0, 0); }
    } restore;
    bool menu = true, held = true, dirty = true;
    uint32_t previous = millis();
    check(SelPress);
    check(EscPress);
    drainRotarySteps();
    while (!nexusIsLocked()) {
        uint32_t now = millis();
        float dt = (now - previous) / 1000.f;
        previous = now;
        int d = PrimeLab::bound(drainRotarySteps(), -40, 40);
        check(NextPress);
        check(PrevPress);
        bool go = check(SelPress), back = check(EscPress);
        if (digitalRead(0) == HIGH && digitalRead(6) == HIGH) held = false;
        if (held) go = back = false;
        if (go || back) held = true;
        if (back) {
            if (menu) break;
            menu = true;
            lab->paused = false;
            memset(lab->fft.history, 0, sizeof lab->fft.history);
            lab->fft.peak = 0;
        } else if (menu) {
            lab->page = (lab->page + 40 + d) % PrimeLab::count;
            if (go) {
                bool open = true;
                if (lab->page == 4) {
                    open = false;
                    std::vector<Option> v = {
                        {"Annuler",             []() {}                   },
                        {"Activer micro local", [&open]() { open = true; }}
                    };
                    loopOptions(v, MENU_TYPE_SUBMENU, "Aucun envoi / sans stockage");
                    check(SelPress);
                    check(EscPress);
                    drainRotarySteps();
                    held = true;
                }
                if (open) {
                    menu = false;
                    lab->paused = false;
                    lab->earth = lab->ship = 0;
                    lab->row = 0;
                    dirty = true;
                    if (lab->page == 4) {
                        ui.scene();
                        canvas.pushSprite(0, 0);
                    }
                }
                previous = millis();
                dt = 0;
            }
        } else {
            lab->adjust(d);
            if (go) {
                if (lab->page == 2) {
                    lab->location = (lab->location + 1) % 3;
                    lab->row = 0;
                } else lab->paused = !lab->paused;
            }
            dirty = dirty || go || d;
        }
        if (menu) {
            lab->phase = fmodf(lab->phase + dt * .58f, PrimeLab::tau * 100);
            ui.hub();
        } else {
            if (!dirty && (lab->paused || (lab->page == 2 && lab->row == 124))) {
                delay(15);
                continue;
            }
            if (lab->page == 4 && !lab->paused) {
                ui.scene();
                canvas.pushSprite(0, 0);
                int16_t *pcm = nullptr;
                uint32_t rate = 0;
                if (!mic_capture_samples(512, 16000, 1.0f, &pcm, &rate) || !pcm || rate != 16000) {
                    free(pcm);
                    displayError("Micro indisponible", true);
                    break;
                }
                lab->fft.sample(pcm);
                free(pcm);
            }
            lab->tick(dt);
            ui.scene();
            dirty = false;
        }
        constexpr uint32_t hues[] = {0x90ff62, 0xa957ff, 0x10e4ff, 0xff920d, 0xff4598};
        int level = 1 + int(7 * (.5f + .5f * sinf(lab->phase * 3)));
        if (!menu) {
            switch (lab->page) {
                case 0: level = 1 + lab->parameter[0] / 45; break;
                case 1: level = PrimeLab::bound(int(lab->p.z / 6), 0, 8); break;
                case 2: level = 1 + lab->parameter[2] * 7 / 36; break;
                case 3: level = 1 + int(fmodf(lab->ship, 1.f) * 8); break;
                case 4:
                    level =
                        lab->fft.peak
                            ? 1 + lab->fft.history[(lab->fft.head + 99) % 100][lab->fft.peak - 1] * 7 / 255
                            : 0;
                    break;
            }
        }
        nexusLabLights(hues[lab->page], level);
        canvas.pushSprite(0, 0);
        uint32_t frameTime = millis() - now;
        delay(frameTime < 40 && (menu || lab->page != 2) ? 40 - frameTime : 2);
    }
    canvas.deleteSprite();
    check(SelPress);
    check(EscPress);
    drainRotarySteps();
}
#endif
