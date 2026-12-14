#pragma once
#include "nexus_land.h"
#include "nexus_prime.h"
namespace Mission {
using namespace PrimeLab;
enum View { Reactor, Wave, Doppler, Chladni, Orbit, Globe, Signal };
struct Model {
    View mode = Reactor;
    int control[7] = {35, 3, 50, 5, 55, 0, 1};
    int battery = 0, heap = 0, cpu = 0, peak = -130, samples = 0;
    int8_t trace[160]{};
    float t = 0, lat = 0, lon = 0;
    bool paused = false;
    char tag[18] = "TERRE", date[25] = "";
    void adjust(int d) {
        int &v = control[mode];
        static constexpr int lo[] = {-90, 1, 0, 1, 0, -180, 1}, hi[] = {90, 12, 95, 12, 90, 180, 4};
        v = bound(v + d * (mode == Globe ? 5 : mode == Reactor ? 3 : 1), lo[mode], hi[mode]);
    }
    void sample(int db) {
        db = bound(db, -127, 0);
        if (db > peak) peak = db;
        trace[samples % 160] = db;
        ++samples;
    }
};
inline float anomaly(float mean, float e) {
    float E = mean;
    for (int k = 0; k < 8; k++) E -= (E - e * sinf(E) - mean) / (1 - e * cosf(E));
    return E;
}
inline bool project(float lat, float lon, float center, Point &q) {
    float a = lat * tau / 360, b = (lon - center) * tau / 360;
    q = {int(83 + 59 * cosf(a) * sinf(b)), int(85 - 59 * sinf(a))};
    return cosf(a) * cosf(b) >= 0;
}
template <class Canvas> struct Scope {
    Canvas &g;
    Model &m;
    void txt(int x, int y, const char *s, uint16_t c, int z = 1) {
        g.setTextSize(z);
        g.setTextColor(c, ink);
        g.drawString(s, x, y, 1);
    }
    void path(Point a, Point b, int col) { g.drawLine(a.x, a.y, b.x, b.y, col); }
    void draw() {
        const char *names[] = {
            "REACTOR CORE",
            "WAVE LAB",
            "DOPPLER",
            "CHLADNI",
            "ORBIT LAB",
            "EARTH INTELLIGENCE",
            "SIGNAL LAB / RX"
        };
        char b[48];
        int v = m.control[m.mode];
        float t = m.t;
        g.fillScreen(ink);
        if (m.mode == Reactor) {
            int c = m.battery <= 0 ? muted : m.battery < 25 ? amber : lime;
            for (int j = 0; j < 12; j++) {
                Point old{};
                for (int i = 0; i <= 64; i++) {
                    float a = tau * i / 64, f = tau * j / 12 + t * 2 + 3 * a;
                    float r = 40 + 14 * cosf(f), x = r * cosf(a), y = r * sinf(a), z = 14 * sinf(f);
                    turn(y, z, v * tau / 360);
                    turn(x, y, t * .32f);
                    Point q{int(86 + x), int(84 + y)};
                    if (i) path(old, q, mix(grid, j % 3 ? ice : c, bound(int(128 + z * 2), 35, 255)));
                    old = q;
                }
            }
            g.fillCircle(86, 84, 6, c);
            g.drawCircle(86, 84, 9, ice);
            txt(168, 33, "BATTERIE", muted);
            if (m.battery > 0) snprintf(b, sizeof b, "%d%%", m.battery);
            else strcpy(b, "--");
            txt(167, 48, b, c, 3);
            snprintf(b, sizeof b, "CPU    %d MHz", m.cpu);
            txt(168, 90, b, white);
            snprintf(b, sizeof b, "LIBRE  %d KiB", m.heap);
            txt(168, 107, b, white);
            snprintf(b, sizeof b, "ANGLE  %d deg", v);
            txt(168, 124, b, ice);
        } else if (m.mode == Wave) {
            for (int i = 0; i < 3; i++) g.drawLine(8, 55 + 38 * i, 310, 55 + 38 * i, grid);
            Point old[3]{};
            for (int x = 8; x <= 310; x++) {
                float k = tau * v * (x - 8) / 604.f;
                float a = sinf(k - t * 3), z = sinf(k + t * 3);
                float values[] = {a, z, a + z};
                for (int j = 0; j < 3; j++) {
                    Point p{x, int(55 + 38 * j - values[j] * (j == 2 ? 7 : 13))};
                    if (x > 8) path(old[j], p, j == 2 ? lime : j == 1 ? violet : ice);
                    old[j] = p;
                }
            }
            snprintf(b, sizeof b, "MODE %d    /    A + B    /    ONDE STATIONNAIRE", v);
            txt(10, 27, b, muted);
        } else if (m.mode == Doppler) {
            float speed = v * .01f;
            float u = fmodf(t, 4.f);
            for (int j = 0; j < 10; j++) {
                float age = j * .4f + fmodf(u, .4f);
                if (age <= u)
                    g.drawCircle(
                        int(32 + (u - age) * 58 * speed),
                        89,
                        int(age * 58),
                        mix(grid, ice, 240 - int(age * 44))
                    );
            }
            g.fillCircle(int(32 + u * 58 * speed), 89, 5, amber);
            g.fillCircle(298, 89, 4, lime);
            snprintf(b, sizeof b, "MACH %.2f   /   440 Hz -> %.0f Hz", speed, 440.f / (1 - speed));
            txt(12, 30, b, white);
        } else if (m.mode == Chladni) {
            float u[60], w[60];
            for (int i = 0; i < 60; i++) {
                u[i] = cosf(v * tau * i / 118);
                w[i] = cosf((v + 3) * tau * i / 118);
            }
            for (int x = 0; x < 60; x++)
                for (int y = 0; y < 60; y++) {
                    float z = fabsf(u[x] * w[y] - w[x] * u[y]);
                    int k = bound(int(255 - 560 * z), 0, 255);
                    g.fillRect(
                        19 + 2 * x, 25 + 2 * y, 2, 2, k ? mix(violet, white, k) : mix(ink, grid, int(100 * z))
                    );
                }
            txt(164, 40, "MODES DE PLAQUE", muted);
            snprintf(b, sizeof b, "%d : %d", v, v + 3);
            txt(164, 62, b, violet, 2);
            txt(164, 98, "BLANC = NOEUDS", white);
            txt(164, 115, "MODELE IDEAL", muted);
        } else if (m.mode == Orbit) {
            float e = v * .01f, k = sqrtf(1 - e * e);
            for (int i = 0; i < 128; i++) {
                float a = tau * i / 128;
                g.drawPixel(int(83 + 59 * cosf(a)), int(85 + 59 * k * sinf(a)), muted);
            }
            int focus = int(83 + 59 * e);
            g.fillCircle(focus, 85, 6, amber);
            float a = anomaly(fmodf(t * .8f, tau), e);
            Point q{int(83 + 59 * cosf(a)), int(85 + 59 * k * sinf(a))};
            path({focus, 85}, q, ice);
            g.fillCircle(q.x, q.y, 3, white);
            txt(164, 38, "KEPLER / ELLIPSE", muted);
            snprintf(b, sizeof b, "e %.2f", e);
            txt(164, 58, b, ice, 2);
            snprintf(b, sizeof b, "r/a   %.3f", 1 - e * cosf(a));
            txt(164, 94, b, white);
            snprintf(b, sizeof b, "v/v0  %.3f", sqrtf(2 / (1 - e * cosf(a)) - 1));
            txt(164, 113, b, white);
        } else if (m.mode == Globe) {
            g.fillCircle(83, 85, 59, grid);
            g.drawCircle(83, 85, 60, ice);
            for (int y = 1; y < 72; y++)
                for (int x = 0; x < 144; x++) {
                    Point q;
                    if (!project(90 - y * 2.5f, x * 2.5f - 180, m.lon + v, q)) continue;
                    bool solid = land[18 * y + x / 8] & (128 >> (x % 8));
                    if (solid) g.fillRect(q.x, q.y, 2, 2, lime);
                    else if (x % 12 == 0 || y % 12 == 0) g.drawPixel(q.x, q.y, muted);
                }
            Point q;
            bool visible = project(m.lat, m.lon, m.lon + v, q);
            if (visible) {
                g.fillCircle(q.x, q.y, 3, pink);
                g.drawCircle(q.x, q.y, 6 + int(2 * sinf(t * 4)), white);
            }
            txt(159, 35, m.tag, ice);
            snprintf(b, sizeof b, "LAT %+.2f", m.lat);
            txt(159, 58, b, white);
            snprintf(b, sizeof b, "LON %+.2f", m.lon);
            txt(159, 73, b, white);
            txt(159, 97, m.date, muted);
            txt(159, 113, "UTC / INSTANTANE", muted);
            if (!visible) txt(159, 132, "FACE CACHEE", amber);
        } else {
            for (int y = 48; y <= 128; y += 20) g.drawLine(5, y, 315, y, grid);
            int n = m.samples < 160 ? m.samples : 160;
            for (int i = 0; i < n; i++) {
                int level = bound(125 + m.trace[(m.samples - 1 - i) % 160], 0, 125);
                int h = level * 100 / 125;
                g.fillRect(318 - i * 2, 144 - h, 2, h, mix(ice, amber, level * 2));
            }
            if (n)
                snprintf(
                    b, sizeof b, "%d dBm   MAX %d   /   %d ms", m.trace[(m.samples - 1) % 160], m.peak, v * 50
                );
            else strcpy(b, "MESURE...");
            txt(10, 28, b, white);
        }
        g.fillRect(0, 0, 320, 22, ink);
        g.fillRect(0, 148, 320, 22, ink);
        txt(9, 7, names[m.mode], ice);
        txt(192,
            7,
            m.paused            ? "PAUSE"
            : m.mode == Signal  ? "CC1101 / RSSI"
            : m.mode == Reactor ? "TELEMETRIE"
            : m.mode == Globe   ? "DONNEES DATEES"
                                : "SIMULATION",
            white);
        g.drawLine(8, 21, 312, 21, grid);
        g.drawLine(8, 149, 312, 149, grid);
        txt(
            9, 157, m.mode == Globe ? "MOLETTE Rotation  CLIC Details" : "MOLETTE Reglage   CLIC Pause", muted
        );
        txt(267, 157, "RETOUR", lime);
    }
};
} // namespace Mission
