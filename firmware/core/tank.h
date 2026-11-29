#pragma once
#include "engine.h"

namespace hq {
enum TankResearch { FishSpeech, AutoCatalog, ExtraSlot, ExtraPower };
enum TankOp { TankMark = 0x20, TankAssign, TankRelease, TankRule, TankResearchBuy, TankSpeech,
              TankDecorBuy, TankDecorPlace, TankDevice, TankPreset, TankDiscard, TankCapacityBuy, TankFavorite,
              TankFertilizerBuy, TankFertilizerUse, TankWithdraw, TankPlaything, TankRelic, TankFilter, TankExchange, TankSpeechPack, TankBenthic };
constexpr unsigned tankRecordBytes = 19;
constexpr unsigned tankHeaderBytes = 32;
constexpr unsigned tankPresetBytes = 33;
constexpr unsigned tankStatusBytes = tankHeaderBytes + tankRecordBytes * HQ_TANK_FISH +
    tankPresetBytes * HQ_TANK_PRESETS;
constexpr unsigned tankArchiveRecordBytes = 15;
constexpr unsigned tankArchiveHeaderBytes = 21 + HQ_TANK_RESIDENTS;
constexpr unsigned tankPreviousSaveBytes = HQ_SAVE_BYTES + tankArchiveHeaderBytes + tankArchiveRecordBytes * HQ_TANK_STORE +
    tankPresetBytes * HQ_TANK_PRESETS + 4;
constexpr unsigned tankFertilizerSaveBytes = tankPreviousSaveBytes + 5;
constexpr unsigned tankMedalSaveBytes = tankFertilizerSaveBytes + 2;
constexpr unsigned tankPlaySaveBytes = tankMedalSaveBytes + 2 + 3 + HQ_TANK_PRESETS;
constexpr unsigned tankProgressSaveBytes = tankPlaySaveBytes + 14 + HQ_TANK_PRESETS;
constexpr unsigned tankSpeechSaveBytes = tankProgressSaveBytes + 19;
constexpr unsigned benthicSaveRecordBytes=16;
constexpr unsigned tankBenthicSaveBytes = tankSpeechSaveBytes + 2 + benthicSaveRecordBytes*benthicCount;
constexpr unsigned tankSaveBytes = tankBenthicSaveBytes + 13;
enum TankAchievementBits {
    FirstEncounterAchievement=7, RippleAchievement=10, AdoptionAchievement=11,
    AssignedAchievement=12, FertilizerAchievement=13, SilverSchoolAchievement=14,
    BottomSchoolAchievement=15, BubbleCurtainAchievement=16, BallTeamAchievement=17,
    WhaleRecordAchievement=18, FullPowerAchievement=19, AlienExchangeAchievement=20,
    NewHabitatStory=21, NightStory=22, ConchWakeStory=23,
};
constexpr unsigned tankAchievementMask=(1u<<(ConchWakeStory+1))-1;
constexpr unsigned tankEnvironmentBytes=13+2*HQ_SPECIES;
enum Plaything { FloatingBall=0, Gramophone, BubbleTower };
constexpr uint8_t playthingPrices[]={32,66,42};
constexpr unsigned placedPlayMask=7, pausedPlayMask=0x60, playStateMask=placedPlayMask|pausedPlayMask;
inline bool playthingRunning(const HqEngine &e,unsigned item){
    return (e.tank.playActive&(1u<<item)) && !(e.tank.playActive&(16u<<item));
}
void recordTankAchievement(HqEngine &,unsigned bit);
void trackTankPower(HqEngine &);
constexpr unsigned fertilizerStockLimit = 12, fertilizerDurationMs = 180000;
constexpr unsigned fertilizerCost = 12;
constexpr unsigned tankCollectionPage = 20;
constexpr unsigned tankCollectionBytes = 2 + (2+tankRecordBytes)*tankCollectionPage;
constexpr unsigned tankReleaseBytes = HQ_TANK_STORE/8 + 4;
unsigned tankCapacity(unsigned tier);
bool tankDecorFits(unsigned position,unsigned item);
unsigned tankSuiteWeight(const HqEngine &,unsigned origin);
void tankCollection(const HqEngine &,unsigned offset,unsigned species,unsigned rarity,unsigned filters,uint8_t *);
bool tankHas(const HqEngine &, unsigned node);
void enableTank(HqEngine &);
bool tankLayoutAllowed(const HqEngine &,unsigned object,unsigned value);
bool tankStored(const HqEngine &, uint32_t id);
bool tankMark(HqEngine &, unsigned slot);
void tankFed(HqEngine &, unsigned slot);
void tankDigest(HqEngine &, unsigned amount);
void tankStatus(const HqEngine &, uint8_t *);
void tankEnvironment(const HqEngine &, uint8_t *);
enum GrowthTech { ResidentFour, VisitorTwo, ResidentFive, VisitorThree, LuminousSpores, AlienRelay, OfflineSampling };
enum Relic { BinaryKelp, FiberCoral, InvertedKelp, FloppyRelic, HoloBeacon, Atlantis, ZenPack, NightPack };
constexpr unsigned relicPrices[]={110,210,420,4,7,1350,95,180};
constexpr unsigned relicGates[]={6,11,15,17,21,24,6,10};
constexpr unsigned growthPrices[]={30,58,110,210,80,500};
constexpr unsigned growthGates[]={4,7,11,15,8,23};
struct OfflineResearch { uint8_t gate,percent,hours,cap; uint16_t price; };
constexpr OfflineResearch offlineResearch[]={{3,25,8,32,12},{8,35,12,64,35},{15,45,24,128,90}};
constexpr unsigned offlineTierCount=sizeof(offlineResearch)/sizeof(*offlineResearch);
constexpr unsigned incomeUnit=6000000;
constexpr unsigned tankProgressBytes=100;
constexpr unsigned speechPackCount=4;
constexpr unsigned speechPackPrices[]={135,240,160,195};
constexpr unsigned speechPackGates[]={7,13,9,11};
constexpr unsigned tankSpeechLines=104;
void trackTankDay(HqEngine &,int local);
bool tankPrefersRest(const HqEngine &,const Fish &);
unsigned chooseTankWhisper(HqEngine &,const Fish &,int local,uint32_t ticket);
constexpr unsigned rarityRates[]={16,24,32,40};
constexpr uint32_t tankAppetitePeriodMs=15*minute;
constexpr unsigned tankRationMinutes=30, tankRationPeriodMs=tankRationMinutes*minute;
constexpr unsigned tankStartingRations=24, tankBasicFoodLimit=24, tankFoodPack=4, tankFoodCapacity=16;
constexpr uint32_t firstWallEpoch=1600000000u;
unsigned tankResidents(const HqEngine &);
unsigned tankGuests(const HqEngine &);
unsigned tankIncomeRate(const HqEngine &);
void tickTankEconomy(HqEngine &,uint32_t runtime);
void tankCheckpoint(HqEngine &,uint32_t epoch);
unsigned tankCollectOffline(HqEngine &,uint32_t epoch);
void tankElapsedAppetite(HqEngine &,uint32_t elapsed);
void tankProgress(const HqEngine &,uint8_t *);
bool canExchange(const HqEngine &);
bool finishTankExchange(HqEngine &);
void spawnTankExchange(HqEngine &,unsigned slot,unsigned species);
inline bool growthHas(const HqEngine &e,unsigned node){return e.tank.growthTech&(1u<<node);}
inline bool relicActive(const HqEngine &e,unsigned item){return e.tank.relicActive&(1u<<item);}
float tankRhythm(const HqEngine &,const Fish &);
bool scanningRelic(const HqEngine &,const Fish &);
bool holoFishLit(const HqEngine &,const Fish &);
void drawTankRelics(const HqEngine &,const Canvas &,unsigned stage,bool front=false);
Color tankFilterPixel(Color,unsigned filter,int y);
bool tankCanName(const HqEngine &,uint32_t id);
unsigned naturalVisitorWeight(const HqEngine &,unsigned species,unsigned baseline);
unsigned visitorBaseline(unsigned rarity,unsigned count);
void sound(HqEngine &,unsigned cue);
int tankCommand(HqEngine &, unsigned op, const uint8_t *, unsigned size);
void tankTemperament(const Individual &, uint8_t out[4]);
unsigned tankTrait(const Individual &);
bool applyTankSchool(HqEngine &, const uint32_t *);
struct TankComfort { float temperature, comfort, quiet; unsigned preference; };
struct TankAmenities { float comfort, quiet, flow; };
TankAmenities tankAmenities(const HqEngine &,float x,float y);
TankComfort tankComfort(const HqEngine &, const Fish &);
float tankObservationBoost(const TankComfort &);
float tankTemperature(const HqEngine &,float x,float y);
struct Canvas;
void tankBackdrop(const HqEngine &, const Canvas &, unsigned stage);
}
