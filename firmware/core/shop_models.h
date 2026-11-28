#pragma once
#include "engine.h"

namespace hq {
Point equipmentAnchor(unsigned item);
void fixture(const Canvas &c,int x,int y,unsigned item,unsigned stage);
void rationPortrait(const Canvas &c,int x,int y,unsigned item,unsigned stage);
void propPortrait(const Canvas &c,int x,int y,unsigned item,unsigned stage);
}
