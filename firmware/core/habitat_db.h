#pragma once
// Generated from assets/habitat.json by native_catalog.py.
namespace hq {
constexpr unsigned char waterDefaults[4][3] = {{2, 2, 2}, {0, 1, 1}, {4, 2, 4}, {1, 0, 0}};
constexpr unsigned char speciesTargets[][3] = {{4, 2, 3}, {1, 0, 1}, {4, 4, 0}, {1, 2, 4}, {0, 0, 2}, {0, 3, 0}, {3, 1, 3}, {1, 0, 4}, {4, 4, 2}, {2, 4, 0}, {0, 0, 3}, {1, 3, 1}, {4, 2, 4}, {0, 1, 3}, {3, 3, 4}, {1, 1, 1}, {2, 1, 3}, {4, 4, 1}, {0, 1, 0}, {0, 1, 2}, {2, 2, 2}, {2, 1, 4}, {3, 1, 3}, {4, 3, 3}, {1, 0, 1}, {2, 1, 1}, {0, 2, 1}, {1, 3, 0}};
constexpr int zoneTemperatures[] = {24, 16, 27, 19};
constexpr signed char shopHeat[] = {1, -2, 0, 0, 0, 0, 0, 0};
constexpr unsigned char temperatureBands[][2] = {{23, 27}, {21, 25}, {24, 28}, {15, 20}, {13, 17}, {14, 19}, {24, 28}, {23, 27}, {26, 30}, {17, 21}, {15, 19}, {21, 24}, {24, 28}, {14, 17}, {25, 29}, {16, 20}, {21, 26}, {24, 28}, {13, 17}, {13, 16}, {16, 20}, {25, 28}, {24, 28}, {27, 31}, {17, 21}, {18, 22}, {15, 19}, {17, 20}};
struct ShopItem { unsigned char price, parent, archives; signed char axis, step; };
constexpr ShopItem shopItems[] = {{8, 0, 0, 0, 2}, {12, 0, 0, 1, 2}, {16, 0, 0, 2, 2}, {24, 1, 0, 0, -2}, {30, 7, 0, 1, -2}, {36, 2, 0, 2, -2}, {96, 4, 8, -1, 0}, {54, 6, 2, -1, 0}};
constexpr unsigned feederPeriodMs = 90000, feederPortion = 2;
struct PassRule { unsigned char price, archives; };
constexpr PassRule passRules[] = {{0, 0}, {12, 0}, {36, 1}, {84, 3}};
struct PropRule { unsigned char price, region; };
constexpr PropRule propRules[] = {{12, 0}, {24, 1}, {48, 2}};
struct FoodRule { unsigned char price, pack, capacity, sink; };
constexpr FoodRule foodRules[] = {{2, 12, 240, 29}, {4, 12, 240, 15}, {6, 12, 240, 25}, {8, 12, 240, 44}};
constexpr unsigned char speciesFood[] = {1, 1, 2, 3, 2, 2, 1, 3, 2, 1, 3, 3, 1, 2, 1, 2, 3, 2, 2, 2, 3, 1, 2, 2, 3, 1, 2, 2};
constexpr unsigned char grazeLevels[] = {2, 0, 0, 2, 0, 0, 1, 1, 2, 0, 0, 0, 3, 0, 3, 1, 1, 0, 0, 0, 1, 1, 0, 0, 0, 2, 0, 0};
constexpr unsigned startingRations=24, rationPeriodMs=60000, rationYield=4;
}
