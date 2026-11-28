#pragma once
#include "engine.h"

namespace hq {
unsigned grassLevel(const HqEngine &,unsigned region);
float grassHeight(unsigned amount);
unsigned grazingWeight(const HqEngine &,unsigned species,unsigned base);
void growGrass(HqEngine &,uint32_t elapsed);
bool grazingSteering(HqEngine &,Fish &,unsigned slot,float &x,float &y,float &speed);
void grazeBite(HqEngine &,Fish &,unsigned slot);
}
