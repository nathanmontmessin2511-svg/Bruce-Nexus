#pragma once
#include <stdint.h>

namespace NexusRgb {
enum class Mode { Off, Locked, Rejected, Accepted, Sound, LowBattery, Assistant, Normal };
struct State {
    bool confirming = false;
    uint32_t started = 0;
    Mode update(
        uint32_t now, bool enabled, bool locked, bool rejected, bool accepted, bool sound, bool low,
        bool assistant
    ) {
        if (locked || !enabled) confirming = false;
        else if (accepted) {
            confirming = true;
            started = now;
        }
        if (!enabled) return Mode::Off;
        if (locked) return rejected ? Mode::Rejected : Mode::Locked;
        if (confirming && uint32_t(now - started) < 1000) return Mode::Accepted;
        confirming = false;
        if (sound) return Mode::Sound;
        if (low) return Mode::LowBattery;
        if (assistant) return Mode::Assistant;
        return Mode::Normal;
    }
};
inline int initialOffset(bool cycle, int direction) { return cycle ? -210 * direction : 0; }
} // namespace NexusRgb
