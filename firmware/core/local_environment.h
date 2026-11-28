#pragma once
#include "engine.h"

namespace hq {
struct FieldPatch { Point center; float rx,ry,gain; };
FieldPatch regionalEquipmentField(const HqEngine &,unsigned region,unsigned object);
FieldPatch regionalGrassField(const HqEngine &,unsigned region,unsigned clump,bool resting=false);
float fieldStrength(const FieldPatch &,float x,float y);
struct LocalEnvironment { float temperature, light; };
Point localSource(const HqEngine &,unsigned item);
float equipmentFieldStrength(const HqEngine &,unsigned object,float x,float y);
void localFieldStrengths(const HqEngine &,float x,float y,float out[6]);
bool zoneProbe(const HqEngine &,unsigned zone,Point &position,LocalEnvironment &value);
void refreshEnvironmentZones(HqEngine &);
void updateFishZone(HqEngine &,Fish &);
LocalEnvironment localEnvironment(const HqEngine &,float x,float y);
unsigned localResidencyFit(const HqEngine &,const Fish &);
bool environmentSteering(HqEngine &,Fish &,float &x,float &y,float &speed);
struct HabitatPreference { int temperature[3]; float flow,quiet,comfort; };
HabitatPreference habitatPreference(const Fish &);
struct TankAmenities;
unsigned tankHabitatFit(const Fish &,LocalEnvironment,TankAmenities);
constexpr unsigned habitatProfileSize=8;
void tankHabitatProfiles(const HqEngine &,uint8_t *);
}
