#pragma once
#include <cmath>
#include <stdint.h>
namespace NexusAudio {
// 512 samples at 16 kHz. Goertzel probes spaced by 250 Hz, with a Hann window.
inline float amplitude(const int16_t *samples, float mean, int band) {
    const float tau = 6.28318530718f;
    float coeff = 2 * cosf(tau * (band + 1) / 64);
    float a = 0, b = 0;
    for (int i = 0; i < 512; i++) {
        float x = (samples[i] - mean) * (0.5f - 0.5f * cosf(tau * i / 511));
        float next = x + coeff * a - b;
        b = a;
        a = next;
    }
    float power = a * a + b * b - coeff * a * b;
    return power > 0 ? sqrtf(power) / (127.75f * 32768.0f) : 0;
}
} // namespace NexusAudio
