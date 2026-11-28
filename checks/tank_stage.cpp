#include "tank.h"
#include "grazing.h"
#include "protocol.h"

#include <cassert>
#include <cstdio>

using namespace hq;

namespace {
void idBytes(uint8_t *out,uint32_t id) {
    for(unsigned i=0;i<4;++i)out[i]=id>>(8*i);
}
unsigned stored(const HqEngine &e) {
    unsigned result=0;
    for(const auto &fish:e.tank.archive)result+=fish.id!=0;
    return result;
}
void releasePacket(const HqEngine &e,uint8_t *out,bool all=false) {
    uint32_t hash=2166136261u;
    for(unsigned i=0;i<tankReleaseBytes;++i)out[i]=0;
    for(unsigned i=0;i<tankCapacity(e.tank.storeTier);++i){
        const auto &fish=e.tank.archive[i];
        if(!fish.id || (!all && i>1))continue;
        out[i/8]|=1u<<(i%8);
        for(unsigned b=0;b<4;++b)hash=(hash^((fish.id>>(8*b))&255))*16777619u;
    }
    idBytes(out+HQ_TANK_STORE/8,hash);
}
void checkVacantResidents() {
    HqEngine storage{}, restoredStorage{};
    auto &e=*hq_init(&storage,sizeof storage,17);
    enableTank(e);
    hq_tick(&e,1);
    const unsigned slot=2;
    const uint32_t original=e.fish[slot].id;
    e.individuals[0][slot].favorite=1;
    nourish(e,e.fish[slot],slot,37,48);
    uint8_t withdraw[]={0xaa,TankWithdraw,5,slot,0,0,0,0,0};
    idBytes(withdraw+4,original+1);
    withdraw[8]=hq_crc8(withdraw,8);
    assert(!hq_command(&e,withdraw,sizeof withdraw) && e.fish[slot].id==original);
    idBytes(withdraw+4,original);
    withdraw[8]=hq_crc8(withdraw,8);
    assert(hq_command(&e,withdraw,sizeof withdraw));
    assert(!e.fish[slot].id && !e.school[0][slot] && stored(e)==1);
    assert(tankStored(e,original) && e.tank.archive[0].favorite &&
           e.tank.archive[0].satiety==37 && e.tank.archive[0].trust==48);
    assert(!hq_command(&e,withdraw,sizeof withdraw) && stored(e)==1);

    const uint8_t preset[]={0,2}, apply[]={0,0};
    assert(tankCommand(e,TankPreset,preset,sizeof preset));
    uint8_t save[tankSaveBytes];
    assert(hq_save(&e,save,sizeof save)==sizeof save);
    auto &r=*hq_init(&restoredStorage,sizeof restoredStorage,18);
    enableTank(r);
    assert(hq_restore(&r,save,sizeof save));
    hq_tick(&r,100);
    hq_tick(&r,140);
    HqStatus status{};
    hq_status(&r,&status);
    assert(!r.fish[slot].id && status.count==2 && stored(r)==1 && tankStored(r,original));
    uint8_t tank[tankStatusBytes];
    tankStatus(r,tank);
    assert(tank[tankHeaderBytes+HQ_TANK_FISH*tankRecordBytes]==2);

    uint8_t assign[9]={slot};
    idBytes(assign+1,original);
    idBytes(assign+5,original);
    assert(!tankCommand(r,TankAssign,assign,sizeof assign) && !r.fish[slot].id);
    idBytes(assign+5,0);
    assert(tankCommand(r,TankAssign,assign,sizeof assign));
    assert(r.fish[slot].id==original && r.fish[slot].satiety==37 &&
           r.fish[slot].trust==48 && r.individuals[0][slot].favorite && !stored(r));
    assert(tankCommand(r,TankPreset,apply,sizeof apply) && !r.fish[slot].id && stored(r)==1);
    assert(tankCommand(r,TankAssign,assign,sizeof assign));

    for(unsigned i=0;i<tankCapacity(r.tank.storeTier);++i)r.tank.archive[i]=Individual{r.nextFishId++,0,0};
    assert(!hq_command(&r,withdraw,sizeof withdraw) && r.fish[slot].id==original && stored(r)==50);
    const uint32_t replacement=r.tank.archive[0].id;
    idBytes(assign+1,replacement);
    idBytes(assign+5,original);
    assert(tankCommand(r,TankAssign,assign,sizeof assign));
    assert(r.fish[slot].id==replacement && tankStored(r,original) && stored(r)==50);

    for(auto &fish:r.tank.archive)fish={};
    for(uint8_t i=0;i<tankResidents(r);++i){
        uint8_t payload[5]={i};idBytes(payload+1,r.fish[i].id);
        assert(tankCommand(r,TankWithdraw,payload,sizeof payload));
    }
    assert(hq_save(&r,save,sizeof save)==sizeof save);
    auto &empty=*hq_init(&storage,sizeof storage,19);
    enableTank(empty);
    assert(hq_restore(&empty,save,sizeof save));
    hq_tick(&empty,1);
    empty.tank.research|=1u<<FishSpeech;
    hq_tick(&empty,100001);
    hq_status(&empty,&status);
    assert(!status.count && stored(empty)==3 && !empty.whisper.active);
}
void checkFertilizer() {
    HqEngine normalStorage{}, treatedStorage{}, restoredStorage{};
    auto &normal=*hq_init(&normalStorage,sizeof normalStorage,100);
    auto &treated=*hq_init(&treatedStorage,sizeof treatedStorage,100);
    enableTank(normal);enableTank(treated);
    hq_tick(&normal,1);hq_tick(&treated,1);
    treated.samples=0;
    assert(!tankCommand(treated,TankFertilizerBuy,nullptr,0));
    assert(!tankCommand(treated,TankFertilizerUse,nullptr,0));
    treated.samples=fertilizerCost*2;
    assert(tankCommand(treated,TankFertilizerBuy,nullptr,0));
    assert(tankCommand(treated,TankFertilizerBuy,nullptr,0));
    assert(treated.samples==0 && treated.tank.fertilizerStock==2);
    assert(tankCommand(treated,TankFertilizerUse,nullptr,0));
    assert(!tankCommand(treated,TankFertilizerUse,nullptr,0));
    growGrass(normal,8000);growGrass(treated,8000);
    assert(grassLevel(normal,0)==56 && grassLevel(treated,0)==57);
    assert(grassLevel(normal,1)==grassLevel(treated,1));
    assert(weedTip(treated,0).y<weedTip(normal,0).y);
    uint8_t status[tankStatusBytes], save[tankSaveBytes];
    tankStatus(treated,status);
    assert(status[23]==1 && status[30]==172 && status[31]==0);
    assert(hq_save(&treated,save,sizeof save)==sizeof save);
    auto &restored=*hq_init(&restoredStorage,sizeof restoredStorage,34);
    enableTank(restored);
    assert(hq_restore(&restored,save,sizeof save));
    assert(restored.tank.fertilizerStock==1 && restored.tank.fertilizerRemainingMs==172000);
    hq_tick(&restored,1);
    restored.tank.fertilizerRemainingMs=1000;
    growGrass(restored,7000);
    assert(!restored.tank.fertilizerRemainingMs && grassLevel(restored,0)==58);
    growGrass(restored,7999);
    assert(grassLevel(restored,0)==58);
    growGrass(restored,1);
    assert(grassLevel(restored,0)==59);
    for(auto &mass:restored.grass[0])mass=100;
    assert(!tankCommand(restored,TankFertilizerUse,nullptr,0) && restored.tank.fertilizerStock==1);
}
}

int main() {
    checkFertilizer();
    checkVacantResidents();
    HqEngine storage{}, restoredStorage{};
    auto &e=*hq_init(&storage,sizeof storage,193);
    enableTank(e);
    e.tank.growthTech=15;
    hq_tick(&e,1);
    assert(e.count==5 && hq_capacity(&e)==5);
    uint32_t residents[5];
    for(unsigned i=0;i<5;++i)residents[i]=e.fish[i].id;
    e.lesson=3;
    assert(hq_calibrate(&e));
    for(unsigned t=41;t<=20001;t+=40)hq_tick(&e,t);
    assert(e.count==8 && hq_capacity(&e)==8);
    for(unsigned i=0;i<5;++i)assert(e.fish[i].id==residents[i] && !e.fish[i].leaving);

    const unsigned first=HQ_TANK_RESIDENTS;
    assert(e.fish[first].arrived);
    const uint32_t caught=e.fish[first].id;
    uint8_t id[4];idBytes(id,caught);
    assert(!tankCommand(e,TankMark,id,4));
    tankFed(e,first);
    assert(tankCommand(e,TankMark,id,4) && stored(e)==1);
    assert(!tankCommand(e,TankMark,id,4) && stored(e)==1);
    uint8_t star[5];idBytes(star,caught);star[4]=1;
    assert(tankCommand(e,TankFavorite,star,5));
    uint8_t page[tankCollectionBytes];
    tankCollection(e,0,255,255,1,page);
    assert(page[0]==1 && page[2+2+10]&8);
    for(unsigned t=20041;t<=32001;t+=40)hq_tick(&e,t);

    uint8_t assign[5]={0};idBytes(assign+1,caught);
    assert(tankCommand(e,TankAssign,assign,5) && e.fish[0].id==caught);
    assert(e.individuals[0][0].favorite==1);
    assert(stored(e)==1 && tankStored(e,residents[0]));

    e.samples=1000;
    assert(hq_upgrade(&e,0));
    const uint8_t unlock[]={AutoCatalog};
    assert(tankCommand(e,TankResearchBuy,unlock,1));
    const uint8_t matching[]={1,e.fish[6].species,0,0,255};
    assert(e.fish[6].arrived && tankCommand(e,TankRule,matching,5));
    const uint32_t autoCaught=e.fish[6].id;
    tankFed(e,6);
    assert(tankStored(e,autoCaught) && e.fish[6].leaving);
    idBytes(star,autoCaught);
    assert(tankCommand(e,TankFavorite,star,5));

    const uint8_t buy[]={4},place[]={1,4},preset[]={0,7},apply[]={0,0};
    assert(tankCommand(e,TankDecorBuy,buy,1) && tankCommand(e,TankDecorPlace,place,2));
    e.shopOwned|=3;
    const uint8_t on[]={0,2},off[]={0,1};
    assert(tankCommand(e,TankDevice,on,2));
    assert(tankCommand(e,TankPreset,preset,2));
    assert(tankCommand(e,TankDevice,off,2) && (e.tank.installed&1) && !(e.shopActive&1));
    assert(tankCommand(e,TankPreset,apply,2) && (e.shopActive&1));

    const uint8_t speech[]={FishSpeech},mute[]={1};
    assert(tankCommand(e,TankResearchBuy,speech,1));
    assert(tankCommand(e,TankSpeech,mute,1));
    uint8_t snapshot[tankSaveBytes]{};
    assert(hq_save(&e,snapshot,sizeof snapshot)==sizeof snapshot);
    auto &restored=*hq_init(&restoredStorage,sizeof restoredStorage,35);
    enableTank(restored);
    snapshot[sizeof snapshot-1]^=1;
    assert(!hq_restore(&restored,snapshot,sizeof snapshot));
    snapshot[sizeof snapshot-1]^=1;
    assert(hq_restore(&restored,snapshot,sizeof snapshot));
    hq_tick(&restored,1);
    assert(restored.fish[0].id==caught && tankStored(restored,autoCaught));
    assert(restored.individuals[0][0].favorite);
    tankCollection(restored,0,255,255,1,page);
    assert(page[0]==1 && page[14]&8);
    assert(restored.tank.mute && restored.tank.decor[1]==4 && restored.tank.ruleEnabled);
    assert(restored.tank.presets[0].groups==7 && (restored.shopActive&1));

    uint8_t release[tankReleaseBytes];
    releasePacket(restored,release,true);
    release[sizeof release-1]^=1;
    assert(!tankCommand(restored,TankRelease,release,sizeof release) && stored(restored)==2);
    release[sizeof release-1]^=1;
    assert(tankCommand(restored,TankRelease,release,sizeof release) && stored(restored)==0);
    uint8_t status[tankStatusBytes];
    tankStatus(restored,status);
    assert(status[0]==2 && status[19]==50 && status[9]==1 && status[17]==4);

    for(unsigned i=0;i<50;++i)restored.tank.archive[i]=Individual{restored.nextFishId++,0,0};
    restored.fish[first].arrived=true;restored.fish[first].leaving=false;
    tankFed(restored,first);
    assert(!tankMark(restored,first) && stored(restored)==50);
    idBytes(id,restored.fish[first].id);
    assert(tankCommand(restored,TankDiscard,id,4) && restored.fish[first].leaving && stored(restored)==50);

    const uint8_t skip=2;
    assert(!tankCommand(restored,TankCapacityBuy,&skip,1));
    for(uint8_t tier=1;tier<=3;++tier){
        assert(tankCommand(restored,TankCapacityBuy,&tier,1));
        const unsigned expected=50u<<tier;
        assert(tankCapacity(restored.tank.storeTier)==expected);
    }
    for(unsigned i=50;i<400;++i)restored.tank.archive[i]=Individual{restored.nextFishId++,0,7};
    restored.tank.archive[399].shiny=1;
    restored.tank.archive[399].favorite=1;
    tankCollection(restored,380,255,255,0,page);
    assert(page[0]==(400&255) && page[1]==400>>8 && page[2]==(380&255) && page[3]==380>>8);
    tankCollection(restored,0,7,255,3,page);
    assert(page[0]==1 && page[2]==(399&255) && page[3]==399>>8);
    assert(hq_save(&restored,snapshot,sizeof snapshot)==sizeof snapshot);
    HqEngine fullStorage{};
    auto &full=*hq_init(&fullStorage,sizeof fullStorage,321);
    enableTank(full);
    assert(hq_restore(&full,snapshot,sizeof snapshot) && stored(full)==400);
    assert(full.tank.archive[399].favorite && full.tank.storeTier==3);
    hq_tick(&full,1);
    releasePacket(full,release,true);
    assert(tankCommand(full,TankRelease,release,sizeof release) && stored(full)==0);
    std::puts("Vacant resident seats and refill, fertilizer growth and saved duration, capture, full warehouse, upgrades, favorites, filtered pages, bulk release, power and presets passed.");
}
