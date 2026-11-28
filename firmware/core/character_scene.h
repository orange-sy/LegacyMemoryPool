#pragma once
#include "engine.h"

namespace hq {
void sceneMark(const Canvas &c,int x,int y,char ch,Color color);
void sceneWord(const Canvas &c,int x,int y,const char *word,Color color);
void characterSurface(const HqEngine &e,const Canvas &c);
void characterBed(const HqEngine &e,const Canvas &c);
void characterPulse(const Canvas &c,int x,int y,int radius,Color color);
}
