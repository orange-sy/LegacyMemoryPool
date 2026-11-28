#pragma once
#include "aquarium.h"

namespace hq {
using Color = uint16_t;
constexpr Color rgb(unsigned r, unsigned g, unsigned b) {
    return static_cast<Color>(((r & 248) << 8) | ((g & 252) << 3) | (b >> 3));
}
Color fade(Color color, unsigned opacity);
uint32_t utf8(const char *&text);
int textWidth(const char *text);

struct Canvas {
    Color *pixels;
    int top;
    int rows;
    unsigned brightness = 255;
    unsigned opacity = 255;
    unsigned exposure = 256;  // 8.8 fixed-point scene illumination.
    Canvas(Color *buffer, int first, int count) : pixels(buffer), top(first), rows(count) {}
    bool intersects(int low, int high) const { return low < top + rows && high >= top; }
    void pixel(int x, int y, Color color) const;
    void line(int x0, int y0, int x1, int y1, Color color, bool antialias = false) const;
    void bubble(int x,int y,bool large,Color rim,Color glint) const;
    void ellipse(int x, int y, int rx, int ry, Color color) const;
    void glyph(int x, int y, uint32_t code, Color color) const;
    void text(int x, int y, const char *str, Color color) const;
    void sprite(int x, int y, const Color *source, int width, int height, bool flipped) const;
};
}
