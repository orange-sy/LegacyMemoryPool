#pragma once
#include "engine.h"

namespace hq {
enum BenthicState { BenthicAbsent, BenthicVisitor, BenthicResident };
enum BenthicAction { BedRest, BedWalk, BedEat, BedGraze, BedHide };
enum BenthicCommand { BedFeed, BedAdopt, BedRelease };
constexpr unsigned benthicStatusBytes=2+12*benthicCount;
constexpr uint32_t benthicVisitMs=180000;
constexpr uint32_t benthicInterval(unsigned type){return type==0?16000:28000;}
void tickBenthic(HqEngine &,uint32_t runtime,float dt);
void digestBenthic(HqEngine &,unsigned amount);
bool careBenthic(HqEngine &,unsigned type,unsigned action,uint32_t id);
void benthicStatus(const HqEngine &,uint8_t *);
void drawBenthic(const HqEngine &,const Canvas &,unsigned stage);
void drawBenthicSpecimen(const Canvas &,unsigned type,unsigned stage,int x,int y,bool right,float size,unsigned foot);
}
