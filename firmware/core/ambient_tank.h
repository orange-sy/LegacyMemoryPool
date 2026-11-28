#pragma once
#include "graphics.h"

namespace hq {
enum class Encounter : uint8_t { none, shadow, plankton, leaps, silverSchool, bottomSchool, bubbleCurtain, alien };

struct AmbientTank {
    uint32_t rng, nextRipple, nextEncounter, started;
    Encounter active, previous;
    uint8_t landings;
    bool fromRight;
    float ballX, ballY, ballVx, ballVy;
    uint32_t lastBallHit, ballRound, nextRecordNote;
    uint16_t ballHits;
    uint32_t exchangeTarget, exchangeReturned;
    int shipX;
};

void initAmbientTank(HqEngine &);
void updateAmbientTank(HqEngine &,float dt=.04f);
void drawAmbientTank(const HqEngine &, const Canvas &, unsigned stage, bool foreground);
void drawTankPlaythings(const HqEngine &, const Canvas &, unsigned stage);
}
