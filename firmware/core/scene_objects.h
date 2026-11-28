#pragma once
#include "engine.h"
namespace hq {
void fieldPatterns(const HqEngine &,const Canvas &,unsigned stage);
void apparatus(const HqEngine &e,const Canvas &c,const Habitat &h,unsigned stage);
void deviceLip(const HqEngine &,const Fish &,const Canvas &,unsigned stage);
void morsel(const Canvas &c,int x,int y,unsigned kind,unsigned stage);
}
