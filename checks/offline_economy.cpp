#include "engine.h"
#include "tank.h"
#include "protocol.h"
#include <cassert>
#include <cstdio>

using namespace hq;
constexpr uint32_t epoch = 1760000000u;

static void start(HqEngine &e) {
    assert(hq_init(&e,sizeof e,375));
    enableTank(e);
    hq_tick(&e,1000);
}

static void hatchery() {
    HqEngine e{};
    start(e);
    assert(e.foodStock[0]==24 && e.fish[0].satiety==65);
    const unsigned initialRate=tankIncomeRate(e);
    assert(initialRate==56);
    const auto firstBalance=e.samples;
    e.tank.incomeRemainder=0;
    for(unsigned i=0;i<10;++i)tickTankEconomy(e,10000);
    tickTankEconomy(e,7142);
    assert(e.samples==firstBalance);
    tickTankEconomy(e,1);
    assert(e.samples==firstBalance+1);
    e.foodStock[0]=22;
    hq_tick(&e,1000+tankAppetitePeriodMs-1);
    assert(e.fish[0].satiety==65 && e.foodStock[0]==22);
    hq_tick(&e,1000+tankAppetitePeriodMs);
    assert(e.fish[0].satiety==64);
    hq_tick(&e,1000+tankRationPeriodMs);
    assert(e.foodStock[0]==23 && e.fish[0].satiety==63);
    hq_tick(&e,1000+5*tankRationPeriodMs);
    assert(e.foodStock[0]==24 && !e.tank.rationElapsedMs);
    e.foodStock[0]=240;
    tickRations(e,2*tankRationPeriodMs);
    assert(e.foodStock[0]==240);

    // Reopening with no research ages fish, but adds neither food nor samples.
    tankCheckpoint(e,epoch);
    e.individuals[0][0].satiety=100;
    assert(!tankCollectOffline(e,epoch+24*3600));
    assert(e.individuals[0][0].satiety==4 && e.foodStock[0]==240);
    assert(!tankCollectOffline(e,epoch+24*3600) && e.individuals[0][0].satiety==4);
    assert(!tankCollectOffline(e,epoch) && e.tank.offlineAt==epoch+24*3600);
}

static void sampling() {
    HqEngine e{};
    start(e);
    e.tech=1;
    e.discovered=(1u<<15)-1;
    e.samples=200;
    uint8_t research=11;
    assert(!tankCommand(e,TankResearchBuy,&research,1));
    unsigned total=0;
    for(unsigned i=0;i<offlineTierCount;++i){
        research=10+i;
        assert(tankCommand(e,TankResearchBuy,&research,1));
        assert(!tankCommand(e,TankResearchBuy,&research,1));
        total+=offlineResearch[i].price;
        assert(e.tank.offlineTier==i+1);
    }
    assert(e.samples==200-total);
    assert(!tankCollectOffline(e,epoch)); // A migrated save has no previous checkpoint.
    assert(tankCollectOffline(e,epoch+3600)==15);
    assert(!tankCollectOffline(e,epoch+3600));
    constexpr unsigned caps[]={32,64,128};
    for(unsigned i=0;i<offlineTierCount;++i){
        e.tank.offlineTier=i+1;
        assert(tankCollectOffline(e,e.tank.offlineAt+72*3600)==caps[i]);
    }

    // With only one ordinary resident, time limits matter before the sample ceilings.
    for(unsigned i=1;i<HQ_TANK_RESIDENTS;++i)e.individuals[0][i]={};
    constexpr unsigned cappedByTime[]={19,40,103};
    for(unsigned i=0;i<offlineTierCount;++i){
        e.tank.offlineTier=i+1;
        assert(tankCollectOffline(e,e.tank.offlineAt+72*3600)==cappedByTime[i]);
    }
    uint8_t wire[tankProgressBytes];tankProgress(e,wire);
    assert(wire[57]==16 && wire[58]==24 && wire[59]==32 && wire[60]==40);
    assert(wire[77]==3 && wire[81]==25 && wire[88]==12 && wire[95]==128);
    assert(wire[96]==30 && wire[97]==24);
}

static void persistence() {
    HqEngine e{};
    start(e);
    e.tank.offlineAt=epoch;e.tank.offlineTier=1;
    e.tank.appetiteElapsedMs=tankAppetitePeriodMs-1000;
    e.tank.rationElapsedMs=tankRationPeriodMs-1000;
    uint8_t payload[tankSaveBytes];
    assert(hq_save(&e,payload,sizeof payload)==sizeof payload);
    HqEngine reload{};
    assert(hq_init(&reload,sizeof reload,375));
    enableTank(reload);
    assert(hq_restore(&reload,payload,sizeof payload));
    assert(reload.tank.offlineAt==epoch && reload.tank.offlineTier==1);
    assert(reload.tank.rationElapsedMs==tankRationPeriodMs-1000);
    const auto before=reload.individuals[0][0].satiety;
    assert(!tankCollectOffline(reload,epoch+1));
    assert(reload.individuals[0][0].satiety+1==before);
    assert(reload.tank.appetiteElapsedMs==0);

    // The previous public release used the same trailer without the final 13 bytes.
    payload[HQ_SAVE_BYTES+3]='8';
    uint32_t checksum=0xffffffffu;
    for(unsigned i=HQ_SAVE_BYTES;i<tankBenthicSaveBytes-4;++i){
        checksum^=payload[i];
        for(unsigned bit=0;bit<8;++bit)checksum=(checksum>>1)^(0xedb88320u & (0u-(checksum&1)));
    }
    checksum=~checksum;
    for(unsigned i=0;i<4;++i)payload[tankBenthicSaveBytes-4+i]=checksum>>(8*i);
    HqEngine old{};
    assert(hq_init(&old,sizeof old,375));
    enableTank(old);
    assert(hq_restore(&old,payload,tankBenthicSaveBytes));
    assert(old.samples==e.samples && old.individuals[0][0].id==e.individuals[0][0].id);
    assert(!old.tank.offlineTier && !old.tank.offlineAt);
}

int main() {
    hatchery();sampling();persistence();
    std::puts("Rations, online/offline appetite, ordered sampling tiers, limits and TNK8 migration passed.");
}
