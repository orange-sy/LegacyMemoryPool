#include "grazing.h"
#include "layout.h"

namespace hq {
unsigned grassLevel(const HqEngine &e,unsigned region) {
    if(region>=4)return 0;
    unsigned total=0;
    for(unsigned mass:e.grass[region])total+=mass;
    return (total+3)/6;
}
float grassHeight(unsigned amount) {
    // Grazed leaves keep 55% of their mature height. Biomass still governs feeding.
    return amount<=55 ? .715f+.285f*(amount/55.f) : 1.f+.30f*((amount-55)/45.f);
}
unsigned grazingWeight(const HqEngine &e,unsigned species,unsigned base) {
    const int preference=grazingPreference(species);
    const int rate=100+(int(grassLevel(e,e.region))-55)*preference/6;
    unsigned weighted=base*static_cast<unsigned>(rate)/100;
    return weighted?weighted:1;
}
void growGrass(HqEngine &e,uint32_t elapsed) {
    // All four waters grow while the probe runs, including waters off screen.
    // Division before addition keeps long monotonic intervals within 32 bits.
    unsigned fertilizerTime=0;
    if(e.tank.enabled && e.tank.fertilizerRemainingMs){
        auto &remaining=e.tank.fertilizerRemainingMs;
        fertilizerTime=elapsed<remaining?elapsed:remaining;
        remaining-=fertilizerTime;
        if(fertilizerTime){
            e.dirty=true;
            if(!remaining)e.urgent=true;
        }
    }
    for(unsigned region=0;region<4;region++){
        const unsigned period=(zoneEquipment(e,region)&(1u<<2))?6000:8000;
        const unsigned extra=region==e.region?fertilizerTime:0;
        const unsigned carry=elapsed%period+e.grassRemainder[region]+extra;
        const unsigned steps=elapsed/period+carry/period;
        e.grassRemainder[region]=static_cast<uint16_t>(carry%period);
        if(!steps)continue;
        for(auto &mass:e.grass[region])if(mass<100){
            unsigned grown=mass+steps;mass=static_cast<uint8_t>(grown>100?100:grown);
            e.dirty=true;
        }
    }
}
namespace {
void stopGrazing(HqEngine &e,Fish &f,unsigned wait) {
    f.interaction=0;f.grassDue=e.now+wait;
}
bool usable(const HqEngine &e,const Fish &f,unsigned plant) {
    if(e.grass[e.region][plant/3]<12)return false;
    const Point tip=weedTip(e,plant);
    if(tip.y>218 || (f.species==7 && tip.y<196.f))return false;
    for(unsigned i=0;i<e.count;i++) {
        const Fish &other=e.fish[i];
        if(other.id!=f.id && other.interaction==4 && other.grassTip/3==plant/3)return false;
    }
    return true;
}
}
bool grazingSteering(HqEngine &e,Fish &f,unsigned slot,float &x,float &y,float &speed) {
    const unsigned pref=grazingPreference(f.species);
    const bool eligible=pref && f.id && f.arrived && !f.leaving && !f.pellet &&
        !e.scare && !e.night && !e.sleep && !e.shell && (e.discovered&(1u<<11)) && f.satiety<67;
    const bool escapingToCover=f.deviceItem==1 && e.scareTime && f.lastShelter==e.scareTime && e.now-e.scareTime<16000;
    const bool approachingProp=f.interaction==3 && f.devicePhase==0 && !escapingToCover;
    if(!eligible || (f.interaction!=0 && f.interaction!=4 && !approachingProp)){
        if(f.interaction==4)stopGrazing(e,f,3600);
        return false;
    }
    if(f.interaction==4){
        if(static_cast<int32_t>(e.now-f.grassUntil)>=0 || !usable(e,f,f.grassTip)){
            stopGrazing(e,f,6500);return false;
        }
    }else{
        if(!f.grassDue){f.grassDue=e.now+8000+(f.id%7)*1500;return false;}
        if(static_cast<int32_t>(e.now-f.grassDue)<0)return false;
        const Point mouth=fishMouth(e,f,slot);
        const float range=60.f+23.f*pref;
        float closest=range*range; unsigned chosen=plants;
        for(unsigned i=0;i<plants;i++) {
            if(!usable(e,f,i))continue;
            const Point tip=weedTip(e,i);float dx=tip.x-mouth.x,dy=tip.y-mouth.y;
            float d=dx*dx+dy*dy;
            if(d<closest){closest=d;chosen=i;}
        }
        if(chosen==plants){f.grassDue=e.now+2400;return false;}
        if(approachingProp){f.deviceItem=255;f.socialRest=f.socialDue=e.now+7500;}
        f.interaction=4;f.grassTip=static_cast<uint8_t>(chosen);f.grassUntil=e.now+7000;
    }
    const Point tip=weedTip(e,f.grassTip);
    if(absolute(tip.x-f.x)>12.f)f.facingRight=tip.x>f.x;
    const Point mouth=fishMouth(e,f,slot);
    x=tip.x-(mouth.x-f.x);y=tip.y-(mouth.y-f.y);
    speed=50.f+4.f*pref; f.state=HQ_INTERACT;
    return true;
}
void grazeBite(HqEngine &e,Fish &f,unsigned slot) {
    if(f.interaction!=4)return;
    const Point tip=weedTip(e,f.grassTip),mouth=fishMouth(e,f,slot);
    const float dx=mouth.x-tip.x,dy=mouth.y-tip.y,r=4.5f*fishScale(f);
    if(dx*dx+dy*dy>=r*r)return;
    auto &mass=e.grass[e.region][f.grassTip/3];
    if(mass<12)return;
    mass-=12;
    nourish(e,f,slot,14,0);
    f.biteUntil=e.now+310;
    stopGrazing(e,f,25000+(3-grazingPreference(f.species))*18000);
    e.dirty=e.urgent=true;
}
}
