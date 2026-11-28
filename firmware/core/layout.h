#pragma once
#include "engine.h"

namespace hq {
Point regionAnchor(const HqEngine &,unsigned region,unsigned object);
Point regionSource(const HqEngine &,unsigned region,unsigned object);
bool validLayout(unsigned object,unsigned station,unsigned strength);
Point layoutAnchor(const HqEngine &,unsigned object);
Point layoutSource(const HqEngine &,unsigned object);
unsigned layoutStrength(const HqEngine &,unsigned object);
unsigned zoneEquipment(const HqEngine &,unsigned zone);
void switchLayout(HqEngine &,unsigned nextZone);
}
