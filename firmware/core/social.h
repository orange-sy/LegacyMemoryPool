#pragma once
#include "engine.h"

namespace hq {
// Coordinates are shared by the device renderer and fish navigation.
Point deviceAnchor(unsigned item);
void cancelInvalidDeviceVisits(HqEngine &);
void socialSteering(HqEngine &, Fish &, float &x, float &y, float &speed, float dt);
}
