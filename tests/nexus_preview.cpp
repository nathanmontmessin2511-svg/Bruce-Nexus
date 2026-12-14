// Desktop preview of the same view functions, using a mock TFT target and synthetic audio.
#include "../src/core/nexus_prime.h"
#include "nexus_panel.h"
int main(int argc, char **argv) {
    assert(argc == 2);
    using namespace PrimeLab;
    Panel panel;
    Lab lab;
    Screen<Panel> ui{panel, lab};
    for (int n = -1; n < count; n++) {
        lab.page = std::max(0, n);
        lab.phase = .61;
        if (n == 1)
            for (int i = 0; i < 120; i++) lab.tick(.04f);
        if (n == 3) {
            lab.earth = 12;
            lab.ship = 12 * dilation(lab.parameter[3]);
        }
        for (int frame = -100; frame < 48; frame++) {
            if (n == 4) {
                int16_t pcm[512];
                float k = 34 + 21 * sinf(frame * .128f);
                for (int i = 0; i < 512; i++)
                    pcm[i] = int16_t(12000 * sinf(tau * k * i / 512) + 3000 * sinf(tau * k * i / 256));
                lab.fft.sample(pcm);
            }
            if (frame < 0) continue;
            if (n == -1) {
                lab.phase += .06f;
                ui.hub();
            } else if (n == 2) {
                lab.parameter[2] = frame < 24 ? frame : 47 - frame;
                lab.row = 0;
                while (lab.row < 124) ui.scene();
            } else {
                lab.tick(.1f);
                ui.scene();
            }
            panel.save(argv[1], n + 1, frame);
        }
    }
}
