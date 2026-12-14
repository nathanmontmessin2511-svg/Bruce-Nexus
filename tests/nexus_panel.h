#pragma once
#include <cassert>
#include <algorithm>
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
