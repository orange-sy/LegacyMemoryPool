#include "engine.h"
#include "social.h"
#include "layout.h"
#include "grazing.h"
#include "local_environment.h"
#include "visitors.h"
#include "habitat.h"
#include "fish_db.h"
#include "tank.h"
#include "benthic.h"
#ifndef HQ_WASM
#include <new>
#else
inline void *operator new(size_t, void *address) { return address; }
#endif

namespace hq {
static_assert(sizeof(fish_db)/sizeof(*fish_db)==HQ_SPECIES, "Species art and school capacity differ");
float clamp(float n, float lo, float hi) { return n < lo ? lo : n > hi ? hi : n; }
float absolute(float n) { return n < 0 ? -n : n; }
float wave(float a) {
    constexpr float pi = 3.14159265359f;
    a -= static_cast<int>(a / (2 * pi)) * (2 * pi);
    if (a > pi) a -= 2 * pi;
    if (a < -pi) a += 2 * pi;
    float v = 1.27323954f * a - .405284735f * a * absolute(a);
    return v + .225f * (v * absolute(v) - v);
}
unsigned secondaryFood(unsigned species,uint32_t id){
    return 1+(favoriteFood(species)+((id^(id>>8)^species)&1u))%3;
}
float fishScale(const Fish &f) {
    return f.id ? .72f + .28f*(f.growth/float(adultGrowth)) : 1.f;
}
float fishBodyScale(const Fish &f){return 1.48f*fishScale(f);}
float swimEffort(const Fish &f) { return clamp((absolute(f.vx)+.5f*absolute(f.vy))/52.f,0,1); }
float swimBeat(unsigned species) {
    constexpr float beats[]={10.4f,5.4f,13.f,13.f,5.4f,5.4f,10.4f,5.4f,13.f,5.4f,10.4f,13.f,9.3f,7.6f,11.4f,4.8f,9.2f,9.8f,6.8f,4.6f,5.6f,3.9f,5.2f,7.4f,6.f,7.7f,5.2f,4.2f};
    return beats[species];
}
Point SwimPose::point(float along,float down,float tailWeight) const {
    float dx=along*facing, dy=down+tail*tailWeight;
    return {x+dx*cosine-dy*sine,y+dx*sine+dy*cosine};
}
// atan(v) with a positive horizontal denominator, including steep dives.
static float courseAngle(float v) {
    float a=absolute(v), r=a>1 ? 1/a : a;
    float angle=r*(.78539816f + .273f*(1-r));
    if(a>1) angle=1.57079633f-angle;
    return v<0 ? -angle : angle;
}
SwimPose swimPose(const HqEngine &e,const Fish &f) {
    const int face=f.facingRight?1:-1;
    float effort=swimEffort(f);
    // Screen y increases downwards: the body axis leans with the waterline.
    float angle=clamp(.56f*courseAngle(f.vy*face/(24.f+absolute(f.vx))) +
                      .66f*courseAngle(e.water.slope) + .16f*face*clamp(e.prevY,-1,1),-.5f,.5f);
    float bob=wave(f.tailPhase-.9f)*(1.4f+1.4f*effort);
    if(e.tank.enabled){
        const float dance=tankRhythm(e,f);
        angle+=dance*.23f;bob+=dance*6.f;
    }
    return {f.x,f.y+bob,wave(angle),wave(angle+1.57079633f),
            wave(f.tailPhase)*(3.5f+3.5f*effort),face};
}
Point bubbleUp(const Water &water){
    // The bulk slope lags the board during a slosh but ignores local wave crests.
    const float s=water.slope,squared=1+s*s;
    float inverse=.75f;
    for(int i=0;i<3;i++)inverse*=1.5f-.5f*squared*inverse*inverse;
    return {s*inverse,-inverse};
}
unsigned form(float sync) { return sync >= 80 ? 3 : sync >= 40 ? 2 : 1; }
bool has(const HqEngine &e, unsigned n) { return e.tech & (1u << n); }
unsigned displayed(const HqEngine &e, const Fish &, unsigned) {
    unsigned unlocked = has(e, 2) ? 3 : has(e, 1) ? 2 : 1;
    return e.settings.form && e.settings.form <= unlocked ? e.settings.form : unlocked;
}
Point fishMouth(const HqEngine &e, const Fish &f, unsigned, unsigned) {
    const auto pose=swimPose(e,f);
    const float body=fishBodyScale(f);
    if (f.species==1) return pose.point(0,3.f*body);
    if (f.species==4) return pose.point(6.f*body,body);
    if (f.species>=12) {
        constexpr Point snouts[]={{12,1},{18,0},{11,0},{10,0},{11,1},{14,0},{10,-2},{6,1},{10,1},{9,-8},{12,-1},{17,0},{10,0},{10,0},{16,-1},{20,0}};
        const auto &nose=snouts[f.species-12];return pose.point(nose.x*body,nose.y*body);
    }
    const float scale=f.species==6 && e.scare ? 2.f : 1.f;
    return pose.point(fish_db[f.species].width*.36f*scale*body,0);
}
Point regionalWeedPoint(const HqEngine &e,unsigned region,unsigned id,float t,bool resting) {
    // Root clusters leave a channel across the centre of the shoal.
    constexpr float roots[] = {20,42,92,179,246,293};
    constexpr float heights[] = {55,73,33,20,52,66};
    unsigned clump=id/3, stalk=id%3;
    float side=static_cast<int>(stalk)-1;
    float height=heights[clump]*(stalk==1 ? 1.f : (stalk==0 ? .69f : .83f));
    if(region==1)height*=.83f;
    if(region==3)height*=.46f;
    height *= 1.18f*grassHeight(e.grass[region][clump])*(1.f+.12f*regionalShift(e,region,2));
    float phase=(e.now%360000)*.001f;
    const int flowShift = regionalShift(e,region,1);
    float current=(resting?0.f:clamp(e.water.slope,-.35f,.35f)*42.f + e.water.currentX(roots[clump],180.f)*.18f) * (1.f+.2f*flowShift) + (flowShift>0 ? 3.f*flowShift : 0.f);
    float sway=resting?0.f:(wave(phase*1.47f+clump*.95f-t*2.1f)*6.f + wave(phase*.73f+stalk)*2) * (1.f+.22f*flowShift);
    float x=roots[clump]+side*4 + side*16*t + (sway+current)*t*t;
    // Each basal blade bows independently. Its ends retain their exact physical
    // positions for bottom anchoring, bubble emission and grazing.
    const float lean=stalk==0?-.20f:stalk==2?.23f:(clump%2?-.18f:.17f);
    const float bow=clamp(height*lean,-17.f,17.f);
    x+=(clamp(x+bow,2.f,317.f)-x)*(4.f*t*(1.f-t));
    return {x,232.f - (clump%2)*3.f - height*t};
}
Point weedPoint(const HqEngine &e,unsigned id,float t){return regionalWeedPoint(e,e.region,id,t);}
Point weedTip(const HqEngine &e,unsigned i){return weedPoint(e,i,1.f);}
uint32_t utc(const HqEngine &e) { return e.synced ? e.utcBase + (e.now - e.utcTick) / 1000 : 0; }
void sound(HqEngine &e, unsigned id) {
    if (e.settings.volume) e.audio = ((e.audio & 0xffffff00u) + 256) | id;
}
unsigned visitorBaseline(unsigned rarity,unsigned count) {
    constexpr unsigned base[] = {650, 250, 85, 15};
    return base[rarity]*12/count;
}
unsigned naturalVisitorWeight(const HqEngine &e,unsigned i,unsigned weight) {
    const auto &s=fish_db[i];
    for (unsigned beacon : e.beacons) {
        if ((beacon == 1 && s.affinity == 1) || (beacon == 2 && s.affinity == 2)) weight = weight * 3 / 2;
        if (beacon==3 && s.affinity==3) weight=weight*3/2;
        if (beacon == 3 && s.rarity == 0) weight = weight * 3 / 10;
        if (beacon == 4 && s.rarity == 3) weight *= 3;
    }
    weight=grazingWeight(e,i,habitatSelectionWeight(e,i,weight));
    weight=visitorWeight(e,i,weight);
    return e.tank.enabled ? weight*tankSuiteWeight(e,s.region)/100 : weight;
}
int localMinutes(const HqEngine &e) { return (static_cast<int>((utc(e) % 86400) / 60) + e.zone + 1440) % 1440; }
}

namespace {
using namespace hq;
uint32_t random(HqEngine &e, uint32_t limit) {
    e.rng ^= e.rng << 13;
    e.rng ^= e.rng >> 17;
    e.rng ^= e.rng << 5;
    return e.rng % limit;
}
void snapshot(HqEngine &e, const Fish &f, uint8_t kind) {
    if(kind>=1 && kind<=7)recordTankAchievement(e,kind-1);
    const auto rarity = fish_db[f.species].rarity;
    ++e.serial;
    e.events[e.eventHead] = {e.synced ? utc(e) : e.now / 1000, f.species, e.region, kind, static_cast<uint8_t>(displayed(e,f,0) | (kind==2 ? (f.sync>=100 ? 4 : form(f.sync))<<4 : 0))};
    e.eventHead = (e.eventHead + 1) % HQ_EVENTS;
    if (e.eventCount < HQ_EVENTS) ++e.eventCount;
    if (kind <= 2) e.samples += e.tank.enabled ? (kind == 2 ? 1 : 1 + rarity/2) : (kind == 2 ? 2 : 1 + rarity);
    e.dirty = true;
    e.urgent = true;
    
}
void progress(HqEngine &e, Fish &f, float amount) {
    float &best = e.dex[f.species];
    // A long elapsed tick may cross more than one archive tier.
    while (amount > 0.f && best < 100.f) {
        const float limit = best < 40.f ? 40.f : best < 80.f ? 80.f : 100.f;
        const float rate = best < 40.f ? 1.6f : best < 80.f ? .8f : .30f;
        const float required = (limit - best) / rate;
        if (amount < required) {
            best = clamp(best + amount * rate, 0, limit);
            amount = 0;
        } else {
            best = limit;
            amount -= required;
        }
        f.sync = best;
        e.dirty = true;
        if (best == limit) snapshot(e, f, 2);
    }
}
unsigned choose(HqEngine &e, unsigned slot) {
    unsigned tiers[4] = {}, weights[HQ_SPECIES] = {}, sum = 0;
    for (const auto &s : fish_db) if (e.tank.enabled || s.region == e.region) ++tiers[s.rarity];
    for (unsigned i = 0; i < HQ_SPECIES; ++i) {
        const auto &s = fish_db[i];
        if (!e.tank.enabled && s.region != e.region) continue;
        unsigned weight=naturalVisitorWeight(e,i,visitorBaseline(s.rarity,tiers[s.rarity]));
        // A paid invitation favours absent species without bypassing habitat or rarity.
        if (e.pendingInviteMask==(1u<<e.region) && e.inviteSlot==slot+1) {
            bool present=false;
            for(unsigned j=0;j<e.count;j++)
                if(j!=slot && e.fish[j].species==i && !e.fish[j].leaving) present=true;
            if(!present) weight*=3;
        }
        weights[i] = weight;
        sum += weight;
    }
    unsigned ticket = random(e, sum);
    for (unsigned i = 0; i < HQ_SPECIES; ++i) {
        if (ticket < weights[i]) return i;
        ticket -= weights[i];
    }
    return 0;
}
void recordCard(HqEngine &e,const Fish &f){
    unsigned index=6*f.species+3*f.shiny+f.variant;
    auto &byte=e.cardSeen[index/8];uint8_t mask=1u<<(index%8);
    if(!(byte&mask)){byte|=mask;e.dirty=e.urgent=true;}
}
void arrive(HqEngine &e, Fish &f) {
    recordCard(e,f);
    f.arrived = true;
    if (e.pendingInviteMask == (1u << e.region) && e.inviteSlot == unsigned(&f-e.fish)+1) {
        e.pendingInviteMask = e.inviteSlot = e.recallIndex = 0;
        e.dirty = e.urgent = true;
    }
    const unsigned bit = 1u << f.species;
    if (f.shiny && !(e.shinySeen & bit)) { e.shinySeen|=bit; e.urgent=e.dirty=true; }
    if (!(e.discovered & bit)) {
        if (f.species == 11 && (e.lesson & 4)) {
            // The completed calibration contributes three samples on its first recorded visit.
            e.samples += 3;
            f.right = !f.right;
            f.goalX = f.right ? 294.f : 25.f;
            f.vx *= .14f;
        }
        e.discovered |= bit;
        snapshot(e, f, 1);
    }
    if (fish_db[f.species].rarity == 3) {
        e.pulse = true;
        e.pulseTime = e.now; e.pulseX=f.x;e.pulseY=f.y;
        sound(e, HQ_PULSE);
    }
}
// Preferred percent of the water column, in catalog order (0 is the surface).
constexpr uint8_t preferredDepth[HQ_SPECIES]={
    24,44,34,67,56,74,71,98,46,45,73,57,68,80,
    51,49,88,23,61,76,92,77,54,56,94,44,78,58,
};
float tankCruiseDepth(const Fish &f,float variation) {
    constexpr float span=218.f-Water::airDepth;
    return Water::airDepth+span*preferredDepth[f.species]*.01f+variation;
}
void spawn(HqEngine &e, Fish &f, unsigned slot, bool visible, bool resume=false) {
    f = {};
    unsigned cached=resume ? e.school[e.region][slot] : 0;
    auto &individual=e.individuals[e.region][slot];
    bool recalled=e.recallIndex && e.pendingInviteMask==(1u<<e.region) && e.inviteSlot==slot+1;
    if(recalled) {
        individual=e.pointers[e.recallIndex-1];
    } else if(!cached || !individual.id || cached!=schoolEntry(individual.species,individual.trait)) {
        constexpr unsigned starters[]={0,1,3,4,6};
        const unsigned tutorialSlot=e.tank.enabled?HQ_TANK_RESIDENTS:2;
        unsigned species=cached ? schoolSpecies(cached) :
            e.tank.enabled && slot<HQ_TANK_RESIDENTS ? starters[slot] :
            !e.region && slot<2 ? slot :
            !e.region && slot==tutorialSlot && !(e.discovered & (1u<<11)) ? 11 : choose(e,slot);
        auto trait=static_cast<uint8_t>(cached ? cached>>5 : random(e,16));
        unsigned draw=random(e,100);
        auto variant=static_cast<uint8_t>(draw<60?0:draw<90?1:2);
        auto shiny=static_cast<uint8_t>(random(e,has(e,11)?researchedShinyDenominator:baseShinyDenominator)==0);
        const uint8_t startingSatiety=e.tank.enabled && slot<HQ_TANK_RESIDENTS?65:0;
        individual={e.nextFishId++,0,static_cast<uint8_t>(species),variant,shiny,trait,startingSatiety};
        e.dirty=e.urgent=true;
    }
    f.environmentDue=e.now;
    f.id=individual.id; f.growth=individual.growth; f.variant=individual.variant;
    f.species=individual.species; f.shiny=individual.shiny;
    f.satiety=individual.satiety; f.trust=individual.trust;
    for(const auto &pointer:e.pointers)if(pointer.id==f.id)f.marked=1;
    if(cached && (!(e.discovered & (1u<<f.species)) || (f.shiny && !(e.shinySeen & (1u<<f.species)))))visible=false;
    e.school[e.region][slot]=schoolEntry(f.species,individual.trait);
    // Temperament follows identity through migration and slot reassignment.
    uint32_t personality=0x9e3779b9u*(1+individual.trait+16*(f.id+17*f.species));
    auto variation=[&](unsigned limit){personality=personality*1664525u+1013904223u;return (personality>>8)%limit;};
    f.activity = .75f + variation(51) * .01f;
    f.nerve = variation(100) * .01f;
    f.social = variation(100) * .01f;
    f.curiosity = variation(100) * .01f;
    if(e.tank.enabled){
        uint8_t traits[4];tankTemperament(individual,traits);
        f.activity=.75f+.005f*traits[0];
        f.nerve=.01f*traits[1];f.social=.01f*traits[2];f.curiosity=.01f*traits[3];
    }
    f.breath = random(e, 628) * .01f;
    f.bubbleDue = e.now + 450 + random(e, 1800);
    f.sync = e.dex[f.species];
    f.life = (15 + random(e, 76)) * minute;
    f.right = random(e, 2) == 0;
    if (visible && slot == 0 && !e.region && !(e.lesson & 1)) f.right=true;
    f.x = visible ? 40.f + ((slot * 83) % 229) + random(e, 14) : f.right ? -31.f : 351.f;
    if (visible && !slot && !e.region && !(e.lesson & 1)) f.x=260;
    if(f.species==7)f.depth=217.f;
    else{
        const float offset=random(e,14);
        f.depth=e.tank.enabled?tankCruiseDepth(f,offset-6.5f):65.f+((slot*31)%105)+offset;
    }
    f.y=f.depth;
    const float speed = visible ? 21.f : 42.f;
    f.vx = f.right ? speed : -speed;
    f.nextTurn = 1900; f.cruise=1; f.kick=f.tailPhase=f.breath; f.facingRight=f.right;
    f.goalX=f.right?310.f:10.f;
    for (auto &p : f.path) p = {f.x, f.y};
    if (visible) {
        if (cached) { f.arrived = true; recordCard(e,f); }
        else arrive(e, f);
        updateFishZone(e,f);
    }
}
bool waitingHere(const HqEngine &e) {
    return e.pendingInviteMask == (1u << e.region) && !e.inviteSlot;
}
void recruit(HqEngine &e, unsigned slot) {
    if (waitingHere(e)) e.inviteSlot = static_cast<uint8_t>(slot + 1);
    if(e.tank.enabled && slot>=HQ_TANK_RESIDENTS)e.tank.fed[slot-HQ_TANK_RESIDENTS]=0;
    spawn(e,e.fish[slot],slot,false);
    e.dirty = e.urgent = true;
}
void fill(HqEngine &e, bool visible) {
    const bool open = e.discovered & (1u << 11);
    const unsigned capacity = hq_capacity(&e);
    if (open && !visible && !waitingHere(e) && static_cast<int32_t>(e.now-e.nextRecruit)<0) return;
    while (e.count < capacity) {
        unsigned slot=e.count++;
        if(e.tank.enabled && slot>=tankResidents(e) && slot<HQ_TANK_RESIDENTS)continue;
        if(e.tank.enabled && e.tank.rosterRestored && slot<HQ_TANK_RESIDENTS && !e.individuals[0][slot].id)continue;
        bool invited=e.pendingInviteMask==(1u<<e.region) && e.inviteSlot==slot+1;
        const unsigned tutorialSlot=e.tank.enabled?HQ_TANK_RESIDENTS:2;
        const bool captured=e.tank.enabled && slot>=HQ_TANK_RESIDENTS && e.tank.fed[slot-HQ_TANK_RESIDENTS]==255;
        if (captured || (waitingHere(e) && (!e.tank.enabled || slot>=tutorialSlot) && !e.school[e.region][slot])) recruit(e,slot);
        else spawn(e,e.fish[slot],slot,visible && !invited && (open || slot!=tutorialSlot),true);
        if (open && !visible) {
            e.nextRecruit=e.now+850+random(e,650);
            break;
        }
    }
}
void trace(Fish &f) {
    const auto &p = f.path[f.head];
    if (absolute(f.x - p.x) + absolute(f.y - p.y) >= 1.7f) {
        f.head = (f.head + 1) & (historySize - 1);
        f.path[f.head] = {f.x, f.y};
    }
}
// Reserve a feeding approach, as well as the pellet itself: two nearby grains
// falling together form one feeding spot until the current separates them.
bool startled(const HqEngine &e,const Fish &f){
    return e.scare && f.species!=7 && f.nerve+.004f*f.trust<.8f;
}
void digest(HqEngine &e,unsigned elapsed){
    // Operate once per whole step. Cached fish and departed pointer records
    // digest at the same rate without an offline penalty to trust.
    unsigned units;
    if(e.tank.enabled){
        const auto partial=e.tank.appetiteElapsedMs+elapsed%tankAppetitePeriodMs;
        units=elapsed/tankAppetitePeriodMs+partial/tankAppetitePeriodMs;
        e.tank.appetiteElapsedMs=partial%tankAppetitePeriodMs;
    }else units=elapsed/4000u+((e.now-elapsed)%4000u+elapsed%4000u)/4000u;
    if(!units)return;
    auto decay=[&](uint8_t &v){if(v){v=units>=v?0:static_cast<uint8_t>(v-units);e.dirty=true;}};
    for(auto &region:e.individuals)for(auto &fish:region)decay(fish.satiety);
    for(auto &fish:e.pointers)decay(fish.satiety);
    if(e.tank.enabled)tankDigest(e,units);
    for(unsigned i=0;i<e.count;i++)e.fish[i].satiety=e.individuals[e.region][i].satiety;
}
void assignPellets(HqEngine &e) {
    Point mouths[HQ_FISH];
    uint8_t previous[HQ_FISH];
    bool feedingSpot[12]={};
    bool submerged=false;
    for(const Food &grain:e.food) if(grain.live && grain.y>=e.water.surface(grain.x)) submerged=true;
    for(unsigned i=0;i<e.count;i++){
        Fish &f=e.fish[i]; previous[i]=f.pellet; f.pellet=0;
        if(submerged && f.id) mouths[i]=fishMouth(e,f,i);
    }
    if(!submerged)return;
    for(unsigned grain=0;grain<12;grain++){
        const Food &food=e.food[grain];
        if(!food.live || food.y<e.water.surface(food.x))continue;
        bool clear=true;
        for(unsigned j=0;j<grain;j++)if(feedingSpot[j] &&
            absolute(food.x-e.food[j].x)<42.f && absolute(food.y-e.food[j].y)<28.f)clear=false;
        if(!clear)continue;
        unsigned winner=e.count; float best=1e9f;
        for(unsigned i=0;i<e.count;i++){
            const Fish &f=e.fish[i];
            if(!f.arrived || f.leaving || f.satiety>=80 || f.pellet || (f.species==7 && food.y<190.f) || startled(e,f))continue;
            float dx=food.x-mouths[i].x,dy=food.y-mouths[i].y;
            float distance=dx*dx+dy*dy;
            const bool favorite=food.kind==favoriteFood(f.species);
            const bool second=food.kind==secondaryFood(f.species,f.id);
            float range=116+72*f.curiosity+.23f*f.trust+(favorite?20.f:second?10.f:0.f);
            if(distance>range*range)continue;
            // Recent meals rotate the next approach toward less-fed neighbours.
            float score=distance*(favorite?.67f:second?.84f:1.f)+f.satiety*18.f+f.recentFood*1350.f-(previous[i]==grain+1 ? 1700.f : 0.f);
            if(score<best){best=score;winner=i;}
        }
        if(winner<e.count){e.fish[winner].pellet=grain+1;feedingSpot[grain]=true;}
    }
}
static float submergedCeiling(const Water &water,float center,float radius,float vertical){
    const float left=water.surface(center-radius),right=water.surface(center+radius);
    const float middle=water.surface(center);
    float level=left>right?left:right;
    return (level>middle?level:middle)+vertical;
}
void swim(HqEngine &e, Fish &f, unsigned slot, float dt, uint32_t elapsed) {
    if (!f.arrived) {
        f.x += f.vx * dt;
        const float scale=fishBodyScale(f);
        const auto &shape=fish_db[f.species];
        const float ceiling=submergedCeiling(e.water,f.x,.5f*shape.width*scale,.5f*shape.height*scale+4);
        if(f.y<ceiling)f.y=ceiling;
        trace(f);
        if (f.x >= 72.f && f.x <= 248.f) arrive(e, f);
        return;
    }
    const uint32_t prevAge = f.age;
    uint32_t growthCredit=elapsed>adultGrowth ? adultGrowth : elapsed;
    f.age += elapsed;
    f.recentFood = clamp(f.recentFood - dt/12.f,0,20);
    // A visitor reevaluates the habitat periodically. Its maximum visit length
    // also guarantees turnover when the water suits every member of a school.
    const bool visitor=e.tank.enabled ? slot>=HQ_TANK_RESIDENTS : (e.region || slot>=2);
    if (!f.leaving && visitor && (f.age >= f.life ||
        (f.age/8000 != prevAge/8000 && random(e,1000) < 3*(101-localResidencyFit(e,f)) / 4))) {
        f.leaving = true;
        f.leaveAt = e.now;
        f.right = f.x > 159.f;
    }
    if (f.leaving && (f.x < -36 || f.x > 356)) { recruit(e,slot); return; }
    const unsigned rarity = fish_db[f.species].rarity;
    const bool crab = f.species == 7;
    float priorVelocity = f.vx;
    const float size=fishBodyScale(f)*(f.species==6 && e.scare ? 2.f : 1.f);
    const float halfWidth=size*fish_db[f.species].width*.5f;
    const float halfHeight=size*fish_db[f.species].height*.5f;
    const auto pose=swimPose(e,f);
    const float margin=halfWidth*pose.cosine+halfHeight*absolute(pose.sine)+3.f;
    const float verticalExtent=halfHeight*pose.cosine+halfWidth*absolute(pose.sine)+4.f;
    const bool firstPatrol = !e.region && slot==0 && !(e.lesson&1);
    if (firstPatrol) {
        if(f.x>=319-margin-3)f.right=false;
        if(f.x<=margin+3)f.right=true;
        f.goalX=f.right?319-margin:margin;
    } else if(!f.leaving && (elapsed>=f.nextTurn || absolute(f.x-f.goalX)<9)) {
        if(f.x<54) f.right=true;
        else if(f.x>266) f.right=false;
        else if(random(e,100)<22+static_cast<unsigned>(f.curiosity*20.f)) f.right=!f.right;
        f.goalX=clamp(f.x+(f.right?1.f:-1.f)*(58+random(e,100)),25,295);
        f.nextTurn=static_cast<uint32_t>((1950+random(e,3600))*(1.4f-.35f*f.activity-.13f*f.nerve));
        f.cruise=.72f+.006f*random(e,101);
        if(crab)f.depth=217.f;
        else{
            const float offset=random(e,76);
            f.depth=e.tank.enabled?tankCruiseDepth(f,(offset-37.5f)*.23f):64.f+f.nerve*46+offset;
        }
    } else if(!f.leaving) f.nextTurn-=elapsed;
    f.kick+=dt*(2.65f+f.activity*.58f);
    if(f.kick>6.28318f)f.kick-=6.28318f;
    float stroke=clamp(wave(f.kick),0,1);
    const float phase = (e.now % 240000) * .001f + slot * 2.17f;
    float x = f.goalX;
    float y = f.depth + wave(phase * (1.f + rarity * .15f)) * (crab ? 1.f : e.region == 3 ? 16.f : 7.f);
    float speed = 23.f + rarity * 5.f + slot;
    auto cruiseDepth=[&](float legacy){return e.tank.enabled?f.depth:legacy;};
    switch (f.species) {
        case 0: // Boolean tetra patrols a shallow strip.
            y = cruiseDepth(71.f+slot*8.f) + 3.f * wave(phase);
            break;
        case 1: // Stack jellyfish pauses horizontally while its depth oscillates.
            speed = wave(phase * .66f) > .56f ? 3.f : 25.f;
            y = f.depth + 16.f * wave(phase * .78f);
            break;
        case 7: // Register hermit crab crawls and stops on the seabed.
            speed = wave(phase * 1.6f) > .37f ? 0.f : 23.f;
            break;
        case 12: // Parrotfish cruises in a shallow arc above the bed.
            y=cruiseDepth(145.f)+16.f*wave(phase*.56f);speed=26.f;break;
        case 13: // The eel undulates slowly near low, sheltered water.
            y=cruiseDepth(161.f)+12.f*wave(phase*.87f);speed=20.f;break;
        case 14: // The tang crosses its peers on diagonal passes.
            y=cruiseDepth(119.f)+27.f*wave(phase*.47f);speed=31.f;break;
        case 15: // The sunfish turns gently through long, near-vertical drifts.
            y=cruiseDepth(123.f)+36.f*wave(phase*.25f);speed=17.f;break;
        case 16: case 24: // Goby and flatfish travel near the bottom.
            y=cruiseDepth(188.f)+6.f*wave(phase*.6f);speed=f.species==16?24.f:17.f;break;
        case 17: y=cruiseDepth(76.f)+10.f*wave(phase*.73f);speed=34.f;break;
        case 18: y=cruiseDepth(124.f)+8.f*wave(phase*.51f);speed=23.f;break;
        case 19: speed=18.f+17.f*stroke; y=f.depth+9.f*wave(phase*.88f);break;
        case 20: y=cruiseDepth(181.f)+8.f*wave(phase*.42f);speed=20.f;break;
        case 21: y=cruiseDepth(164.f)+13.f*wave(phase*.48f);speed=14.f;break;
        case 22: speed=21.f;y=f.depth+9.f*wave(phase*.57f);break;
        case 23: speed=32.f;y=cruiseDepth(132.f)+18.f*wave(phase*.48f);break;
        case 25: speed=22.f;y=f.depth+6.f*wave(phase*.68f);break;
        case 26: speed=28.f;y=cruiseDepth(146.f)+12.f*wave(phase*.37f);break;
        case 27: speed=18.f;y=f.depth+16.f*wave(phase*.32f);break;
        case 9: // Origami ray crosses the void in broad, shallow arcs.
            speed = 37.f;
            y = f.depth + 22.f * wave(phase * .41f);
            break;
    }
    if(e.tank.enabled && !crab){
        const float surfaceShift=e.water.surface(f.x)-Water::airDepth;
        y+=surfaceShift*(1-preferredDepth[f.species]*.01f);
    }
    if(f.species==11 && f.age<800) speed=2;
    f.state = HQ_IDLE;
    Food *target = f.pellet && !f.leaving ? &e.food[f.pellet-1] : nullptr;
    const Point mouth = fishMouth(e, f, slot);
    if (target) {
        f.state = HQ_FORAGE;
        // Aim the mouth at the sinking pellet. At an edge, approach from the side with room.
        float reach = absolute(mouth.x - f.x);
        if (target->x < margin + reach) f.facingRight = false;
        else if (target->x > 319.f - margin - reach) f.facingRight = true;
        else if (absolute(target->x - f.x) > reach + 3.f) f.facingRight = target->x > f.x;
        const Point nose = fishMouth(e, f, slot);
        x = target->x - (nose.x - f.x);
        y = crab ? clamp(target->y - (nose.y-f.y),202.f,221.f) : target->y - (nose.y - f.y);
        speed = crab ? 50.f : 92.f;
    } else if (e.shell && !crab) {
        f.state = HQ_INTERACT;
        x = 160 + 36 * wave(phase * 1.55f);
        y = 150 + 20 * wave(phase * 1.55f + 1.57f);
        speed = 63;
    }
    const bool grazing=grazingSteering(e,f,slot,x,y,speed);
    const bool sheltering=environmentSteering(e,f,x,y,speed);
    if(!grazing && !sheltering)socialSteering(e,f,x,y,speed,dt);
    if(e.tank.enabled && !crab && f.state==HQ_IDLE && !grazing && !sheltering && !f.interaction){
        if(scanningRelic(e,f)){x=247;y=182;speed=35;}
        else if(relicActive(e,InvertedKelp) && preferredDepth[f.species]<40 &&
                (e.now+f.id*1190)%16000<5600){
            x=179+wave(phase)*36;y=e.water.surface(x)+25+wave(phase*1.9f)*10;speed=37;
        }
    }
    if (startled(e,f)) {
        f.state = HQ_SCARED;
        if(e.tank.enabled && relicActive(e,FiberCoral) && fish_db[f.species].width<=24 && f.nerve<.62f){
            x=87+(slot%3)*7;y=201-slot%3*5;
        }else{x=slot%2?307.f:13.f;y=139.f+slot*10;}
        speed=112.f;
    } else if ((e.sleep && !target) || ((e.lesson&3)==3 && !target && !e.shell &&
               (e.tank.enabled?tankPrefersRest(e,f):e.night))) {
        f.state = HQ_SLEEP;
        y = crab ? 220.f : 174.f + slot * 4;
        speed = 6.f + slot;
    }
    if (f.leaving) { f.state = HQ_DEPARTING; x = f.right ? 390 : -70; speed = 53; }
    speed *= f.activity;
    if(e.tank.enabled && f.state==HQ_IDLE && !f.interaction && !f.leaving)
        speed*=e.tank.scheduleTempo;
    if(f.state==HQ_IDLE && !f.leaving) speed*=(e.region==1 ? .84f : 1.f)*f.cruise*(.77f+.82f*stroke*stroke);
    float steerX = 0, steerY = 0;
    for (unsigned j = 0; j < e.count; ++j) {
        if (j == slot || !e.fish[j].id) continue;
        const Fish &other = e.fish[j];
        float dx = f.x - other.x, dy = f.y - other.y;
        float closing=(other.vx-f.vx)*(dx>=0 ? 1 : -1);
        float ahead=clamp(absolute(dx)-clamp(closing,0,160)*.34f,0,320);
        const float otherSize=fishBodyScale(other)*(other.species==6 && e.scare ? 2.f : 1.f);
        const float clearance=22.f+halfWidth+.5f*otherSize*fish_db[other.species].width;
        const float laneHeight=clamp(6.f+halfHeight+.5f*otherSize*fish_db[other.species].height,24.f,58.f);
        if (ahead<clearance && absolute(dy)<laneHeight) {
            float weight=(1-ahead/clearance)*(1-absolute(dy)/laneHeight);
            if(e.tank.enabled && fishViewLayer(f)!=fishViewLayer(other))weight*=.25f;
            steerY += (dy > 0 || (dy == 0 && slot > j) ? 48 : -48) * weight;
            steerX += dx * weight;
            if (crab && other.species==7) {
                // Bottom dwellers can pass in staggered depth lanes or yield horizontally.
                steerX += (dx>0 || (dx==0 && slot>j) ? 62.f : -62.f)*weight;
                if(absolute(dx)<10.f && absolute(dy)<8.f)
                    steerY += (dy>0 || (dy==0 && slot>j) ? 24.f : -24.f)*weight;
            }
        } else if (f.species == other.species && absolute(dx) < 92 && absolute(dy) < 55) {
            steerX += (other.vx - f.vx) * .19f * f.social;
            steerY -= dy * .25f * f.social;
        }
    }
    const bool foraging = f.state == HQ_FORAGE;
    const float yield = foraging ? .77f : 1.f;
    const float vx = (f.leaving ? 0.f : steerX * yield) + clamp((x - f.x) * (foraging ? 3.3f : 1.3f), -speed, speed);
    const float lead = foraging && !crab && target->y<216.f ? foodSinkSpeed(target->kind) : 0.f;
    const float vy = steerY * yield + clamp(e.water.slope,-.30f,.30f) * vx + clamp((y - f.y) * (foraging ? 3.3f : 1.4f) + lead, -speed, speed);
    f.vx += (vx - f.vx) * (dt * 3.7f);
    if(!foraging && !grazing && absolute(f.vx)>5.f) f.facingRight=f.vx>0;
    f.vy += (vy - f.vy) * (dt * 2.9f);
    if (f.state==HQ_IDLE && f.species==0 && !(e.lesson&1) && priorVelocity*f.vx<=0 && (f.x<margin+9 || f.x>310-margin)) {
        e.lesson|=1; snapshot(e,f,3);
    }
    if (f.state==HQ_IDLE && f.species==1 && !(e.lesson&2) && absolute(f.vx)<9.f && wave(phase*.66f)>.56f) {
        e.lesson|=2; snapshot(e,f,3);
    }
    f.x += (f.vx+.52f*e.water.currentX(f.x,f.y))*dt;
    if(!f.leaving)f.x=clamp(f.x,margin,319-margin);
    const float ceiling=submergedCeiling(e.water,f.x,margin,clamp(verticalExtent,12.f,46.f));
    const bool lowCruiser=e.tank.enabled && preferredDepth[f.species]>=87;
    const float floor=crab?225.f:(foraging || grazing || sheltering || f.interaction==3 || lowCruiser)?217.f:199.f;
    f.y=clamp(f.y+(f.vy+.42f*e.water.currentY(f.x,f.y))*dt,ceiling,clamp(floor,0.f,239.f-verticalExtent));
    grazeBite(e,f,slot);
    const Point bite = fishMouth(e, f, slot);
    const float dx = target ? target->x - bite.x : 0;
    const float dy = target ? target->y - bite.y : 0;
    const float mouthRadius=4.5f*fishScale(f);
    const bool ate=target && foraging && dx * dx + dy * dy < mouthRadius*mouthRadius;
    if (ate) {
        const bool favorite=target->kind==favoriteFood(f.species);
        const bool second=target->kind==secondaryFood(f.species,f.id);
        growthCredit+=favorite?42000:second?38500:35000;
        nourish(e,f,slot,24,favorite?7:second?4:2);
        f.biteUntil = e.now + 310;
        target->live = false;
        const float value=1.f/(1.f+f.recentFood*.5f);
        if(!e.tank.enabled){
            e.sampleCredit += value;
            unsigned gained=static_cast<unsigned>(e.sampleCredit);
            e.samples+=gained;e.sampleCredit-=gained;
        }
        f.recentFood=clamp(f.recentFood+1,0,20);
        e.dirty = true;
        auto &meals=e.meals[f.species];
        if (meals < 65535) ++meals;
        if (meals==1 || meals==10 || meals==50) snapshot(e,f,meals==1?5:meals==10?6:7);
        progress(e, f, (e.tank.enabled?1.8f:3.f)*value);
    }
    if(f.id && f.growth<adultGrowth){
        unsigned bonus=has(e,10)?30:0;
        growthCredit+=growthCredit*bonus/100u;
        f.growth+=growthCredit;
        if(f.growth>=adultGrowth){f.growth=adultGrowth;e.urgent=true;}
        e.individuals[e.region][slot].growth=f.growth;
        if(e.now-e.lastSave>=minute)e.urgent=true;
        e.dirty=true;
    }
    bool first = true;
    for (unsigned j = 0; j < slot; ++j) if (e.fish[j].arrived && e.fish[j].species == f.species) first = false;
    if (first) {
        float bonus=1.f;
        if(e.tank.enabled)bonus=.6f*(1.f+tankObservationBoost(tankComfort(e,f)));
        progress(e, f, elapsed / 60000.f * (has(e, 0) ? 2.f : 1.f)*bonus);
    }
    if(ate && e.tank.enabled)tankFed(e,slot);
    f.sync = e.dex[f.species];
    trace(f);
}
}

void hq::tankElapsedAppetite(HqEngine &e,uint32_t elapsed){digest(e,elapsed);}

bool hq::applyTankSchool(HqEngine &e,const uint32_t *ids) {
    Individual selected[HQ_TANK_RESIDENTS], leaving[HQ_TANK_RESIDENTS];
    unsigned vacant=0, withdrawals=0;
    const unsigned capacity=tankCapacity(e.tank.storeTier);
    for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i){
        const uint32_t id=ids[i];
        if(id && i>=tankResidents(e))return false;
        const auto &previous=e.individuals[0][i];
        bool retained=false;
        for(unsigned j=0;j<HQ_TANK_RESIDENTS;++j)if(previous.id==ids[j])retained=true;
        if(previous.id && !retained)leaving[withdrawals++]=previous;
        if(!id)continue;
        for(unsigned j=0;j<i;++j)if(ids[j]==id)return false;
        for(unsigned j=HQ_TANK_RESIDENTS;j<e.count;++j)if(e.fish[j].id==id)return false;
        for(unsigned j=0;j<HQ_TANK_RESIDENTS;++j)
            if(e.individuals[0][j].id==id)selected[i]=e.individuals[0][j];
        if(!selected[i].id)for(unsigned j=0;j<capacity;++j)
            if(e.tank.archive[j].id==id){selected[i]=e.tank.archive[j];++vacant;break;}
        if(!selected[i].id)return false;
    }
    for(unsigned i=0;i<capacity;++i)if(!e.tank.archive[i].id)++vacant;
    if(withdrawals>vacant)return false;
    for(unsigned i=0;i<capacity;++i)for(const auto &entry:selected)
        if(entry.id && e.tank.archive[i].id==entry.id)e.tank.archive[i]={};
    for(unsigned i=0,j=0;i<capacity && j<withdrawals;++i)
        if(!e.tank.archive[i].id)e.tank.archive[i]=leaving[j++];
    for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i){
        if(e.individuals[0][i].id==selected[i].id)continue;
        ++e.tank.archiveRevision;
        e.individuals[0][i]=selected[i];
        e.school[0][i]=selected[i].id?schoolEntry(selected[i].species,selected[i].trait):0;
        if(selected[i].id)spawn(e,e.fish[i],i,true,true);
        else e.fish[i]={};
    }
    return true;
}
void hq::spawnTankExchange(HqEngine &e,unsigned slot,unsigned species){
    const auto x=e.fish[slot].x,y=e.fish[slot].y;
    auto &individual=e.individuals[0][slot];
    individual={e.nextFishId++,0,static_cast<uint8_t>(species),0,0,static_cast<uint8_t>(random(e,16))};
    e.school[0][slot]=schoolEntry(species,individual.trait);
    spawn(e,e.fish[slot],slot,true,true);
    auto &fish=e.fish[slot];
    fish.x=x;fish.y=y;
    for(auto &point:fish.path)point={x,y};
    if(!fish.arrived)arrive(e,fish);
    updateFishZone(e,fish);
}

void hq::nourish(HqEngine &e,Fish &f,unsigned slot,unsigned fullness,unsigned confidence){
    f.satiety=static_cast<uint8_t>(clamp(f.satiety+fullness,0,100));
    f.trust=static_cast<uint8_t>(clamp(f.trust+confidence,0,100));
    auto &self=e.individuals[e.region][slot];
    self.satiety=f.satiety;self.trust=f.trust;
    if(f.marked)for(auto &p:e.pointers)if(p.id==f.id){p.satiety=f.satiety;p.trust=f.trust;}
    e.dirty=true;
}
size_t hq_engine_bytes() { return sizeof(HqEngine); }
size_t hq_engine_alignment() { return alignof(HqEngine); }
HqEngine *hq_init(void *storage, size_t bytes, uint32_t seed) {
    if (!storage || bytes < sizeof(HqEngine) || reinterpret_cast<uintptr_t>(storage) % alignof(HqEngine)) return nullptr;
    auto *e = new (storage) HqEngine{};
    e->rng = seed ? seed : 1;
    e->nextFishId = 1;
    e->regionPass = 1;
    e->foodStock[0]=static_cast<uint8_t>(initialRations());
    for(auto &zone:e->grass)for(auto &clump:zone)clump=55;
    e->settings = {1380, 420, 1, 1, 1, 0};
    return e;
}
void hq_tick(HqEngine *engine, uint32_t now) {
    auto &e = *engine;
    const uint32_t runtime=e.started?now-e.now:0;
    const uint32_t elapsed=e.started?runtime:16;
    tickRations(e,runtime);
    e.now = now;
    if (!e.started) {
        e.started = true;
        // The host can provide wall time before its first monotonic frame timestamp.
        if (e.synced) e.utcTick = now;
        e.lastTouch = e.lastSample = e.lastSave = now;
        e.lastFeederCheck = now;
        e.nextWhisper = now + 30000;
        e.water.inject(152, 6);
        e.nextRecruit = now;
        if(e.tank.enabled)initAmbientTank(e);
        fill(e, true);
    }
    if (e.synced && now - e.utcTick >= 86400000u) { e.utcBase = utc(e); e.utcTick = now; }
    const int local = localMinutes(e);
    if(e.tank.enabled)trackTankDay(e,local);
    const auto &s = e.settings;
    e.night = e.synced && !e.utcOnly && s.night_enabled && s.night_start != s.night_end &&
       (s.night_start < s.night_end ? local >= s.night_start && local < s.night_end :
                                    local >= s.night_start || local < s.night_end);
    if(e.night && e.tank.enabled)recordTankAchievement(e,NightStory);
    e.sleep = s.auto_sleep && now - e.lastTouch >= 120 * minute;
    e.scare &= now - e.scareTime < 2400;
    if (!e.scare) e.scareSources = 0;
    e.pulse &= now - e.pulseTime < 2200;
    // Split a late tick at the message expiry so the shell can settle during a pause.
    const uint32_t speechAge=now-e.speechTime;
    const uint32_t lifetime=e.speech[0] && has(e,8) ? 30000u : 15000u;
    const uint32_t afterExpiry=speechAge>lifetime ? speechAge-lifetime : 0;
    const uint32_t down=e.shell ? (afterExpiry<runtime?afterExpiry:runtime) : runtime;
    const uint32_t up=runtime-down;
    const unsigned lifted=up>=shellTravelTime-e.shellTravelMs ? shellTravelTime : e.shellTravelMs+up;
    e.shellTravelMs=static_cast<uint16_t>(down>=lifted ? 0 : lifted-down);
    e.shell &= speechAge<lifetime;
    if(e.tank.enabled)tickTankEconomy(e,runtime);
    else if (now - e.lastSample >= minute) {
        const auto gained = (now - e.lastSample) / (minute);
        e.samples += gained * (1 + has(e,3));
        e.lastSample += gained * minute;
        e.dirty = true;
    }
    if (e.count && (!e.tank.enabled || (tankHas(e,FishSpeech) && !e.tank.mute)) &&
        static_cast<int32_t>(now - e.nextWhisper) >= 0) {
        unsigned slot = random(e, e.count);
        for (unsigned i = 0; i < e.count; ++i)
            if (e.fish[i].id && (!e.fish[slot].id ||
                (fish_db[e.fish[i].species].rarity >= 2 && random(e, 3) == 0))) slot = i;
        const auto &f = e.fish[slot];
        e.nextWhisper = now + 1000;
        if(f.id){
            const unsigned phrase=e.tank.enabled?chooseTankWhisper(e,f,local,random(e,0xffffffffu)):random(e,30);
            e.whisper = {now, static_cast<uint8_t>(phrase),
                         static_cast<int>(clamp(f.x - 33, 20, 177)),
                         static_cast<int>(clamp(f.y - 18, 105, 185)), true};
            const unsigned nightPause=e.tank.enabled?unsigned(e.tank.nightQuiet*56000):0;
            e.nextWhisper = now + (fish_db[f.species].rarity >= 2 ? 48000 : 78000) + random(e, 14000)+nightPause;
        }
    }
    e.whisper.active &= now - e.whisper.born < (e.tank.enabled?tankWhisperMs:legacyWhisperMs);
    const float dt = clamp(elapsed * .001f, 0, .11f);
    if(e.tank.enabled){updateAmbientTank(e,dt);trackTankPower(e);}
    e.water.step(now,habitats[e.region]);
    for (unsigned i=0;i<12;i++) {
        Food &food=e.food[i];
        if (!food.live) continue;
        const bool submerged=food.y>=e.water.surface(food.x);
        float sinking=foodSinkSpeed(food.kind);
        if(submerged && food.y<217.f){
            sinking+=e.water.currentY(food.x,food.y);
            food.x=clamp(food.x+(e.foodDrift[i]+e.water.currentX(food.x,food.y)-e.water.target*foodSinkSpeed(food.kind)*.65f)*dt,10.f,309.f);
            e.foodDrift[i]*=1.f-.38f*dt;
        }
        food.y=clamp(food.y+dt*sinking,submerged?e.water.surface(food.x):0.f,217.f);
        if(food.y>=217.f){
            unsigned held=e.bottomTime[i]+static_cast<unsigned>(dt*1000.f);
            food.live=held<3800;
            e.bottomTime[i]=static_cast<uint16_t>(held);
        }
    }
    tickFeeder(e);
    digest(e,runtime);
    growGrass(e,runtime);
    if(e.tank.enabled)tickBenthic(e,runtime,dt);
    assignPellets(e);
    for (unsigned i=0;i<e.count;++i) {
        Fish &f=e.fish[i]; if(!f.id)continue;
        swim(e,f,i,dt,elapsed);
        updateFishZone(e,f);
        const float tempo=e.tank.enabled?(f.state==HQ_SLEEP?.57f:e.tank.scheduleTempo):1.f;
        f.tailPhase+=dt*swimBeat(f.species)*(.9f+.75f*swimEffort(f))*tempo;
        if(f.tailPhase>=6.2831853f)f.tailPhase-=6.2831853f;
    }
    if (e.discovered & (1u<<11)) fill(e,false);
    auto emit = [&](float x, float y) {
        for (auto &b : e.bubbles) if (!b.live) {
            b = {x, y, 14.f + random(e, 15), random(e, 628)*.01f, true}; break;
        }
    };
    for (unsigned i=0; i<e.count; ++i) {
        Fish &f = e.fish[i];
        if (!f.arrived || static_cast<int32_t>(now - f.bubbleDue) < 0) continue;
        const Point origin = fishMouth(e, f, i);
        emit(origin.x,origin.y);
        f.bubbleDue = now + 2100 + random(e, 4300);
    }
    if (static_cast<int32_t>(now-e.weedDue)>=0) {
        auto p = weedTip(e,random(e,plants)); emit(p.x,p.y);
        e.weedDue = now + (e.region == 2 ? 520 : 1350) + random(e,750);
        // Coral tips feed the same moving bubble pool seen in all three projections.
        if(e.region==2 && (++e.reefBubbleBeat%4)==0){
            constexpr Point tips[]={{31,172},{81,199},{266,166},{297,195}};
            const Point tip=tips[((e.reefBubbleBeat/4)+3)%4];
            emit(tip.x,tip.y);
        }
    }
    const int flowSetting=environmentShift(e,1);
    const Point normal=bubbleUp(e.water);
    for(auto &b:e.bubbles)if(b.live){
        b.phase+=dt*2.7f;
        const float currentX=e.water.currentX(b.x,b.y),currentY=e.water.currentY(b.x,b.y);
        const float rise=b.speed+clamp(.10f*(currentX*normal.x+currentY*normal.y),-1.5f,1.5f);
        const float sway=wave(b.phase)*(2.4f+.2f*flowSetting)
            +clamp(.025f*(-normal.y*currentX+normal.x*currentY),-.35f,.35f);
        b.x=clamp(b.x+dt*(normal.x*rise-normal.y*sway),1,318);
        b.y+=dt*(normal.y*rise+normal.x*sway);
        const float boundary=e.water.surface(b.x);
        if(boundary<.5f && b.y<1){b.y=1;continue;}
        if (b.y <= boundary) { b.live=false; e.water.inject(static_cast<int>(b.x),.23f); }
    }
}
int hq_calibrate(HqEngine *e) {
    if (e->lesson != 3 || e->region || !e->started || (e->discovered & (1u<<11))) return 0;
    e->lesson |= 4;
    fill(*e,false);
    const auto &guest=e->fish[e->tank.enabled?HQ_TANK_RESIDENTS:2];
    e->pulse = true; e->pulseTime = e->now; e->pulseX=guest.right?0:319; e->pulseY=guest.y;
    e->water.inject(guest.right ? 0 : 319,7);
    e->dirty = e->urgent = true;
    return 1;
}
void hq_status(const HqEngine *engine, HqStatus *out) {
    const auto &e = *engine;
    *out = {};
    out->samples = e.samples; out->tech = e.tech; out->discovery = e.discovered;
    out->region = e.region; out->sleep = e.sleep; out->night = e.night;
    out->beacons[0] = e.beacons[0]; out->beacons[1] = e.beacons[1];
    for (unsigned i = 0; i < e.count; ++i) {
        const auto &f = e.fish[i];
        if(!f.id)continue;
        out->fish[out->count++] = {f.species, fish_db[f.species].rarity, static_cast<uint8_t>(e.dex[f.species]),
                        static_cast<uint8_t>(displayed(e, f, i)), f.state, static_cast<uint8_t>(!f.arrived)};
    }
    for (unsigned i = 0; i < HQ_SPECIES; ++i) out->sync[i] = static_cast<uint8_t>(e.dex[i]);
    out->settings = e.settings; out->event_count = e.eventCount; out->reserved = e.lesson;
    out->sensor_support = HQ_SENSOR_MASK; out->sensor_disabled = e.sensorDisabled;
}
int hq_event(const HqEngine *e, unsigned index, HqEvent *event) {
    if (index >= e->eventCount) return 0;
    *event = e->events[(e->eventHead + HQ_EVENTS - 1 - index) % HQ_EVENTS];
    return 1;
}
unsigned hq_capacity(const HqEngine *e) {
    if(e->tank.enabled)return HQ_TANK_RESIDENTS+((e->discovered&(1u<<11)) ? hq::tankGuests(*e) : !!(e->lesson&4));
    constexpr unsigned sizes[] = {7,6,8,6};
    if (!(e->discovered & (1u<<11))) return e->lesson & 4 ? 3u : 2u;
    return sizes[e->region]+has(*e,1)+has(*e,2);
}
unsigned hq_invite_region(const HqEngine *e) {
    for(unsigned region=0;region<4;region++) if(e->pendingInviteMask==(1u<<region)) return region;
    return 4;
}
unsigned hq_invite_stage(const HqEngine *e) {
    return !e->pendingInviteMask ? 0 : e->inviteSlot ? 2 : 1;
}
int hq_invite_request(HqEngine *engine, uint32_t token) {
    auto &e=*engine;
    if (token && token==e.lastInviteToken) return 1;
    if (!e.started || !(e.discovered & (1u<<11)) || e.samples<4 || e.pendingInviteMask) return 0;
    e.samples-=4;
    e.pendingInviteMask=static_cast<uint8_t>(1u<<e.region);
    if (token) e.lastInviteToken=token;
    if (e.count < hq_capacity(&e)) recruit(e,e.count++);
    e.pulse=true; e.pulseTime=e.now; e.pulseX=160; e.pulseY=60;
    e.dirty=e.urgent=true;
    return 1;
}
int hq_pointer(HqEngine *e,unsigned action,uint32_t id) {
    if(!e || !id || !e->started || action>2)return 0;
    unsigned index=0;
    while(index<HQ_POINTERS && e->pointers[index].id!=id)++index;
    if(action==0){
        if(index<HQ_POINTERS)return 1;
        unsigned capacity=has(*e,9)?HQ_POINTERS:3;
        index=0;while(index<capacity && e->pointers[index].id)++index;
        if(index==capacity)return 0;
        unsigned slot=0;while(slot<e->count && e->fish[slot].id!=id)++slot;
        if(slot==e->count)return 0;
        auto &f=e->fish[slot];
        if(!f.arrived || f.leaving || f.growth!=adultGrowth)return 0;
        e->pointers[index]=e->individuals[e->region][slot];f.marked=1;
    }else if(action==1){
        if(index==HQ_POINTERS)return 1;
        if(e->recallIndex==index+1)return 0;
        e->pointers[index]={};
        for(auto &f:e->fish)if(f.id==id)f.marked=0;
    }else{
        if(index==HQ_POINTERS)return 0;
        if(e->recallIndex==index+1)return 1;
        if(e->pendingInviteMask)return 0;
        const unsigned region=fish_db[e->pointers[index].species].region;
        for(const auto &f:e->individuals[region])if(f.id==id)return 0;
        e->recallIndex=index+1;e->pendingInviteMask=1u<<region;
        if(e->region==region && e->count<hq_capacity(e))recruit(*e,e->count++);
    }
    e->urgent=e->dirty=true;return 1;
}
void hq_collection_status(const HqEngine *e, uint32_t *shiny, uint8_t cards[HQ_CARD_BYTES]) {
    if (shiny) *shiny=e->shinySeen;
    if (cards) for(unsigned i=0;i<HQ_CARD_BYTES;++i) cards[i]=e->cardSeen[i];
}
void hq_identity_status(const HqEngine *e,uint8_t out[HQ_IDENTITY_BYTES]) {
    for(unsigned i=0;i<HQ_IDENTITY_BYTES;i++)out[i]=0;
    out[0]=static_cast<uint8_t>(e->shinySeen);out[1]=e->shinySeen>>8;
    out[2]=e->recallIndex;out[3]=has(*e,9)?HQ_POINTERS:3;
    auto emit=[](uint8_t *record,const Individual &f,unsigned flags){
        for(unsigned b=0;b<4;b++)record[b]=static_cast<uint8_t>(f.id>>(8*b));
        record[4]=f.species;record[5]=static_cast<uint8_t>(f.growth/(adultGrowth/100));
        record[6]=f.variant;record[7]=flags|(f.growth>=adultGrowth?1:0)|(f.shiny?2:0);
    };
    for(unsigned i=0;i<e->count;i++){
        const Fish &f=e->fish[i];
        if(!f.id)continue;
        emit(out+4+i*8,e->individuals[e->region][i],8+(f.marked?4:0)+(f.leaving?16:0));
    }
    for(unsigned i=0;i<HQ_POINTERS;i++){
        const Individual &p=e->pointers[i];if(!p.id)continue;
        const unsigned region=fish_db[p.species].region;
        unsigned flags=4;
        for(unsigned j=0;j<HQ_FISH;j++)if(e->individuals[region][j].id==p.id){
            flags|=8;
            if(region==e->region && j<e->count && e->fish[j].leaving)flags|=16;
        }
        emit(out+4+HQ_FISH*8+i*8,p,flags);
    }
}
int hq_invite(HqEngine *e) { return hq_invite_request(e,0); }
void hq_care_status(const HqEngine *e,uint8_t out[HQ_CARE_BYTES]){
    for(unsigned i=0;i<HQ_CARE_BYTES;i++)out[i]=0;
    for(unsigned i=0;i<12;i++)out[114+i]=e->cardSeen[i];
    for(unsigned r=0;r<4;r++)out[126+r]=static_cast<uint8_t>(grassLevel(*e,r));
    hq_market_status(e,out);
    for(unsigned i=0;i<e->count;i++){
        const Fish &f=e->fish[i];unsigned at=8+3*i;
        out[at]=f.satiety;out[at+1]=f.trust;out[at+2]=f.interaction;
        for(unsigned b=0;b<4;b++)out[74+4*i+b]=static_cast<uint8_t>(f.partnerId>>(8*b));
    }
    for(unsigned i=0;i<HQ_POINTERS;i++){
        const auto &p=e->pointers[i];if(!p.id)continue;
        unsigned at=38+3*i;out[at]=p.satiety;out[at+1]=p.trust;
        for(unsigned j=0;j<e->count;j++)if(p.id==e->fish[j].id){out[at+2]=e->fish[j].interaction;break;}
    }
}
void hq_region(HqEngine *engine, unsigned region) {
    auto &e = *engine;
    if(e.tank.enabled)return;
    if (region>=4 || region==e.region || !hq_region_available(&e,region))return;
    e.count = 0;
    switchLayout(e,region);
    refreshEnvironmentZones(e);
    e.whisper.active = false; e.pulse = false;
    for (auto &b : e.bubbles) b.live = false;
    for (auto &food : e.food) food.live = false;
    e.nextRecruit = e.now;
    if (e.started) fill(e, true);
    e.water.inject(161, 5);
    e.lastTouch = e.now;
    e.dirty = e.urgent = true;
}
unsigned hq::dropCenterFood(HqEngine &e, unsigned count,unsigned kind) {
    if (!count) return 0;
    unsigned dropped = 0;
    for (auto &food : e.food) {
        if (food.live) continue;
        constexpr float drift[] = {-31.f,31.f,-9.f,9.f,-19.f,19.f,-38.f,38.f};
        unsigned i=static_cast<unsigned>(&food-e.food);
        const float launchY=clamp(e.water.surface(160)-dropped*2.f,Water::lidY,Water::floorY);
        food={160.f,launchY,true,static_cast<uint8_t>(kind)};
        e.foodDrift[i]=drift[e.foodSequence++%8]; e.bottomTime[i]=0;
        if (++dropped == count) break;
    }
    if (!dropped) return 0;
    e.water.inject(160, 5);
    return dropped;
}
int hq_feed(HqEngine *engine, int x, unsigned count) {
    if (x<0 || x>=HQ_WIDTH) return 0;
    auto &e=*engine;
    const unsigned kind=e.selectedFood;
    unsigned dropped=dispenseFood(e,kind,count);
    if(!dropped)return 0;
    e.lastTouch = e.now;
    sound(e, HQ_FEED);
    return dropped;
}
static bool reactToStimulus(HqEngine &e, StartleHistory &history, uint8_t source) {
    constexpr uint32_t burstGap=1200, quietReset=5*minute, cooldownStep=minute/2;
    constexpr uint8_t maxRepeats=4;
    const uint32_t quiet=e.now-history.lastSignal;
    const bool fresh=!history.active || quiet>=quietReset;
    history.lastSignal=e.now;
    if(!fresh && quiet<burstGap)return false;

    const uint32_t cooldown=minute+history.repeats*cooldownStep;
    const bool ready=fresh || e.now-history.lastStartle>=cooldown;
    history.active=true;
    if(fresh)history.repeats=0;
    else if(history.repeats<maxRepeats)++history.repeats;
    if(!ready)return false;

    history.lastStartle=e.now;
    e.scare=true;
    e.scareTime=e.now;
    e.scareSources|=source;
    return true;
}
void hq_motion(HqEngine *engine,float ax,float ay){
    // Two-axis simulator and legacy callers provide a horizontal gravity fraction.
    const float s=clamp(ax,-.77f,.77f);
    const float square=1.f-s*s;
    float inv=1.f;
    for(int i=0;i<4;i++)inv*=1.5f-.5f*square*inv*inv;
    hq_motion_3d(engine,ax,ay,1.f/inv);
}
void hq_motion_3d(HqEngine *engine,float ax,float ay,float az) {
    auto &e = *engine;
    if (e.sensorDisabled & HQ_DISABLE_TILT) return;
    if (!(ax>=-16 && ax<=16 && ay>=-16 && ay<=16 && az>=-16 && az<=16))return;
    const float vertical=clamp(absolute(az),.15f,16.f);
    e.water.target=clamp(ax/vertical,-1.19f,1.19f);
    if (e.imuReady) {
        const float x = ax - e.prevX, y = ay - e.prevY;
        const float delta = absolute(x) + absolute(y);
        const float verticalJolt=absolute(az-e.prevZ);
        if (delta > .07f) e.lastTouch = e.now;
        if ((delta > .9f || verticalJolt > .64f) &&
            reactToStimulus(e,e.motionStartle,HQ_DISABLE_TILT)) {
            if(verticalJolt>.64f)e.water.inject(160,7);
        }
        // Accumulate deliberate slow tilts across sensor samples. Tiny alternating
        // movements around the last accepted pose do not continuously excite the water.
        const float dx=ax-e.waveInputX,dy=ay-e.waveInputY;
        if (absolute(dx)+absolute(dy)>.047f) {
            const float gain=has(e,6)?1.3f:1.f;
            const float slosh=clamp(dx*7.4f*gain,-9.5f,9.5f);
            e.water.inject(47,-slosh);
            e.water.inject(272,slosh);
            e.water.inject(160,clamp(dy*8.f*gain,-8.f,8.f));
            e.waveInputX=ax;e.waveInputY=ay;
        }
    }else{e.waveInputX=ax;e.waveInputY=ay;}
    e.prevX = ax; e.prevY = ay; e.prevZ = az; e.imuReady = true;
}
static void observeNoise(HqEngine *engine,uint16_t amplitude,uint16_t transient,bool sampled) {
    auto &e = *engine;
    if (e.sensorDisabled & HQ_DISABLE_NOISE) return;
    const unsigned sample = amplitude > 32767 ? 1023 : amplitude >> 5;
    const unsigned power = sample * sample;
    e.micTotal += power;
    e.micTotal -= e.micPower[e.micIndex];
    e.micPower[e.micIndex] = power;
    e.micIndex = (e.micIndex + 1) % 32;
    unsigned rms = 0;
    for (unsigned bit = 512; bit; bit >>= 1) {
        const unsigned candidate = rms + bit;
        if (candidate * candidate <= e.micTotal / 32) rms = candidate;
    }
    e.micBaseline = (15 * e.micBaseline + rms) / 16;
    if(e.tank.enabled && sample>=32 && sample<145 && sample>2u*e.micBaseline){
        const unsigned between=e.now-e.tank.audioBeatAt;
        if(between>=230){
            auto &beat=e.tank.audioBeatStrength;
            beat=between<=860?(beat<3?beat+1:3):1;
            e.tank.audioBeatAt=e.now;
        }
    }
    const unsigned impulse=transient>>5;
    const bool tank=e.tank.enabled;
    const bool sharp=tank && impulse>=28 && impulse>3u*e.micBaseline;
    const bool loud=(!tank || !sampled) && sample>=(tank?220u:151u) &&
        sample>(tank?4u:3u)*e.micBaseline;
    if(tank?(sharp || loud):rms>38)e.lastTouch=e.now;
    if ((sharp || loud) && reactToStimulus(e,e.soundStartle,HQ_DISABLE_NOISE)) {
        e.water.inject(160, 9);
    } else if (rms > 19 && e.micIndex % 4 == 0) e.water.inject(random(e, HQ_WIDTH), has(e,7) ? 1.f : .5f);
}
void hq_noise(HqEngine *engine,uint16_t amplitude){observeNoise(engine,amplitude,0,false);}
void hq_noise_impulse(HqEngine *engine,uint16_t amplitude,uint16_t transient){
    observeNoise(engine,amplitude,transient,true);
}
void hq_set_clock(HqEngine *e, uint32_t epoch, int minutes) {
    if (minutes < -720 || minutes > 840 || !epoch) return;
    e->utcBase = epoch; e->utcTick = e->now; e->zone = minutes; e->synced = true; e->utcOnly = false;
}
int hq_set_sensor_disabled(HqEngine *e, unsigned mask) {
    if (mask & ~unsigned(HQ_SENSOR_MASK)) return 0;
    const unsigned changed = mask ^ e->sensorDisabled;
    if (!changed) return 1;
    if (changed & HQ_DISABLE_TILT) {
        e->prevX = e->prevY = 0;
        e->imuReady = false;
        e->water.target = 0; // Existing surface waves settle using the normal water solver.
    }
    if (changed & HQ_DISABLE_NOISE) {
        for (auto &sample : e->micPower) sample = 0;
        e->micTotal = e->micBaseline = e->micIndex = 0;
        e->tank.audioBeatStrength=0;
    }
    e->scareSources &= ~mask;
    e->scare = e->scare && e->scareSources;
    e->sensorDisabled = static_cast<uint8_t>(mask);
    e->dirty = e->urgent = true;
    return 1;
}
void hq_set_settings(HqEngine *e, const HqSettings *s) {
    if (s->night_start >= 1440 || s->night_end >= 1440 || s->night_enabled > 1 ||
        s->auto_sleep > 1 || s->volume > 2 || s->form > 3) return;
    if(s->form > (has(*e,2)?3:has(*e,1)?2:1)) return;
    if (!s->volume) e->audio &= 0xffffff00u;
    e->settings = *s;
    e->dirty = e->urgent = true;
}
int hq_upgrade(HqEngine *engine, unsigned node) {
    auto &e = *engine;
    if (node >= sizeof(costs) / sizeof(costs[0]) || has(e, node) || e.samples < costs[node] ||
        (requiresNode[node] && !has(e, requiresNode[node] - 1)) ||
        (requiredArchives[node] && completeArchives(e)<requiredArchives[node])) return 0;
    e.tech |= 1u << node;
    e.samples -= costs[node];
    e.dirty = e.urgent = true;
    sound(e, HQ_EVOLVE);
    if (e.count) { snapshot(e,e.fish[0],4); e.events[(e.eventHead+HQ_EVENTS-1)%HQ_EVENTS].species=node; }
    if (e.started) fill(e, false);
    return 1;
}
int hq_beacon(HqEngine *engine, unsigned slot, unsigned id) {
    auto &e = *engine;
    const unsigned unlocked = has(e, 4) + has(e, 5);
    if (slot >= unlocked || id > 4 || (id && e.beacons[slot ^ 1] == id)) return 0;
    e.beacons[slot] = id;
    e.dirty = e.urgent = true;
    return 1;
}
int hq_shell(HqEngine *engine, const char *message, unsigned bytes) {
    auto &e = *engine;
    if (!message || !bytes || bytes >= sizeof(e.speech)) return 0;
    char candidate[sizeof(e.speech)];
    for (unsigned i = 0; i < bytes; ++i) candidate[i] = message[i];
    candidate[bytes] = 0;
    const char *cursor = candidate;
    while (cursor < candidate + bytes) {
        const char *begin = cursor;
        const uint32_t code = hq::utf8(cursor);
        if (code < 32 || (code >= 127 && code <= 159)) return 0;
        if (code == 0xfffd && !(cursor - begin == 3 &&
            static_cast<uint8_t>(begin[0]) == 0xef && static_cast<uint8_t>(begin[1]) == 0xbf &&
            static_cast<uint8_t>(begin[2]) == 0xbd)) return 0;
    }
    for (unsigned i = 0; i <= bytes; ++i) e.speech[i] = candidate[i];
    e.speechTime = e.lastTouch = e.now; e.shell = true; e.shellState=3;
    e.water.inject(160, 3);
    return 1;
}
uint32_t hq_sound(const HqEngine *e) { return e->settings.volume && (e->audio & 255u) ? e->audio : 0; }
