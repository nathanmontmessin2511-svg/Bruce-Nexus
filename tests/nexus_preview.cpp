// Desktop preview of the same view functions, using a mock TFT target and synthetic audio.
#include "../src/core/nexus_prime.h"
#include <algorithm>
#include <cassert>
#include <cstdlib>
#define PROGMEM
#include "../lib/TFT_eSPI/Fonts/glcdfont.c"
struct Panel {
    uint16_t data[170][320]{}, fg, bg;
    int size;
    void drawPixel(int x, int y, int c) {
        if (x >= 0 && x < 320 && y >= 0 && y < 170) data[y][x] = c;
    }
    void fillRect(int x, int y, int w, int h, int c) {
        for (int j = y; j < y + h; j++)
            for (int i = x; i < x + w; i++) drawPixel(i, j, c);
    }
    void fillScreen(int c) { fillRect(0, 0, 320, 170, c); }
    void fillCircle(int x, int y, int r, int c) {
        for (int i = -r; i <= r; i++)
            for (int j = -r; j <= r; j++)
                if (i * i + j * j <= r * r) drawPixel(x + i, y + j, c);
    }
    void drawCircle(int x, int y, int r, int c) {
        for (float t = 0; t < 6.284; t += .005) drawPixel(x + round(r * cos(t)), y + round(r * sin(t)), c);
    }
    void drawLine(int x, int y, int u, int v, int c) {
        int steps = std::max(1, std::max(abs(u - x), abs(v - y)));
        for (int i = 0; i <= steps; i++) drawPixel(x + (u - x) * i / steps, y + (v - y) * i / steps, c);
    }
    void setTextSize(int n) { size = n; }
    void setTextColor(int f, int b) {
        fg = f;
        bg = b;
    }
    void drawString(const char *s, int x, int y, int) {
        assert(x + int(strlen(s)) * size * 6 <= 320);
        for (; *s; s++, x += size * 6)
            for (int i = 0; i < 6; i++)
                for (int j = 0; j < 8; j++)
                    fillRect(
                        x + i * size,
                        y + j * size,
                        size,
                        size,
                        (i < 5 && (font[5 * int(*s) + i] >> j & 1)) ? fg : bg
                    );
    }
    void save(const char *dir, int page, int frame) {
        char path[512];
        snprintf(path, sizeof path, "%s/%d_%03d.ppm", dir, page, frame);
        FILE *file = fopen(path, "wb");
        assert(file);
        fprintf(file, "P6\n320 170\n255\n");
        for (auto &row : data)
            for (auto c : row) {
                fputc((c >> 11) * 255 / 31, file);
                fputc(((c >> 5) & 63) * 255 / 63, file);
                fputc((c & 31) * 255 / 31, file);
            }
        fclose(file);
    }
};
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
