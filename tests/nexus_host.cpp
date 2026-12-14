#include "../src/core/nexus_lab.h"
#include "../src/core/nexus_rgb.h"
#include "../src/core/nexus_spectrum.h"
#include <cassert>
#include <cstdio>
#include <limits>

int main() {
    using namespace NexusRgb;
    State f;
    for (unsigned flags = 0; flags < 128; ++flags) {
        State s;
        bool on = flags & 1, lock = flags & 2, bad = flags & 4, ok = flags & 8, sound = flags & 16,
             low = flags & 32, ai = flags & 64;
        Mode m = s.update(0, on, lock, bad, ok, sound, low, ai);
        assert(
            m == (!on     ? Mode::Off
                  : lock  ? (bad ? Mode::Rejected : Mode::Locked)
                  : ok    ? Mode::Accepted
                  : sound ? Mode::Sound
                  : low   ? Mode::LowBattery
                  : ai    ? Mode::Assistant
                          : Mode::Normal)
        );
    }
    uint32_t t = UINT32_MAX - 400;
    assert(f.update(t, true, false, false, true, false, false, false) == Mode::Accepted);
    assert(f.update(t + 999, true, false, false, false, true, false, false) == Mode::Accepted);
    assert(f.update(t + 1000, true, false, false, false, true, false, false) == Mode::Sound);
    assert(f.update(t + 1001, true, false, false, false, false, false, false) == Mode::Normal);
    for (int dir = -1; dir <= 1; dir += 2) assert(initialOffset(true, dir) * -dir == 210);

    using namespace NexusLab;
    double v;
    assert(parse("-2.5e2", v) && v == -250);
    assert(!parse("nan", v) && !parse("1abc", v) && !parse("1e350", v) && !parse("", v));
    assert(compute(Op::Wave, 340, 170, v) && v == 2);
    assert(compute(Op::Kinetic, 2, 3, v) && v == 9);
    assert(compute(Op::Period, 4, 0, v) && v == 0.25);
    assert(compute(Op::Power, 5, 3, v) && v == 15);
    assert(compute(Op::LightTime, 1, 0, v) && fabs(v - 499.004784) < 0.00001);
    assert(compute(Op::Celsius, 32, 0, v) && v == 0);
    assert(compute(Op::Fahrenheit, 0, 0, v) && v == 32);
    assert(compute(Op::Root, 9, 0, v) && v == 3);
    assert(compute(Op::Log, 100, 0, v) && v == 2);
    assert(compute(Op::Ratio, 9, 2, v) && v == 4.5);
    assert(!compute(Op::Ratio, 1, 0, v) && !compute(Op::Root, -1, 0, v) && !compute(Op::Log, 0, 0, v));
    assert(!compute(Op::Kinetic, 1e200, 1e200, v));
    int16_t samples[512] = {};
    for (int i = 0; i < 16; ++i) assert(NexusAudio::amplitude(samples, 0, i) == 0);
    for (int i = 0; i < 512; ++i) samples[i] = 512 + int(16384 * sin(i * 6.28318530718 / 16));
    for (int i = 0; i < 16; i++)
        assert(fabs(NexusAudio::amplitude(samples, 512, i) - (i == 3 ? 0.5 : 0.0)) < 0.001);
    puts("RGB, rollover, Pocket Lab, silence and 1 kHz: PASS");
}
