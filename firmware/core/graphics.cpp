#include "graphics.h"


namespace hq {
struct WideGlyph { uint32_t code; uint16_t rows[12]; };
#include "font_db.h"

Color fade(Color color, unsigned a) {
    return static_cast<Color>((((color >> 11) * a / 255) << 11) |
        ((((color >> 5) & 63) * a / 255) << 5) | ((color & 31) * a / 255));
}

uint32_t utf8(const char *&text) {
    unsigned first = static_cast<uint8_t>(*text);
    if (!first) return 0;
    ++text;
    if (first < 128) return first;
    unsigned count = first >= 0xf0 ? 3 : first >= 0xe0 ? 2 : 1;
    if (first < 0xc2 || first > 0xf4) return 0xfffd;
    uint32_t code = first & (0x7f >> (count + 1));
    for (unsigned i = 0; i < count; ++i) {
        unsigned next = static_cast<uint8_t>(*text);
        if ((next & 0xc0) != 0x80) return 0xfffd;
        ++text;
        code = (code << 6) | (next & 0x3f);
    }
    if ((count == 2 && code < 0x800) || (count == 3 && code < 0x10000) ||
        (code >= 0xd800 && code <= 0xdfff) || code > 0x10ffff) return 0xfffd;
    return code;
}

int textWidth(const char *text) {
    int width = 0;
    while (*text) width += utf8(text) < 128 ? 6 : 12;
    return width;
}

static inline Color lit(Color color,unsigned exposure,unsigned brightness) {
    if (exposure != 256) {
        const unsigned r = ((color>>11)*exposure+128)>>8;
        const unsigned g = (((color>>5)&63)*exposure+128)>>8;
        const unsigned b = ((color&31)*exposure+128)>>8;
        color = static_cast<Color>(((r>31?31:r)<<11) | ((g>63?63:g)<<5) | (b>31?31:b));
    }
    return brightness==255 ? color : fade(color,brightness);
}

void Canvas::pixel(int x, int y, Color color) const {
    if (static_cast<unsigned>(x) >= HQ_WIDTH || static_cast<unsigned>(y - top) >= static_cast<unsigned>(rows)) return;
    Color &dest = pixels[(y - top) * HQ_WIDTH + x];
    color=lit(color,exposure,brightness);
    if (opacity == 255) {
        dest = color;
    } else {
        const unsigned back = 255-opacity;
        const unsigned r = ((color>>11)*opacity + (dest>>11)*back + 127)/255;
        const unsigned g = (((color>>5)&63)*opacity + ((dest>>5)&63)*back + 127)/255;
        const unsigned b = ((color&31)*opacity + (dest&31)*back + 127)/255;
        dest = static_cast<Color>((r<<11) | (g<<5) | b);
    }
}

void Canvas::line(int x0, int y0, int x1, int y1, Color color, bool antialias) const {
    if(y0==y1 && opacity==255){
        if(!intersects(y0,y0))return;
        int left=x0<x1?x0:x1, right=x0<x1?x1:x0;
        if(left<0)left=0;
        if(right>=HQ_WIDTH)right=HQ_WIDTH-1;
        if(left>right)return;
        const Color shaded=lit(color,exposure,brightness);
        auto *row=pixels+(y0-top)*HQ_WIDTH;
        for(int x=left;x<=right;++x)row[x]=shaded;
        return;
    }
    int low = y0 < y1 ? y0 : y1, high = y0 > y1 ? y0 : y1;
    if (!intersects(low - antialias, high + antialias)) return;
    int dx = x1 > x0 ? x1 - x0 : x0 - x1, dy = high - low;
    int sx = x0 < x1 ? 1 : -1, sy = y0 < y1 ? 1 : -1;
    int error = dx - dy;
    while (true) {
        if (antialias && dx && dy && error != dx - dy) {
            int offset = error - (dx - dy);
            if (dx >= dy) pixel(x0, y0 + (offset > 0 ? sy : -sy), fade(color, 56));
            else pixel(x0 + (offset < 0 ? sx : -sx), y0, fade(color, 56));
        }
        pixel(x0, y0, color);
        if (x0 == x1 && y0 == y1) break;
        int twice = error * 2;
        if (twice > -dy) { error -= dy; x0 += sx; }
        if (twice < dx) { error += dx; y0 += sy; }
    }
}

// Symmetric hollow O masks: move the entire ring together, and keep highlights
// on its lit upper arc. The surrounding scene shows through the centre.
void Canvas::bubble(int x,int y,bool large,Color rim,Color glint) const {
    constexpr uint8_t smallRing[]={14,17,17,17,14};
    constexpr uint8_t largeRing[]={28,34,65,65,65,34,28};
    int radius=large?3:2;
    if(x<radius)radius=x;
    if(HQ_WIDTH-1-x<radius)radius=HQ_WIDTH-1-x;
    if(y<radius)radius=y;
    if(HQ_HEIGHT-1-y<radius)radius=HQ_HEIGHT-1-y;
    if(!intersects(y-radius,y+radius) || radius<0)return;
    if(radius<=1){
        if(!radius){pixel(x,y,rim);return;}
        const Color edge=fade(rim,80);
        for(int dy=-1;dy<=1;dy++)for(int dx=-1;dx<=1;dx++)
            if(dx || dy)pixel(x+dx,y+dy,dx && dy?edge:dy<0?glint:rim);
        return;
    }
    const uint8_t *ring=radius==3?largeRing:smallRing;
    for(int dy=-radius;dy<=radius;dy++){
        const uint8_t row=ring[dy+radius];
        for(int dx=-radius;dx<=radius;dx++)if(row&(1u<<(dx+radius)))
            pixel(x+dx,y+dy,dy<0 && dx<=0 && dx>=-radius+1?glint:rim);
    }
}

void Canvas::ellipse(int x, int y, int rx, int ry, Color color) const {
    if (rx <= 0 || ry <= 0 || !intersects(y - ry, y + ry)) return;
    int last = 0;
    for (int i = -ry; i <= ry; ++i) {
        int next = last;
        while (next < rx && (next + 1) * (next + 1) * ry * ry + i * i * rx * rx <= rx * rx * ry * ry)
            ++next;
        while (next > 0 && next * next * ry * ry + i * i * rx * rx > rx * rx * ry * ry)
            --next;
        line(x + last, y + i, x + next, y + i, color);
        line(x - last, y + i, x - next, y + i, color);
        last = next;
    }
}

void Canvas::glyph(int x, int y, uint32_t code, Color color) const {
    if (code < 128) {
        if (code < 32 || code > 126 || !intersects(y, y + 7)) return;
        for (int row = 0; row < 8; ++row)
            for (int column = 0; column < 5; ++column)
                if (ascii_rows[code - 32][row] & (1u << column)) pixel(x + column, y + row, color);
        return;
    }
    if (!intersects(y, y + 11)) return;
    size_t lo = 0, hi = sizeof(wide_rows) / sizeof(wide_rows[0]);
    while (lo < hi) {
        size_t mid = (lo + hi) / 2;
        if (wide_rows[mid].code < code) lo = mid + 1;
        else hi = mid;
    }
    if (lo == sizeof(wide_rows) / sizeof(wide_rows[0]) || wide_rows[lo].code != code) {
        line(x + 2, y + 2, x + 9, y + 2, color);
        line(x + 2, y + 9, x + 9, y + 9, color);
        line(x + 2, y + 2, x + 2, y + 9, color);
        line(x + 9, y + 2, x + 9, y + 9, color);
        return;
    }
    for (int row = 0; row < 12; ++row)
        for (int column = 0; column < 12; ++column)
            if (wide_rows[lo].rows[row] & (1u << column)) pixel(x + column, y + row, color);
}

void Canvas::text(int x, int y, const char *str, Color color) const {
    if (!intersects(y, y + 11)) return;
    while (*str && x < HQ_WIDTH) {
        uint32_t code = utf8(str);
        glyph(x, y, code, color);
        x += code < 128 ? 6 : 12;
    }
}

void Canvas::sprite(int x, int y, const Color *source, int width, int height, bool flipped) const {
    if (!intersects(y, y + height - 1)) return;
    int begin = top > y ? top - y : 0;
    int end = top + rows - y < height ? top + rows - y : height;
    for (int row = begin; row < end; ++row) {
        for (int column = 0; column < width; ++column) {
            Color color = source[row * width + (flipped ? width - 1 - column : column)];
            if (color) pixel(x + column, y + row, color);
        }
    }
}
}


