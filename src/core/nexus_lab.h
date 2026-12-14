#pragma once
#include <cerrno>
#include <cmath>
#include <cstdlib>

namespace NexusLab {
enum class Op { Kinetic, Wave, Period, LightTime, Power, Fahrenheit, Celsius, Root, Log, Ratio };
inline bool parse(const char *text, double &out) {
    char *end = nullptr;
    errno = 0;
    out = strtod(text, &end);
    return end != text && !*end && !errno && std::isfinite(out);
}
inline bool compute(Op op, double a, double b, double &out) {
    if (!std::isfinite(a) || !std::isfinite(b)) return false;
    switch (op) {
        case Op::Kinetic:
            if (a < 0) return false;
            out = 0.5 * a * b * b;
            break;
        case Op::Wave:
            if (a <= 0 || b <= 0) return false;
            out = a / b;
            break;
        case Op::Period:
            if (a <= 0) return false;
            out = 1 / a;
            break;
        case Op::LightTime:
            if (a < 0) return false;
            out = a * (149597870700.0 / 299792458.0);
            break;
        case Op::Power: out = a * b; break;
        case Op::Fahrenheit:
            if (a < -273.15) return false;
            out = a * 1.8 + 32;
            break;
        case Op::Celsius:
            if (a < -459.67) return false;
            out = (a - 32) / 1.8;
            break;
        case Op::Root:
            if (a < 0) return false;
            out = sqrt(a);
            break;
        case Op::Log:
            if (a <= 0) return false;
            out = log10(a);
            break;
        case Op::Ratio:
            if (b == 0) return false;
            out = a / b;
            break;
        default: return false;
    }
    return std::isfinite(out);
}
} // namespace NexusLab
