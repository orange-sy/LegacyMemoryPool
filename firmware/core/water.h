#pragma once
#include "graphics.h"

namespace hq {
struct Habitat {
    Color primary, secondary;
    float damping;
};
extern const Habitat habitats[4];
struct WaterInk { Color crest, reflection; };
extern const WaterInk surfaceInks[4];

struct Water {
    static constexpr int nodes = 32;
    float heights[nodes] = {};
    float speeds[nodes] = {};
    static constexpr float airDepth=14.f, lidY=0.f, floorY=HQ_HEIGHT-1.f;
    static constexpr int columnX(int i){return (i*(HQ_WIDTH-1)+(nodes-1)/2)/(nodes-1);}
    float gap[nodes]={}, transport[nodes]={}, vertical[nodes]={};
    bool projected=false;
    float currentX(float x,float y) const;
    float currentY(float x,float y) const;
    void project();
    uint32_t clock = 0;
    uint32_t remainder = 0;
    bool started = false;
    float slope = 0, target = 0, velocity = 0;
    float surface(float x) const;
    void inject(int x, float impulse);
    void step(uint32_t now, const Habitat &habitat);
    void draw(const Canvas &canvas, uint8_t region, uint32_t now) const;
};
}
