#pragma once
#include "aquarium.h"

namespace hq {
// Axes are light, current and vegetation, measured on a 0–4 scale.
unsigned environmentLevel(const HqEngine &, unsigned axis);
int regionalShift(const HqEngine &,unsigned region,unsigned axis);
int environmentShift(const HqEngine &, unsigned axis);
unsigned habitatFit(const HqEngine &, unsigned species);
unsigned residencyFit(const HqEngine &, unsigned species, uint32_t identity);
unsigned habitatSelectionWeight(const HqEngine &, unsigned species, unsigned baseWeight);
unsigned completeArchives(const HqEngine &);
unsigned favoriteFood(unsigned species);
unsigned foodSinkSpeed(unsigned food);
unsigned initialRations();
unsigned grazingPreference(unsigned species);
void tickRations(HqEngine &,uint32_t elapsed);
unsigned dispenseFood(HqEngine &,unsigned kind,unsigned count);
void tickFeeder(HqEngine &);
}
