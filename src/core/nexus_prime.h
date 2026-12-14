#pragma once
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>

namespace PrimeLab {
constexpr float tau = 6.28318530718f;
constexpr uint16_t ink = 0x0042, grid = 0x0946, muted = 0x7411, white = 0xe7ff, lime = 0xaff0, ice = 0x271f,
                   violet = 0xbb7f, amber = 0xfda6, pink = 0xfad3;
constexpr int count = 5;
constexpr uint16_t colors[count] = {lime, violet, ice, amber, pink};
constexpr const char *names[count] = {"TESSERACT", "CHAOS", "FRACTALE", "TEMPS", "SPECTRE"};
constexpr const char *descriptions[count] = {
    "PROJECTION 4D", "ATTRACTEUR DE LORENZ", "MANDELBROT", "RELATIVITE RESTREINTE", "SPECTRE LOCAL / MICRO"
};
inline int bound(int n, int a, int b) { return n < a ? a : n > b ? b : n; }
inline uint16_t mix(uint16_t a, uint16_t b, int k) {
    int j = 255 - k;
    return (((a >> 11) * j + (b >> 11) * k) / 255 << 11) |
           ((((a >> 5) & 63) * j + ((b >> 5) & 63) * k) / 255 << 5) | (((a & 31) * j + (b & 31) * k) / 255);
}
struct Point {
    int x, y;
};
inline Point polar(int x, int y, float r, float a) { return {int(x + r * cosf(a)), int(y + r * sinf(a))}; }
inline void turn(float &x, float &y, float a) {
    float u = x * cosf(a) - y * sinf(a);
    y = x * sinf(a) + y * cosf(a);
    x = u;
}
inline Point vertex(int i, float a, float b, int x, int y, float scale) {
    float u = i & 1 ? 1 : -1, v = i & 2 ? 1 : -1, z = i & 4 ? 1 : -1, w = i & 8 ? 1 : -1;
    turn(u, w, a);
    turn(v, z, a * 0.73f);
    turn(u, z, b);
    turn(v, w, b * 0.5f);
    float perspective = scale * 3 / (4 - w - 0.42f * z);
    return {int(x + perspective * u), int(y + perspective * v)};
}
struct V3 {
    float x, y, z;
};
inline V3 advance(V3 p, float rho) {
    auto slope = [rho](V3 v) {
        return V3{10 * (v.y - v.x), v.x * (rho - v.z) - v.y, v.x * v.y - 8 * v.z / 3};
    };
    V3 k = slope(p);
    k = slope({p.x + .0025f * k.x, p.y + .0025f * k.y, p.z + .0025f * k.z});
    return {p.x + .005f * k.x, p.y + .005f * k.y, p.z + .005f * k.z};
}
inline float dilation(int permille) {
    float v = permille / 1000.f;
    return sqrtf(1 - v * v);
}
inline int escape(float x, float y) {
    float a = 0, b = 0;
    for (int i = 0; i < 80; i++) {
        float aa = a * a, bb = b * b;
        if (aa + bb > 4) return i;
        b = 2 * a * b + y;
        a = aa - bb + x;
    }
    return 80;
}
inline uint16_t fractalColor(int n) {
    if (n == 80) return ink;
    int k = (n * 12) % 256;
    return k < 100   ? mix(grid, violet, k * 2)
           : k < 175 ? mix(violet, ice, (k - 100) * 3)
                     : mix(ice, white, (k - 175) * 3);
}
// 32 ms Hann window, one-sided magnitudes. No audio retained between captures.
struct Spectrum {
    float re[512], im[512];
    uint8_t history[100][128]{};
    int head = 0, peak = 0;
    void sample(const int16_t *pcm) {
        float mean = 0;
        for (int i = 0; i < 512; i++) mean += pcm[i];
        mean /= 512;
        for (int i = 0, j = 0; i < 512; i++) {
            re[j] = (pcm[i] - mean) * (.5f - .5f * cosf(tau * i / 511));
            im[j] = 0;
            int k = 256;
            while (k && (j & k)) {
                j ^= k;
                k >>= 1;
            }
            j ^= k;
        }
        for (int m = 2; m <= 512; m *= 2)
            for (int j = 0; j < m / 2; j++) {
                float a = -tau * j / m, c = cosf(a), s = sinf(a);
                for (int i = j; i < 512; i += m) {
                    int k = i + m / 2;
                    float r = c * re[k] - s * im[k], t = s * re[k] + c * im[k];
                    re[k] = re[i] - r;
                    im[k] = im[i] - t;
                    re[i] += r;
                    im[i] += t;
                }
            }
        float top = 0;
        peak = 0;
        for (int i = 1; i <= 128; i++) {
            float mag = hypotf(re[i], im[i]) / (127.75f * 32768.f);
            if (mag > top && mag > 0.001f) {
                top = mag;
                peak = i;
            }
            history[head][i - 1] = bound(int(255 + 85 * log10f(mag + 1e-8f)), 0, 255);
        }
        head = (head + 1) % 100;
        memset(re, 0, sizeof re);
        memset(im, 0, sizeof im);
    }
};
struct Lab {
    int page = 0, parameter[count] = {32, 28, 0, 900, 32};
    float phase = 0, earth = 0, ship = 0;
    bool paused = false;
    int location = 0, row = 0, tail = 0, used = 0;
    V3 trail[640]{}, p{1, 1, 1};
    Spectrum fft;
    void adjust(int d) {
        if (!d) return;
        int &v = parameter[page];
        switch (page) {
            case 0: v = (v + 360 + (d % 120) * 3) % 360; break;
            case 1: v = bound(v + d, 5, 45); break;
            case 2:
                v = bound(v + d, 0, 36);
                row = 0;
                break;
            case 3: v = bound(v + 5 * d, 0, 999); break;
            case 4: v = bound(v + d, 1, 128); break;
        }
    }
    void tick(float dt) {
        if (paused) return;
        phase = fmodf(phase + dt * .62f, tau * 100);
        if (page == 3) {
            earth += dt;
            ship += dt * dilation(parameter[3]);
        }
        if (page == 1) {
            // Skip the initial transient and sample the orbit every 0.02 model units.
            if (!used)
                for (int j = 0; j < 6000; ++j) p = advance(p, parameter[1]);
            int batch = used ? 5 : 640;
            for (int i = 0; i < batch; i++) {
                for (int j = 0; j < 4; ++j) p = advance(p, parameter[1]);
                trail[tail] = p;
                tail = (tail + 1) % 640;
                if (used < 640) ++used;
            }
        }
    }
};
template <class Canvas> struct Screen {
    Canvas &g;
    Lab &l;
    void label(int x, int y, const char *s, uint16_t c, int size = 1) {
        g.setTextColor(c, ink);
        g.setTextSize(size);
        g.drawString(s, x, y, 1);
    }
    void line(Point a, Point b, uint16_t c) { g.drawLine(a.x, a.y, b.x, b.y, c); }
    void rings(int x, int y, int r, float a, uint16_t c) {
        g.drawCircle(x, y, r - 5, grid);
        for (int i = 0; i < 72; i++) {
            float t = tau * i / 72;
            line(polar(x, y, r, t), polar(x, y, r - (i % 6 ? 2 : 6), t), i % 6 ? grid : muted);
        }
        for (int j = 0; j < 3; j++) {
            float t = a + tau * j / 3;
            for (int i = 0; i < 12; i++)
                line(polar(x, y, r - 5, t + i * .035f), polar(x, y, r - 5, t + (i + 1) * .035f), c);
            Point q = polar(x, y, r - 5, t);
            g.fillCircle(q.x, q.y, 2, white);
        }
    }
    void cube(int x, int y, int scale, uint16_t c) {
        Point pts[16];
        for (int i = 0; i < 16; i++) pts[i] = vertex(i, l.phase, l.parameter[0] * tau / 360, x, y, scale);
        for (int i = 0; i < 16; i++)
            for (int k = 1; k <= 8; k *= 2)
                if (!(i & k)) line(pts[i], pts[i | k], k == 8 ? muted : i < 8 ? ice : c);
        for (auto q : pts) g.fillCircle(q.x, q.y, 1, white);
    }
    void frame(const char *title, const char *tag, const char *footer) {
        uint16_t c = colors[l.page];
        g.fillRect(0, 0, 320, 23, ink);
        g.fillRect(0, 148, 320, 22, ink);
        for (int i = 0; i < 3; i++) g.fillRect(8 + i * 5, 7, 3, 9, i == 0 ? white : c);
        label(31, 8, title, c);
        label(194, 8, tag, white);
        g.drawLine(8, 21, 311, 21, grid);
        g.drawLine(8, 149, 311, 149, grid);
        label(9, 157, footer, muted);
        label(271, 157, "RETOUR", c);
    }
    void hub() {
        g.fillScreen(ink);
        int n = l.page;
        uint16_t c = colors[n];
        frame("NEXUS   /   PRIME LAB", "V0.6   //   STANDBY", "MOLETTE  Choisir     CLIC  Ouvrir");
        rings(75, 85, 58, l.phase, c);
        cube(75, 85, 22, c);
        char buf[32];
        snprintf(buf, sizeof buf, "MODULE   0%d / 05", n + 1);
        label(149, 42, buf, c);
        label(148, 63, names[n], white, 2);
        label(149, 88, descriptions[n], muted);
        for (int i = 0; i < count; i++) g.fillRect(150 + i * 31, 111, 25, 3, i == n ? c : grid);
        label(149, 128, n == 4 ? "MICRO ETEINT" : "MODELE MATHEMATIQUE", c);
    }
    void fractal() {
        constexpr float centers[3][2] = {
            {-.7436439f,  .1318259f},
            {-.10109636f, .9562865f},
            {-.745f,      .113f    }
        };
        float mag = exp2f(l.parameter[2] / 3.f);
        if (!l.row) g.fillScreen(ink);
        int start = l.row;
        for (; l.row < 124 && l.row < start + 8; l.row++) {
            for (int x = 0; x < 320; x++) {
                float a = centers[l.location][0] + (x - 160) * .013f / mag;
                float b = centers[l.location][1] + (l.row - 62) * .013f / mag;
                g.drawPixel(x, l.row + 23, fractalColor(escape(a, b)));
            }
        }
        char buf[32];
        snprintf(buf, sizeof buf, "SITE %d   x%.1f", l.location + 1, mag);
        frame("FRACTALE / CALCUL", buf, "MOLETTE  Zoom     CLIC  Site suivant");
        g.fillRect(8, 149, 304 * l.row / 124, 1, ice);
    }
    void scene() {
        if (l.page == 2) {
            fractal();
            return;
        }
        g.fillScreen(ink);
        char buf[40];
        uint16_t c = colors[l.page];
        const char *tag = l.paused ? "PAUSE" : "MODELE";
        if (l.page == 0) {
            rings(88, 85, 59, l.phase * .8f, c);
            cube(88, 85, 24, c);
            label(176, 44, "ANGLE XZ", muted);
            snprintf(buf, sizeof buf, "%03d", l.parameter[0]);
            label(174, 60, buf, c, 3);
            label(176, 98, "16 SOMMETS", white);
            label(176, 112, "32 ARETES", white);
            frame("TESSERACT / 4D", tag, "MOLETTE  Angle     CLIC  Pause");
        } else if (l.page == 1) {
            for (int i = 0; i < 10; i++) g.drawLine(10 + i * 20, 28, 10 + i * 20, 143, grid);
            for (int i = 0; i < 6; i++) g.drawLine(10, 34 + i * 20, 190, 34 + i * 20, grid);
            Point last{};
            for (int i = 0; i < l.used; i++) {
                V3 q = l.trail[(l.tail + 640 - l.used + i) % 640];
                float s = 28.f / (l.parameter[1] > 28 ? l.parameter[1] : 28);
                Point a{int(101 + q.x * 4.1f * s), int(143 - q.z * 2.25f * s)};
                if (i) line(last, a, mix(grid, c, i * 255 / l.used));
                last = a;
            }
            if (l.used) g.fillCircle(last.x, last.y, 2, white);
            label(214, 44, "RHO", muted);
            snprintf(buf, sizeof buf, "%02d", l.parameter[1]);
            label(212, 61, buf, c, 3);
            label(214, 99, "SIGMA  10", white);
            label(214, 113, "BETA  8/3", white);
            frame("CHAOS / LORENZ", tag, "MOLETTE  Rho       CLIC  Pause");
        } else if (l.page == 3) {
            for (int i = 0; i < 2; i++) {
                float t = i ? l.ship : l.earth;
                int x = 65 + i * 188;
                uint16_t col = i ? c : ice;
                rings(x, 81, 39, -tau / 4 + t * tau / 10, col);
                line({x, 81}, polar(x, 81, 28, -tau / 4 + t * tau / 10), col);
                g.fillCircle(x, 81, 3, white);
                label(x - 20, 28, i ? "BORD" : "TERRE", col);
                snprintf(buf, sizeof buf, "%.2f s", t);
                label(x - 25, 130, buf, white);
            }
            snprintf(buf, sizeof buf, "%.3fc", l.parameter[3] / 1000.f);
            label(124, 67, buf, c, 2);
            snprintf(buf, sizeof buf, "x%.2f", 1 / dilation(l.parameter[3]));
            label(142, 95, buf, white);
            frame("TEMPS / SIMULATION", tag, "MOLETTE  Vitesse   CLIC  Pause");
        } else {
            for (int x = 0; x < 100; x++) {
                const auto &v = l.fft.history[(l.fft.head + x) % 100];
                for (int k = 0; k < 128; k++) {
                    int y = 146 - k * 119 / 128;
                    uint16_t col =
                        v[k] < 112 ? mix(ink, violet, v[k] * 2) : mix(violet, lime, (v[k] - 112) * 255 / 143);
                    g.fillRect(8 + x * 2, y, 2, 1, col);
                }
            }
            int bin = l.parameter[4];
            g.drawLine(8, 146 - (bin - 1) * 119 / 128, 207, 146 - (bin - 1) * 119 / 128, white);
            label(218, 39, "CURSEUR Hz", muted);
            snprintf(buf, sizeof buf, "%.0f", bin * 31.25f);
            label(218, 56, buf, white, 2);
            label(218, 89, "PIC Hz", muted);
            if (l.fft.peak) snprintf(buf, sizeof buf, "%.0f", l.fft.peak * 31.25f);
            else snprintf(buf, sizeof buf, "--");
            label(218, 105, buf, c, 2);
            frame(
                "SPECTRE / LOCAL",
                l.paused ? "MICRO ETEINT" : "MICRO ACTIF",
                "MOLETTE  Bande     CLIC  Gel / Reprise"
            );
        }
    }
};
} // namespace PrimeLab
