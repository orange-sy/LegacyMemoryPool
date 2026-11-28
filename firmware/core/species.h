#pragma once
#include "graphics.h"

namespace hq {
struct Species {
    uint8_t region, rarity, affinity, width, height;
    Color primary, accent;
    uint32_t glyphs[10];
    uint8_t glyphCount;
    const Color *sprites;
    const uint8_t *characters;
    const Color (*colourways)[6];
};
}
