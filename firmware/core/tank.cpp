#include "tank.h"
#include "tank_decor_db.h"
#include "fish_db.h"
#include "layout.h"
#include "local_environment.h"
#include "character_scene.h"
#include "grazing.h"
#include "benthic.h"

namespace hq {
namespace {
constexpr unsigned any = 255;
constexpr unsigned feedingThreshold = 1;
constexpr unsigned capacityTiers[] = {50,100,200,400};
constexpr unsigned capacityCosts[] = {75,180,380};
constexpr unsigned devicePower[] = {2,2,1,1,1,2,2,1};
constexpr unsigned deviceSlot[] = {0,1,2,0,1,2,3,4};
static_assert(sizeof(tankDecor)/sizeof(*tankDecor)==HQ_TANK_DECORS,"Tank decor catalog size");

void changed(HqEngine &e) { e.dirty=e.urgent=true; }
unsigned archiveIndex(const HqEngine &e,uint32_t id) {
    if(id) for(unsigned i=0;i<tankCapacity(e.tank.storeTier);++i) if(e.tank.archive[i].id==id)return i;
    return HQ_TANK_STORE;
}
unsigned emptyArchive(const HqEngine &e) {
    for(unsigned i=0;i<tankCapacity(e.tank.storeTier);++i)if(!e.tank.archive[i].id)return i;
    return HQ_TANK_STORE;
}
uint32_t decodeId(const uint8_t *p) {
    return p[0]|(uint32_t(p[1])<<8)|(uint32_t(p[2])<<16)|(uint32_t(p[3])<<24);
}
void encodeId(uint8_t *p,uint32_t id) { for(unsigned i=0;i<4;++i)p[i]=id>>(8*i); }
void encodeCount(uint8_t *p,unsigned n){p[0]=n;p[1]=n>>8;}
void emitFish(uint8_t *to,const Individual &fish,unsigned flags) {
    if(!fish.id)return;
    encodeId(to,fish.id);to[4]=fish.species;to[5]=fish.variant|(fish.shiny<<2);
    to[6]=fish.growth/(adultGrowth/100);to[7]=fish.satiety;to[8]=fish.trust;
    to[9]=tankTrait(fish);to[10]=flags|(fish.favorite?8:0);tankTemperament(fish,to+11);
}
uint32_t addReleaseIdentity(uint32_t hash,uint32_t id) {
    for(unsigned i=0;i<4;++i)hash=(hash^((id>>(i*8))&255))*16777619u;
    return hash;
}
unsigned powerLimit(const HqEngine &e) { return tankHas(e,ExtraPower)?10:6; }
unsigned slotLimit(const HqEngine &e) { return tankHas(e,ExtraSlot)?5:4; }
unsigned powerUsage(unsigned running,const uint8_t *layout) {
    unsigned total=0;
    for(unsigned i=0;i<HQ_SHOP_ITEMS;++i)if(running&(1u<<i)){
        const unsigned movable=i==0?0:i==1?1:i==3?2:6;
        const int rating=int(devicePower[i])+(movable<3 ? int(layout[movable]>>3)-1 : 0);
        total+=rating>0?rating:1;
    }
    return total;
}
bool loadout(const HqEngine &e,unsigned installed,unsigned running,const uint8_t *layout) {
    if((installed&~e.shopOwned) || (running&~installed) || powerUsage(running,layout)>powerLimit(e))return false;
    unsigned slots=0;
    for(unsigned i=0;i<HQ_SHOP_ITEMS;++i)if(installed&(1u<<i)){
        const unsigned slot=deviceSlot[i];
        if(slot>=slotLimit(e) || (slots&(1u<<slot)))return false;
        slots|=1u<<slot;
    }
    return true;
}
bool decorAvailable(const HqEngine &e,unsigned position,unsigned item) {
    return tankDecorFits(position,item) &&
           (e.tank.decorOwned&(1u<<item));
}
bool eligible(const HqEngine &e,unsigned slot) {
    return slot>=HQ_TANK_RESIDENTS && slot<e.count && slot<HQ_TANK_FISH &&
           e.fish[slot].arrived && !e.fish[slot].leaving &&
           e.tank.fed[slot-HQ_TANK_RESIDENTS]>=feedingThreshold &&
           e.tank.fed[slot-HQ_TANK_RESIDENTS]!=255;
}
bool matches(const HqEngine &e,const Individual &fish) {
    const auto &t=e.tank;
    return (t.ruleSpecies==any || t.ruleSpecies==fish.species) &&
           fish_db[fish.species].rarity>=t.ruleRarity && (!t.ruleShiny || fish.shiny) &&
           (t.ruleTrait==any || t.ruleTrait==tankTrait(fish));
}
void markMatchingGuests(HqEngine &e){
    if(tankHas(e,AutoCatalog) && e.tank.ruleEnabled)
        for(unsigned i=HQ_TANK_RESIDENTS;i<e.count;++i)
            if(eligible(e,i) && matches(e,e.individuals[0][i]))tankMark(e,i);
}
void depart(HqEngine &e,unsigned slot){
    auto &f=e.fish[slot];
    e.tank.fed[slot-HQ_TANK_RESIDENTS]=255;
    f.leaving=true;f.leaveAt=e.now;f.right=f.x>159.f;
}
float decorInfluence(unsigned position,float x,float y) {
    if(!position)return 1.f;
    const float center=position==1?83.f:228.f;
    return clamp(1.f-absolute(x-center)/118.f,0,1)*clamp((y-72.f)/126.f,0,1);
}
}

void recordTankAchievement(HqEngine &e,unsigned bit) {
    if(!e.tank.enabled || bit>ConchWakeStory || e.tank.achievementFlags&(1u<<bit))return;
    e.tank.achievementFlags|=1u<<bit;
    e.dirty=e.urgent=true;
}
void trackTankPower(HqEngine &e) {
    if(!(e.tank.achievementFlags&(1u<<FullPowerAchievement)) &&
       __builtin_popcount(e.shopActive)==5 && slotLimit(e)==5 &&
       powerUsage(e.shopActive,e.layouts[0]+2)==10)
        recordTankAchievement(e,FullPowerAchievement);
}

bool tankDecorFits(unsigned position,unsigned item) {
    return item<HQ_TANK_DECORS && position<HQ_TANK_POSITIONS && tankDecor[item].position==position;
}
unsigned tankSuiteWeight(const HqEngine &e,unsigned origin) {
    if(!e.tank.enabled || origin>=4)return 100;
    unsigned matching=0;
    for(auto item:e.tank.decor)if(tankDecor[item].origin==static_cast<int>(origin))++matching;
    return tankSuiteWeights[matching];
}
bool tankHas(const HqEngine &e,unsigned node) { return (e.tank.research&(1u<<node))!=0; }
unsigned tankCapacity(unsigned tier) { return tier<4?capacityTiers[tier]:0; }
void enableTank(HqEngine &e) {
    if(e.started || e.tank.enabled)return;
    e.tank.enabled=true;
    e.foodStock[0]=tankStartingRations;
    e.tank.ruleSpecies=e.tank.ruleTrait=any;
    e.tank.ballDepth=1;
    for(unsigned i=0;i<benthicCount;++i)e.tank.benthic[i].remaining=benthicInterval(i);
    e.tank.archiveRevision=e.rng;
    e.tank.decor[0]=0;e.tank.decor[1]=3;e.tank.decor[2]=6;
    e.tank.decorOwned=(1<<0)|(1<<3)|(1<<6);e.regionPass=15;
}
unsigned tankResidents(const HqEngine &e){return 3+growthHas(e,ResidentFour)+growthHas(e,ResidentFive);}
unsigned tankGuests(const HqEngine &e){return 1+growthHas(e,VisitorTwo)+growthHas(e,VisitorThree);}
static unsigned adjustedIncome(const HqEngine &e,unsigned rate,unsigned count){
    constexpr unsigned multiplier[]={100,100,100,100,90,82};
    rate=rate*multiplier[count]/100;
    if(has(e,3))rate=rate*110/100;
    return rate;
}
unsigned tankIncomeRate(const HqEngine &e){
    unsigned rate=0,count=0;
    for(unsigned i=0;i<tankResidents(e);++i){
        const auto &f=e.fish[i];
        if(f.id && f.arrived && !f.leaving){rate+=rarityRates[fish_db[f.species].rarity];++count;}
    }
    return adjustedIncome(e,rate,count);
}
void tankCheckpoint(HqEngine &e,uint32_t epoch){
    if(e.tank.enabled && epoch>=firstWallEpoch && epoch>e.tank.offlineAt)e.tank.offlineAt=epoch;
}
unsigned tankCollectOffline(HqEngine &e,uint32_t epoch){
    const auto prior=e.tank.offlineAt;
    if(!e.tank.enabled || epoch<firstWallEpoch || epoch<=prior)return 0;
    tankCheckpoint(e,epoch);
    if(!prior)return 0;

    // Even without the sampling research, fish digest while the app is closed.
    const uint32_t seconds=epoch-prior;
    const uint32_t appetiteSeconds=tankAppetitePeriodMs/1000u;
    const uint32_t fullAppetite=100u*appetiteSeconds;
    const uint32_t hungerSeconds=seconds>fullAppetite?fullAppetite+seconds%appetiteSeconds:seconds;
    tankElapsedAppetite(e,hungerSeconds*1000u);
    if(!e.tank.offlineTier)return 0;

    // The restored roster also works before the first simulation frame.
    unsigned rate=0,count=0;
    for(unsigned i=0;i<tankResidents(e);++i){
        const auto &fish=e.individuals[0][i];
        if(fish.id){rate+=rarityRates[fish_db[fish.species].rarity];++count;}
    }
    const auto &research=offlineResearch[e.tank.offlineTier-1];
    const uint32_t maximum=research.hours*3600u;
    const uint32_t elapsed=seconds>maximum?maximum:seconds;
    unsigned earned=elapsed*adjustedIncome(e,rate,count)*research.percent/600000u;
    if(earned>research.cap)earned=research.cap;
    if(earned>UINT32_MAX-e.samples)earned=UINT32_MAX-e.samples;
    e.samples+=earned;
    return earned;
}
void tickTankEconomy(HqEngine &e,uint32_t runtime){
    auto &t=e.tank;
    if(!(t.achievementFlags&(1u<<NewHabitatStory))){
        for(unsigned origin=1;origin<4;++origin)if(tankSuiteWeight(e,origin)>100){
            recordTankAchievement(e,NewHabitatStory);
            break;
        }
    }
    const unsigned rate=tankIncomeRate(e);
    if(rate && runtime){
        t.incomeRemainder+=(runtime>10000?10000:runtime)*rate;
        const unsigned income=t.incomeRemainder/incomeUnit;
        if(income){
            e.samples+=income;t.incomeRemainder%=incomeUnit;e.dirty=true;
        }
    }
    constexpr unsigned milestones[]={8,12,16,20,24,28};
    constexpr unsigned awards[]={1,1,2,2,3,4};
    const unsigned discovered=__builtin_popcount(e.discovered);
    while(t.shardMilestones<6 && discovered>=milestones[t.shardMilestones]){
        t.shards+=awards[t.shardMilestones++];
        changed(e);
    }
}
void tankProgress(const HqEngine &e,uint8_t *out){
    const auto &t=e.tank;
    out[0]=t.growthTech;out[1]=tankResidents(e);out[2]=tankGuests(e);out[3]=t.shards;
    out[4]=t.relicOwned;out[5]=t.relicActive;out[6]=t.filter;
    out[7]=__builtin_popcount(e.discovered);
    encodeCount(out+8,tankIncomeRate(e));encodeId(out+10,t.exchangeId);
    out[14]=t.shardMilestones;
    for(unsigned i=0;i<8;++i){out[15+i]=relicGates[i];encodeCount(out+23+2*i,relicPrices[i]);}
    for(unsigned i=0;i<6;++i){out[39+i]=growthGates[i];encodeCount(out+45+2*i,growthPrices[i]);}
    for(unsigned i=0;i<4;++i)out[57+i]=rarityRates[i];
    out[61]=t.speechOwned;out[62]=t.speechActive;
    for(unsigned i=0;i<speechPackCount;++i){
        out[63+i]=speechPackGates[i];
        encodeCount(out+67+2*i,speechPackPrices[i]);
    }
    out[75]=t.scheduleTempo*100+.5f;
    out[76]=t.nightQuiet*100+.5f;
    out[77]=t.offlineTier;
    for(unsigned i=0;i<offlineTierCount;++i){
        const auto &research=offlineResearch[i];
        auto *row=out+78+6*i;
        row[0]=research.gate;encodeCount(row+1,research.price);
        row[3]=research.percent;row[4]=research.hours;row[5]=research.cap;
    }
    out[96]=tankRationMinutes;out[97]=tankBasicFoodLimit;out[98]=tankFoodPack;out[99]=tankFoodCapacity;
}
namespace {
unsigned exchangeCandidate(const HqEngine &e,uint32_t id) {
    if(!id || !growthHas(e,AlienRelay) || emptyArchive(e)==HQ_TANK_STORE)return HQ_TANK_RESIDENTS;
    for(unsigned i=0;i<tankResidents(e);++i){
        const auto &f=e.fish[i];
        if(f.id==id && f.arrived && !f.leaving && !f.shiny && !e.individuals[0][i].favorite &&
           !fish_db[f.species].rarity)return i;
    }
    return HQ_TANK_RESIDENTS;
}
}
bool canExchange(const HqEngine &e){return exchangeCandidate(e,e.tank.exchangeId)<HQ_TANK_RESIDENTS;}
bool finishTankExchange(HqEngine &e){
    const unsigned slot=exchangeCandidate(e,e.tank.exchangeId);
    if(slot==HQ_TANK_RESIDENTS)return false;
    e.tank.archive[emptyArchive(e)]=e.individuals[0][slot];
    ++e.tank.archiveRevision;
    const auto roll=e.ambientTank.rng;
    const unsigned rarity=(roll&7)==0 ? 3 : 2;
    unsigned choices[HQ_SPECIES],count=0;
    for(unsigned i=0;i<HQ_SPECIES;++i)if(fish_db[i].rarity==rarity)choices[count++]=i;
    spawnTankExchange(e,slot,choices[(roll>>8)%count]);
    recordTankAchievement(e,AlienExchangeAchievement);
    e.tank.exchangeId=0;changed(e);
    return true;
}
bool tankLayoutAllowed(const HqEngine &e,unsigned object,unsigned value) {
    if(object>=3)return true;
    uint8_t layout[3]={e.layouts[0][2],e.layouts[0][3],e.layouts[0][4]};
    layout[object]=value;
    return powerUsage(e.shopActive,layout)<=powerLimit(e);
}
bool tankStored(const HqEngine &e,uint32_t id) { return archiveIndex(e,id)!=HQ_TANK_STORE; }
bool tankCanName(const HqEngine &e,uint32_t id) {
    if(!e.tank.enabled || !id)return false;
    for(const auto &animal:e.tank.benthic)if(animal.id==id && animal.state==BenthicResident)return true;
    for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i)if(e.individuals[0][i].id==id)return true;
    return tankStored(e,id);
}
unsigned tankTrait(const Individual &fish) { return (fish.trait%4)==0 ? (fish.id+fish.species)%4+1 : 0; }
void tankTemperament(const Individual &fish,uint8_t out[4]) {
    const auto &species=fish_db[fish.species];
    uint32_t seed=fish.id*2654435761u+fish.trait*977u+species.rarity*131u;
    const int basis[]={38+int((fish.species*13+species.rarity*7)%35),
                       36+int((fish.species*7+11)%32),
                       36+int((fish.species*17+species.rarity*5)%35),
                       40+int((fish.species*11+9)%34)};
    for(unsigned i=0;i<4;++i){
        seed=seed*1664525u+1013904223u;
        int value=basis[i]+int((seed>>16)%29)-14;
        if(tankTrait(fish)==i+1)value+=12;
        out[i]=static_cast<uint8_t>(clamp(value,0,100));
    }
}
bool tankMark(HqEngine &e,unsigned slot) {
    if(!eligible(e,slot))return false;
    const unsigned destination=emptyArchive(e);
    if(destination==HQ_TANK_STORE)return false;
    auto &f=e.fish[slot];
    if(tankStored(e,f.id))return false;
    e.tank.archive[destination]=e.individuals[0][slot];
    ++e.tank.archiveRevision;
    depart(e,slot);
    f.marked=1;
    recordTankAchievement(e,AdoptionAchievement);
    changed(e);
    return true;
}
void tankFed(HqEngine &e,unsigned slot) {
    if(slot<HQ_TANK_RESIDENTS)return;
    auto &fed=e.tank.fed[slot-HQ_TANK_RESIDENTS];
    if(fed<254)++fed;
    changed(e);
    if(tankHas(e,AutoCatalog) && e.tank.ruleEnabled && matches(e,e.individuals[0][slot]))tankMark(e,slot);
}
void tankDigest(HqEngine &e,unsigned amount) {
    digestBenthic(e,amount);
    for(auto &fish:e.tank.archive)if(fish.id && fish.satiety){
        fish.satiety=fish.satiety>amount?fish.satiety-amount:0;
        e.dirty=true;
    }
}
float tankTemperature(const HqEngine &e,float x,float y) {
    float change=0;
    for(unsigned i=0;i<HQ_TANK_POSITIONS;++i)
        change+=tankDecor[e.tank.decor[i]].warmth*decorInfluence(i,x,y);
    return change;
}
TankAmenities tankAmenities(const HqEngine &e,float x,float y) {
    float comfort=25, quiet=55+e.tank.dayQuiet;
    for(unsigned i=0;i<HQ_TANK_POSITIONS;++i){
        const auto &effect=tankDecor[e.tank.decor[i]];
        const float influence=decorInfluence(i,x,y);
        comfort+=effect.comfort*influence;
        quiet+=effect.quiet*influence;
    }
    const float pump=equipmentFieldStrength(e,1,x,y);
    quiet-=28*pump;
    const float flow=100.f*clamp(.11f+.56f*pump+.004f*absolute(e.water.currentX(x,y)),0,1);
    return {clamp(comfort,0,100),clamp(quiet,0,100),flow};
}
TankComfort tankComfort(const HqEngine &e,const Fish &f) {
    const auto field=localEnvironment(e,f.x,f.y);
    const auto amenities=tankAmenities(e,f.x,f.y);
    return {field.temperature,amenities.comfort,amenities.quiet,tankHabitatFit(f,field,amenities)};
}
float tankObservationBoost(const TankComfort &comfort) {
    return clamp((comfort.comfort-25.f)/100.f,0,.6f) +
        clamp((static_cast<float>(comfort.preference)-65.f)/75.f,0,.45f);
}

void tankBackdrop(const HqEngine &e,const Canvas &c,unsigned stage) {
    const unsigned floor=tankDecor[e.tank.decor[0]].model, reef=tankDecor[e.tank.decor[1]].model, plants=tankDecor[e.tank.decor[2]].model;
    constexpr Color sand[]={rgb(83,111,110),rgb(160,114,89),rgb(111,158,154),rgb(69,134,163),rgb(146,105,184)};
    constexpr Color stone[]={rgb(88,140,153),rgb(159,129,170),rgb(207,145,106),rgb(86,144,191),rgb(166,111,204)};
    constexpr Color leaf[]={rgb(106,158,117),rgb(104,200,167),rgb(164,213,111),rgb(74,172,220),rgb(195,128,235)};
    if(c.intersects(210,239)){
        for(int x=11;x<316;x+=9){
            const int y=219+(x*13%17);
            if(stage==1)sceneMark(c,x,y,floor==1?':':floor==2?'=':floor==3?'~':floor==4?'*':'.',fade(sand[floor],126));
            else if(floor==2)c.line(x-4,y,x+4,y+(x%2),fade(sand[floor],105));
            else if(floor==3)c.line(x-2,y+2,x+2,y-2,fade(sand[floor],143));
            else if(floor==4){c.pixel(x,y,fade(sand[floor],183));c.pixel(x+2,y+2,fade(sand[floor],91));}
            else {
                const Color ink=fade(sand[floor],floor==1?140:104);
                c.pixel(x,y,ink);c.pixel(x+2,y+2,ink);
                if(stage==3 && floor==1)c.pixel(x+3,y+2,fade(sand[floor],190));
            }
            if(stage==3 && floor!=1)
                c.line(x-2,y+1,x+2,y+1,fade(sand[floor],70+(x%3)*15));
        }
    }
    if(c.intersects(174,223)){
        const int base=221;
        for(int x=54;x<=111;++x){
            const int d=x-82, distance=d<0?-d:d;
            const int height=reef==0?7+(28-distance)/4:reef==1?39-distance:
                reef==3?33-distance+(x/6%2)*9:
                reef==4?(d<0?45+3*d/2:31-d+(x/7%2)*6):
                distance<10?44-2*distance:27-distance/2+(x*7%5);
            const int top=base-height;
            const int hollow=(reef==1 || reef==3) && distance<15?12+(15-distance)/2:0;
            const Color edge=stone[reef];
            if(stage==1){
                if(x%5==0)sceneMark(c,x,top,reef==1?(d<0?'/':92):reef==2?'*':reef==3?'#':reef==4?'x':'_',fade(edge,189));
                if(hollow && x%4==0)sceneMark(c,x,base-hollow,'_',fade(edge,148));
            } else if(stage==2){
                c.pixel(x,top,fade(edge,178));
                if(hollow)c.pixel(x,base-hollow,fade(edge,145));
                if(distance==28)c.line(x,top,x,base,fade(edge,135));
            } else {
                const int bottom=base-hollow;
                c.line(x,top,x,bottom,fade(edge,(d<0?80:103)+(x*11%35)));
                c.pixel(x,top,fade(edge,204));
                if((reef==2 || reef==4) && x%8==0)c.line(x,top+3,x-3,bottom-2,fade(edge,172));
            }
        }
    }
    if(c.intersects(145,224)){
        for(int stalk=0;stalk<5;++stalk){
            const int root=199+14*stalk;
            const int matureHeight=plants==0?25+6*(stalk%3):plants==1?42+7*(stalk%3):plants==3?53-6*(stalk%3):plants==4?39+11*(stalk%2):47+3*(stalk%3);
            const auto mass=e.grass[e.region][stalk<2?3:4];
            const int height=static_cast<int>(matureHeight*grassHeight(mass));
            const int bend=int((plants==3?11.f:6.f)*wave(e.now*.0018f+stalk));
            int lastX=root,lastY=222;
            for(int n=1;n<=6;++n){
                const int x=root+bend*n*n/36,y=222-height*n/6;
                const Color ink=fade(leaf[plants],135+12*n);
                if(stage==1)sceneMark(c,x,y,n==6?((plants==2 || plants==4)?'*':39):bend>1?'/':92,ink);
                else c.line(lastX,lastY,x,y,ink,stage==3);
                if(stage==3 && n%2==0)c.pixel(x+1,y,fade(ink,199));
                if(n>2 && n<6 && (plants || n==4)){
                    const int side=(stalk+n)%2?1:-1;
                    const int width=plants==1?12:plants==3?11:plants==4?5:7;
                    const int tipX=x+side*width,tipY=y-3-width/3;
                    c.line(x,y,tipX,tipY,ink,stage==3);
                    if(stage==1)sceneMark(c,tipX,tipY,plants==1?'+':39,ink);
                    else if(stage==3 && plants==1)c.line(x+side*2,y+1,tipX,tipY,fade(ink,125));
                }
                if(n==6 && (plants==2 || plants==4) && stage!=1)c.ellipse(x,y,3,2,fade(plants==2?rgb(222,175,112):rgb(210,177,250),stage==3?214:174));
                lastX=x;lastY=y;
            }
        }
    }
}

void tankStatus(const HqEngine &e,uint8_t *out) {
    for(unsigned i=0;i<tankStatusBytes;++i)out[i]=0;
    if(!e.tank.enabled)return;
    const auto &t=e.tank;
    out[0]=2; out[1]=t.research; out[2]=t.mute; out[3]=t.storeTier;
    out[4]=t.ruleEnabled; out[5]=t.ruleSpecies; out[6]=t.ruleRarity;
    out[7]=t.ruleShiny; out[8]=t.ruleTrait; out[9]=t.installed;
    out[10]=e.shopActive; out[11]=slotLimit(e); out[12]=powerUsage(e.shopActive,e.layouts[0]+2);
    out[13]=powerLimit(e); out[14]=t.decorOwned; out[15]=t.decorOwned>>8;
    for(unsigned i=0;i<HQ_TANK_POSITIONS;++i)out[16+i]=t.decor[i];
    const unsigned capacity=tankCapacity(t.storeTier);
    unsigned used=0;
    for(unsigned i=0;i<capacity;++i)if(t.archive[i].id)++used;
    encodeCount(out+19,capacity);encodeCount(out+21,used);
    out[23]=t.fertilizerStock;
    encodeCount(out+24,t.storeTier<3?capacityCosts[t.storeTier]:0);
    encodeId(out+26,t.archiveRevision);
    encodeCount(out+30,(t.fertilizerRemainingMs+999)/1000);
    auto row=out+tankHeaderBytes;
    for(unsigned i=0;i<HQ_TANK_FISH;++i,row+=tankRecordBytes) {
        const auto &f=e.fish[i];
        if(!f.id)continue;
        emitFish(row,e.individuals[0][i],(f.arrived?1:0)|(f.leaving?2:0)|(eligible(e,i)?4:0)|(tankRhythm(e,f)!=0?16:0));
        if(f.arrived){
            const auto environment=tankComfort(e,f);
            row[15]=environment.preference;row[16]=clamp(environment.temperature+.5f,0,100);
            row[17]=environment.comfort;row[18]=environment.quiet;
        }
    }
    for(const auto &preset:t.presets){
        row[0]=preset.groups;
        if(preset.groups&2)for(auto id:preset.school){
            if(!id)continue;
            bool found=tankStored(e,id);
            for(unsigned i=0;i<HQ_TANK_RESIDENTS && !found;++i)found=id && e.fish[i].id==id;
            if(!found)row[0]|=128;
        }
        row[1]=preset.decor[0];row[2]=preset.decor[1];row[3]=preset.decor[2];
        row[4]=preset.installed;row[5]=preset.running;row[6]=preset.props;
        for(unsigned i=0;i<6;++i)row[7+i]=preset.layout[i];
        for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i)encodeId(row+13+4*i,preset.school[i]);
        row+=tankPresetBytes;
    }
}

void tankEnvironment(const HqEngine &e,uint8_t *out) {
    float warmth=0,comfort=0,quiet=0,light=0;
    Fish probe{};
    for(unsigned i=0;i<9;++i){
        probe.x=64.f+96.f*(i%3);probe.y=78.f+58.f*(i/3);
        const auto area=tankComfort(e,probe);
        warmth+=area.temperature;comfort+=area.comfort;quiet+=area.quiet;
        light+=localEnvironment(e,probe.x,probe.y).light;
    }
    out[0]=clamp(warmth/9+.5f,0,100);out[1]=comfort/9+.5f;
    out[2]=quiet/9+.5f;out[3]=clamp(light/9*10+.5f,0,100);
    for(unsigned i=0;i<4;++i)out[4+i]=tankSuiteWeight(e,i)-100;
    out[8]=powerUsage(e.shopActive,e.layouts[0]+2);
    out[9]=powerLimit(e);
    unsigned tiers[4]={};
    for(const auto &species:fish_db)++tiers[species.rarity];
    for(unsigned i=0;i<HQ_SPECIES;++i){
        const auto rank=fish_db[i].rarity;
        const unsigned baseline=visitorBaseline(rank,tiers[rank]);
        const unsigned weight=naturalVisitorWeight(e,i,baseline);
        encodeCount(out+10+2*i,weight*100/baseline);
    }
    float boost=0;
    unsigned observed=0,count=0;
    for(unsigned i=0;i<e.count;++i){
        const auto &f=e.fish[i];
        if(!f.id || !f.arrived || (observed&(1u<<f.species)))continue;
        observed|=1u<<f.species;
        boost+=tankObservationBoost(tankComfort(e,f));++count;
    }
    out[10+2*HQ_SPECIES]=count?boost*100/count+.5f:0;
    encodeCount(out+11+2*HQ_SPECIES,clamp(warmth/9*10+.5f,0,1000));
}

void tankCollection(const HqEngine &e,unsigned offset,unsigned species,unsigned rarity,unsigned filters,uint8_t *out){
    for(unsigned i=0;i<tankCollectionBytes;++i)out[i]=0;
    if(!e.tank.enabled)return;
    unsigned total=0,shown=0;
    for(unsigned i=0;i<tankCapacity(e.tank.storeTier);++i){
        const auto &fish=e.tank.archive[i];
        if(!fish.id || (species!=any && fish.species!=species) ||
           (rarity!=any && fish_db[fish.species].rarity!=rarity) ||
           ((filters&1) && !fish.favorite) || ((filters&2) && !fish.shiny))continue;
        if(total++<offset || shown==tankCollectionPage)continue;
        auto *row=out+2+shown++*(2+tankRecordBytes);
        encodeCount(row,i);
        emitFish(row+2,fish,0);
    }
    encodeCount(out,total);
}

int tankCommand(HqEngine &e,unsigned op,const uint8_t *p,unsigned size) {
    if(!e.tank.enabled || !e.started)return 0;
    auto &t=e.tank;
    switch(op){
    case TankBenthic:
        return size==6 && careBenthic(e,p[0],p[1],decodeId(p+2));
    case TankMark: {
        if(size!=4)return 0;
        const auto id=decodeId(p);
        for(unsigned i=HQ_TANK_RESIDENTS;i<e.count;++i)
            if(e.fish[i].id==id)return tankMark(e,i);
        return 0;
    }
    case TankAssign:
    case TankWithdraw: {
        const bool withdraw=op==TankWithdraw;
        if((size!=5 && (withdraw || size!=9)) || p[0]>=tankResidents(e))return 0;
        const uint32_t occupant=e.individuals[0][p[0]].id;
        const uint32_t id=decodeId(p+1);
        if(!id || (withdraw && occupant!=id) || (size==9 && occupant!=decodeId(p+5)))return 0;
        uint32_t target[HQ_TANK_RESIDENTS];
        for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i)target[i]=e.individuals[0][i].id;
        target[p[0]]=withdraw?0:id;
        if(!applyTankSchool(e,target))return 0;
        if(!withdraw)recordTankAchievement(e,AssignedAchievement);
        break;
    }
    case TankRelease: {
        if(size!=tankReleaseBytes)return 0;
        uint32_t hash=2166136261u;
        const unsigned capacity=tankCapacity(t.storeTier);
        bool anySelected=false;
        for(unsigned i=0;i<HQ_TANK_STORE;++i)if(p[i/8]&(1u<<(i%8))){
            if(i>=capacity || !t.archive[i].id)return 0;
            hash=addReleaseIdentity(hash,t.archive[i].id);
            anySelected=true;
        }
        if(!anySelected || hash!=decodeId(p+HQ_TANK_STORE/8))return 0;
        for(unsigned i=0;i<capacity;++i)if(p[i/8]&(1u<<(i%8)))t.archive[i]={};
        ++t.archiveRevision;
        break;
    }
    case TankRule:
        if(size!=5 || !tankHas(e,AutoCatalog) || p[0]>1 || (p[1]>=HQ_SPECIES && p[1]!=any) ||
           p[2]>3 || p[3]>1 || (p[4]>4 && p[4]!=any))return 0;
        t.ruleEnabled=p[0];t.ruleSpecies=p[1];t.ruleRarity=p[2];t.ruleShiny=p[3];t.ruleTrait=p[4];
        markMatchingGuests(e);
        break;
    case TankResearchBuy:
        if(size!=1 || p[0]>=4+OfflineSampling+offlineTierCount || !has(e,0))return 0;
        if(p[0]<4){
            if(tankHas(e,p[0]))return 0;
            t.research|=1u<<p[0];
        }else{
            const unsigned node=p[0]-4;
            if(node>=OfflineSampling){
                const unsigned tier=node-OfflineSampling;
                const auto &study=offlineResearch[tier];
                if(t.offlineTier!=tier || __builtin_popcount(e.discovered)<study.gate || e.samples<study.price)return 0;
                e.samples-=study.price;++t.offlineTier;
                break;
            }
            if(growthHas(e,node) || __builtin_popcount(e.discovered)<growthGates[node] ||
               e.samples<growthPrices[node])return 0;
            if(node>ResidentFour && node<=VisitorThree && !growthHas(e,node-1))return 0;
            if(node==AlienRelay && (!growthHas(e,VisitorThree) || !has(e,2)))return 0;
            e.samples-=growthPrices[node];t.growthTech|=1u<<node;
        }
        break;
    case TankSpeech:
        if(size!=1 || p[0]>1 || !tankHas(e,FishSpeech))return 0;
        t.mute=p[0]; if(t.mute)e.whisper.active=false;
        break;
    case TankDecorBuy:
        if(size!=1 || p[0]>=HQ_TANK_DECORS || (t.decorOwned&(1u<<p[0])) || e.samples<3*tankDecor[p[0]].cost)return 0;
        e.samples-=3*tankDecor[p[0]].cost;t.decorOwned|=1u<<p[0];
        break;
    case TankDecorPlace:
        if(size!=2 || !decorAvailable(e,p[0],p[1]))return 0;
        t.decor[p[0]]=p[1];refreshEnvironmentZones(e);
        break;
    case TankDevice: {
        if(size!=2 || p[0]>=HQ_SHOP_ITEMS || p[1]>2)return 0;
        const unsigned bit=1u<<p[0];
        const unsigned installed=p[1]?t.installed|bit:t.installed&~bit;
        const unsigned running=p[1]==2?e.shopActive|bit:e.shopActive&~bit;
        if(!loadout(e,installed,running,e.layouts[0]+2))return 0;
        t.installed=installed;e.shopActive=running;refreshEnvironmentZones(e);
        break;
    }
    case TankPreset: {
        if(size!=2 || p[0]>=HQ_TANK_PRESETS || p[1]>7)return 0;
        auto &preset=t.presets[p[0]];
        if(p[1]){
            preset.groups=p[1];
            for(unsigned i=0;i<HQ_TANK_POSITIONS;++i)preset.decor[i]=t.decor[i];
            preset.installed=t.installed; preset.running=e.shopActive; preset.props=e.propActive;
            for(unsigned i=0;i<6;++i)preset.layout[i]=e.layouts[0][2+i];
            for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i)preset.school[i]=e.individuals[0][i].id;
            preset.playthings=t.playActive|(t.ballDepth<<3);
            preset.relics=t.relicActive;
        } else {
            if(!preset.groups)return 0;
            if(preset.groups&1)for(unsigned i=0;i<HQ_TANK_POSITIONS;++i)
                if(!decorAvailable(e,i,preset.decor[i]))return 0;
            if((preset.groups&4) && (!loadout(e,preset.installed,preset.running,preset.layout) || (preset.props&~e.propOwned)))return 0;
            if((preset.groups&2) && !applyTankSchool(e,preset.school))return 0;
            if(preset.groups&1)for(unsigned i=0;i<HQ_TANK_POSITIONS;++i)t.decor[i]=preset.decor[i];
            if(preset.groups&4){
                t.installed=preset.installed;e.shopActive=preset.running;e.propActive=preset.props;
                for(unsigned i=0;i<6;++i)e.layouts[0][2+i]=preset.layout[i];
                t.playActive=preset.playthings&playStateMask;t.ballDepth=(preset.playthings>>3)&3;
            }
            if(preset.groups&1)t.relicActive=(t.relicActive&0xc0)|(preset.relics&0x3f);
            refreshEnvironmentZones(e);
        }
        break;
    }
    case TankDiscard: {
        if(size!=4)return 0;
        const auto id=decodeId(p);
        for(unsigned i=HQ_TANK_RESIDENTS;i<e.count;++i)if(e.fish[i].id==id &&
            e.fish[i].arrived && !e.fish[i].leaving){
            depart(e,i);changed(e);return 1;
        }
        return 0;
    }
    case TankCapacityBuy:
        if(size!=1 || t.storeTier>=3 || p[0]!=t.storeTier+1 || e.samples<capacityCosts[t.storeTier])return 0;
        e.samples-=capacityCosts[t.storeTier];++t.storeTier;++t.archiveRevision;
        markMatchingGuests(e);
        break;
    case TankFavorite: {
        if(size!=5 || p[4]>1)return 0;
        const unsigned index=archiveIndex(e,decodeId(p));
        if(index==HQ_TANK_STORE)return 0;
        if(t.archive[index].favorite==p[4])return 1;
        t.archive[index].favorite=p[4];++t.archiveRevision;
        break;
    }
    case TankFertilizerBuy:
        if(size || t.fertilizerStock>=fertilizerStockLimit || e.samples<fertilizerCost)return 0;
        ++t.fertilizerStock;e.samples-=fertilizerCost;
        break;
    case TankFertilizerUse:
        if(size || !t.fertilizerStock || t.fertilizerRemainingMs || grassLevel(e,e.region)>=100)return 0;
        --t.fertilizerStock;t.fertilizerRemainingMs=fertilizerDurationMs;
        recordTankAchievement(e,FertilizerAchievement);
        break;
    case TankPlaything: {
        if(size!=3 || p[0]>BubbleTower || p[1]>4 || p[2]>2)return 0;
        const unsigned bit=1u<<p[0];
        const unsigned paused=bit<<4;
        if(p[1]==2){
            if((t.playOwned&bit) || e.samples<playthingPrices[p[0]])return 0;
            e.samples-=playthingPrices[p[0]];t.playOwned|=bit;
        }else{
            if(!(t.playOwned&bit))return 0;
            if(p[1]>=3){
                if(p[0]==FloatingBall || !(t.playActive&bit))return 0;
                if(p[1]==3)t.playActive|=paused;else t.playActive&=~paused;
            }else if(p[1])t.playActive|=bit;
            else t.playActive&=~(bit|paused);
            if(p[0]==FloatingBall)t.ballDepth=p[2];
            if(p[0]==Gramophone)e.ambientTank.nextRecordNote=e.now;
        }
        break;
    }
    case TankRelic: {
        if(size!=2 || p[0]>=8 || p[1]>2)return 0;
        const unsigned item=p[0],bit=1u<<item;
        if(p[1]==2){
            if((t.relicOwned&bit) || __builtin_popcount(e.discovered)<relicGates[item])return 0;
            if(item==FloppyRelic || item==HoloBeacon){
                if(t.shards<relicPrices[item])return 0;
                t.shards-=relicPrices[item];
            }else{
                if(e.samples<relicPrices[item])return 0;
                e.samples-=relicPrices[item];
            }
            t.relicOwned|=bit;
            if(item>=ZenPack)t.relicActive|=bit;
        }else if(!(t.relicOwned&bit))return 0;
        else if(p[1])t.relicActive|=bit;
        else t.relicActive&=~bit;
        break;
    }
    case TankFilter:
        if(size!=1 || p[0]>4 || (p[0] && !has(e,1)))return 0;
        t.filter=p[0];
        break;
    case TankExchange:
        if(size!=4 || !growthHas(e,AlienRelay))return 0;
        if(decodeId(p) && e.ambientTank.active==Encounter::alien)return 0;
        if(decodeId(p) && exchangeCandidate(e,decodeId(p))==HQ_TANK_RESIDENTS)return 0;
        t.exchangeId=decodeId(p);
        break;
    case TankSpeechPack: {
        if(size!=2 || p[0]>=speechPackCount || p[1]>2)return 0;
        const unsigned item=p[0],bit=1u<<item;
        if(p[1]==2){
            if((t.speechOwned&bit) || __builtin_popcount(e.discovered)<speechPackGates[item] ||
               e.samples<speechPackPrices[item])return 0;
            e.samples-=speechPackPrices[item];t.speechOwned|=bit;t.speechActive|=bit;
        }else if(!(t.speechOwned&bit))return 0;
        else if(p[1])t.speechActive|=bit;
        else t.speechActive&=~bit;
        break;
    }
    default: return 0;
    }
    changed(e);
    return 1;
}
}
