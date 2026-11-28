#pragma once
#include "species.h"
#include "ambient_tank.h"
#include "water.h"
#include "habitat.h"
#include "research_db.h"

namespace hq {
constexpr unsigned historySize = 64, minute = 60000;
static_assert(sizeof(costs)/sizeof(*costs)==HQ_TECH_COUNT, "Research schema and catalog differ");
struct Point { float x, y; };
struct StartleHistory {
    uint32_t lastSignal, lastStartle;
    uint8_t repeats;
    bool active;
};
constexpr uint32_t adultGrowth = 600000;
constexpr unsigned shellTravelTime=1050;
constexpr uint32_t tankCaptionMs=3000, tankWhisperMs=4000, legacyWhisperMs=7400;
// Five bits encode the species plus one; zero denotes an empty school slot.
inline uint16_t schoolEntry(unsigned species,unsigned trait){
    return static_cast<uint16_t>((trait<<5)|(species+1));
}
inline unsigned schoolSpecies(unsigned entry){return (entry&31u)-1u;}
struct Individual {
    uint32_t id, growth; uint8_t species, variant, shiny, trait, satiety, trust, favorite;
    constexpr Individual(uint32_t identity=0,uint32_t g=0,uint8_t sp=0,uint8_t v=0,uint8_t sh=0,uint8_t t=0,uint8_t fullness=0,uint8_t confidence=0)
        :id(identity),growth(g),species(sp),variant(v),shiny(sh),trait(t),satiety(fullness),trust(confidence),favorite(0){}
};
struct TankPresetData {
    uint8_t groups, decor[HQ_TANK_POSITIONS], installed, running, props, layout[6];
    uint32_t school[HQ_TANK_RESIDENTS];
    uint8_t playthings, relics;
};
constexpr unsigned benthicCount=2;
struct Benthic {
    uint32_t id,growth,remaining;
    uint8_t state,satiety,trust,meals;
    float x,goal;
    uint32_t decisionAt,actionUntil;
    uint8_t action;
    bool right;
};
struct TankData {
    Individual archive[HQ_TANK_STORE];
    TankPresetData presets[HQ_TANK_PRESETS];
    uint8_t fed[HQ_TANK_VISITORS], decor[HQ_TANK_POSITIONS];
    uint16_t decorOwned;
    uint8_t installed, research, mute;
    uint8_t ruleEnabled, ruleSpecies, ruleRarity, ruleShiny, ruleTrait;
    uint8_t storeTier;
    uint8_t fertilizerStock;
    uint32_t fertilizerRemainingMs;
    uint32_t archiveRevision;
    uint32_t achievementFlags;
    uint8_t playOwned, playActive, ballDepth;
    uint8_t growthTech, relicOwned, relicActive, filter, shards, shardMilestones;
    uint32_t incomeRemainder, exchangeId, audioBeatAt;
    uint32_t appetiteElapsedMs, rationElapsedMs, offlineAt;
    uint8_t offlineTier;
    uint8_t audioBeatStrength;
    uint8_t speechOwned, speechActive, speechHead, speechRecent[16];
    float scheduleTempo, nightQuiet, dayWarmth, dayLight, dayQuiet;
    Benthic benthic[benthicCount];
    uint8_t benthicSeen,benthicKept;
    bool enabled, rosterRestored;
};
struct Fish {
    uint32_t id, growth;
    uint8_t variant, shiny, marked, satiety, trust;
    uint8_t interaction, deviceItem, devicePhase, socialRound, grassTip;
    uint32_t grassDue, grassUntil, environmentDue, environmentUntil;
    Point environmentTarget, zoneCandidatePosition, zoneLastPosition;
    uint32_t zoneCandidateSince, zoneCrossedAt, zoneNextCheck;
    uint8_t currentZone, previousZone, zoneReason, zoneCandidate, zoneCandidateReason;
    bool zoneReady;
    uint8_t environmentAction, environmentFixtures;
    int8_t socialSide;
    uint32_t devicePhaseAt, partnerId, socialDue, socialUntil, socialRest, lastShelter;
    Point socialOrigin;
    float socialDir;
    Point path[historySize];
    float x, y, vx, vy, depth, sync;
    float goalX, cruise, kick, tailPhase;
    bool facingRight;
    float activity, nerve, social, curiosity, breath, recentFood;
    uint32_t bubbleDue, age, life, nextTurn, biteUntil, leaveAt;
    uint8_t head, species, state, pellet;
    bool right, leaving, arrived;
};
struct Bubble { float x, y, speed, phase; bool live; };
constexpr unsigned plants = 18;
Point regionalWeedPoint(const HqEngine &,unsigned region,unsigned id,float t,bool resting=false);
Point weedPoint(const HqEngine &, unsigned, float);
Point weedTip(const HqEngine &, unsigned);
struct SwimPose {
    float x, y, sine, cosine, tail;
    int facing;
    Point point(float along, float down, float tailWeight=0) const;
};
Point fishMouth(const HqEngine &, const Fish &, unsigned slot, unsigned preview = 0);
float fishScale(const Fish &);
float fishBodyScale(const Fish &);
float swimEffort(const Fish &);
float swimBeat(unsigned species);
Point bubbleUp(const Water &);
SwimPose swimPose(const HqEngine &, const Fish &);
void nourish(HqEngine&,Fish&,unsigned slot,unsigned satiety,unsigned trust);
unsigned secondaryFood(unsigned species,uint32_t id);
unsigned dropCenterFood(HqEngine &, unsigned count, unsigned kind=0);
struct Food {
    float x, y; bool live; uint8_t kind;
    constexpr Food(float px=0,float py=0,bool active=false,uint8_t type=0):x(px),y(py),live(active),kind(type){}
};
// View depth is independent of the fish's height in the water and follows its ID.
inline unsigned fishViewLayer(const Fish &f){return f.id?f.id%3:1;}
struct Whisper { uint32_t born; uint8_t index; int x, y; bool active; };
float clamp(float n, float lo, float hi);
float wave(float phase);
float absolute(float n);
unsigned form(float sync);
unsigned displayed(const HqEngine &, const Fish &, unsigned slot);
bool has(const HqEngine &, unsigned node);
uint32_t utc(const HqEngine &);
int localMinutes(const HqEngine &);
void drawScene(const HqEngine &, const Canvas &, unsigned preview);
}

struct HqEngine {
    hq::Water water;
    hq::AmbientTank ambientTank;
    hq::Fish fish[HQ_FISH];
    hq::Bubble bubbles[48];
    uint8_t reefBubbleBeat;
    uint32_t weedDue, nextRecruit, serial, lastInviteToken, lastFeederCheck;
    uint8_t lesson, shellState, sensorDisabled, scareSources, shopOwned, shopActive, pendingInviteMask, inviteSlot;
    hq::Food food[12];
    float foodDrift[12];
    uint16_t bottomTime[12];
    uint8_t foodSequence;
    hq::Whisper whisper;
    HqEvent events[HQ_EVENTS];
    float dex[HQ_SPECIES];
    uint16_t meals[HQ_SPECIES];
    uint16_t school[4][HQ_FISH];
    hq::Individual individuals[4][HQ_FISH], pointers[HQ_POINTERS];
    hq::TankData tank;
    uint32_t nextFishId;
    uint32_t shinySeen;
    uint8_t recallIndex, regionPass, propOwned, propActive, selectedFood, foodStock[4], cardSeen[HQ_CARD_BYTES], grass[4][6];
    uint8_t layouts[4][8]={{0,0,8,8,8,8,8,8},{0,0,8,8,8,8,8,8},
                            {0,0,8,8,8,8,8,8},{0,0,8,8,8,8,8,8}};
    uint16_t grassRemainder[4], rationRemainderMs;
    char speech[121];
    uint32_t now, rng, lastTouch, lastSample, lastSave, nextWhisper;
    uint32_t utcBase, utcTick, samples, tech, audio;
    uint32_t scareTime, pulseTime, speechTime, micPower[32], micTotal;
    hq::StartleHistory soundStartle, motionStartle;
    float sampleCredit, pulseX, pulseY, prevX, prevY, prevZ, waveInputX, waveInputY;
    uint32_t discovered;
    uint16_t micBaseline, shellTravelMs;
    int16_t zone;
    uint8_t region, count, beacons[2], eventHead, eventCount, micIndex;
    bool started, synced, utcOnly, imuReady, sleep, night, scare, pulse, shell, dirty, urgent;
    HqSettings settings;
};
