#include "../src/core/nexus_prime.h"
#include <cassert>
#include <cstring>
#include <initializer_list>
int main() {
    using namespace PrimeLab;
    Lab l;
    assert(escape(0, 0) == 80 && escape(-1, 0) == 80 && escape(2, 2) == 1);
    assert(dilation(0) == 1 && fabsf(dilation(800) - .6f) < 1e-5f);
    l.page = 3;
    l.parameter[3] = 800;
    l.tick(10);
    assert(fabsf(l.ship - 6) < 1e-4f);
    l.paused = true;
    l.tick(5);
    assert(l.earth == 10);
    l.paused = false;
    l.page = 1;
    for (int rho = 5; rho <= 45; rho++) {
        l.parameter[1] = rho;
        for (int i = 0; i < 800; i++) {
            l.tick(.04f);
            assert(std::isfinite(l.p.x) && std::isfinite(l.p.y) && std::isfinite(l.p.z));
        }
    }
    for (int angle = 0; angle < 360; angle += 3)
        for (int t = 0; t < 500; t++)
            for (int i = 0; i < 16; i++) {
                auto v = vertex(i, t * .1f, angle * tau / 360, 88, 85, 24);
                assert(v.x >= 0 && v.x < 170 && v.y > 22 && v.y < 148);
            }
    int16_t pcm[512]{};
    l.fft.sample(pcm);
    assert(l.fft.peak == 0);
    for (int k : {4, 8, 14, 32, 64, 127, 128}) {
        for (int i = 0; i < 512; i++) pcm[i] = int16_t(200 + 10000 * sinf(tau * k * i / 512));
        l.fft.sample(pcm);
        assert(l.fft.peak == k);
    }
    for (int i = 0; i < count; i++) {
        l.page = i;
        l.adjust(-40);
        l.adjust(40);
    }
    printf("Prime Lab OK | %zu bytes | 960000 projected vertices\n", sizeof l);
}
