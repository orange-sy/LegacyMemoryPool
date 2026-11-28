#include "engine.h"
#include "habitat_db.h"
#include "tank.h"

namespace hq {
static_assert(sizeof(propRules)/sizeof(*propRules)==HQ_PROPS && sizeof(foodRules)/sizeof(*foodRules)==HQ_FOODS,
              "Market catalog size mismatch");
unsigned favoriteFood(unsigned species) { return species < HQ_SPECIES ? speciesFood[species] : 0; }
unsigned foodSinkSpeed(unsigned food) { return foodRules[food < HQ_FOODS ? food : 0].sink; }
unsigned initialRations() { return startingRations; }
unsigned grazingPreference(unsigned species) { return species < HQ_SPECIES ? grazeLevels[species] : 0; }

void tickRations(HqEngine &e,uint32_t elapsed) {
    if(e.tank.enabled){
        auto &accumulated=e.tank.rationElapsedMs;
        if(e.foodStock[0]>=tankBasicFoodLimit){accumulated=0;return;}
        const unsigned partial=accumulated+elapsed%tankRationPeriodMs;
        const unsigned earned=elapsed/tankRationPeriodMs+partial/tankRationPeriodMs;
        const unsigned room=tankBasicFoodLimit-e.foodStock[0];
        e.foodStock[0]+=earned<room?earned:room;
        accumulated=earned<room?partial%tankRationPeriodMs:0;
        if(earned)e.dirty=true;
        return;
    }
    const unsigned vacancies=foodRules[0].capacity-e.foodStock[0];
    if(!vacancies) {
        e.rationRemainderMs=0;
        return;
    }
    const unsigned partial=e.rationRemainderMs+elapsed%rationPeriodMs;
    const unsigned periods=elapsed/rationPeriodMs+partial/rationPeriodMs;
    const unsigned earned=periods*rationYield;
    e.rationRemainderMs=earned<vacancies ? static_cast<uint16_t>(partial%rationPeriodMs) : 0;
    if(earned) {
        e.foodStock[0]+=static_cast<uint8_t>(earned<vacancies ? earned : vacancies);
        e.dirty=true;
    }
}

unsigned dispenseFood(HqEngine &e,unsigned kind,unsigned count) {
    if(kind>=HQ_FOODS) return 0;
    const unsigned available=e.foodStock[kind];
    const unsigned dropped=dropCenterFood(e,count<available ? count : available,kind);
    if(dropped) {
        e.foodStock[kind]-=static_cast<uint8_t>(dropped);
        if(e.selectedFood==kind && !e.foodStock[kind]) e.selectedFood=0;
        e.dirty=e.urgent=true;
    }
    return dropped;
}
}

int hq_region_available(const HqEngine *e,unsigned region) {
    return e && region<4 && (e->regionPass & (1u<<region));
}

int hq_food_available(const HqEngine *e,unsigned type) {
    return e && type<HQ_FOODS && e->foodStock[type];
}

void hq_market_status(const HqEngine *e,uint8_t out[HQ_MARKET_BYTES]) {
    out[0]=e->regionPass;
    out[1]=e->propOwned;
    out[2]=e->propActive;
    out[3]=e->selectedFood;
    for(unsigned i=0;i<HQ_FOODS;++i) out[4+i]=e->foodStock[i];
}

int hq_trade(HqEngine *e,unsigned category,unsigned item,unsigned action) {
    if(!e || !(e->discovered & (1u<<11))) return 0;
    unsigned cost=0;
    switch(category) {
        case HQ_MARKET_PASS: {
            if(item>=4 || action!=HQ_SHOP_BUY) return 0;
            if(hq_region_available(e,item)) return 1;
            const auto &pass=hq::passRules[item];
            if(!item || !hq_region_available(e,item-1) || e->samples<pass.price ||
               (pass.archives && hq::completeArchives(*e)<pass.archives)) return 0;
            cost=pass.price;
            e->regionPass|=1u<<item;
            break;
        }
        case HQ_MARKET_PROP: {
            if(item>=HQ_PROPS || action>HQ_SHOP_OFF) return 0;
            const unsigned bit=1u<<item;
            if(action==HQ_SHOP_BUY) {
                if(e->propOwned & bit) return 1;
                const auto &prop=hq::propRules[item];
                cost=prop.price*(e->tank.enabled?3u:1u);
                if(!hq_region_available(e,prop.region) || e->samples<cost) return 0;
                e->propOwned|=bit;

            } else {
                return hq_equip_in_zone(e,e->region,1,item,action);
            }
            break;
        }
        case HQ_MARKET_FOOD: {
            if(item>=HQ_FOODS || action>HQ_SHOP_ON) return 0;
            if(action==HQ_SHOP_BUY) {
                const auto &food=hq::foodRules[item];
                cost=food.price*(e->tank.enabled?2u:1u);
                const unsigned pack=e->tank.enabled?hq::tankFoodPack:food.pack;
                const unsigned capacity=e->tank.enabled?(!item?hq::tankBasicFoodLimit:hq::tankFoodCapacity):food.capacity;
                if(e->samples<cost || e->foodStock[item]+pack>capacity) return 0;
                e->foodStock[item]+=pack;
                if(e->tank.enabled && !item && e->foodStock[0]>=hq::tankBasicFoodLimit)e->tank.rationElapsedMs=0;
                if(!item && e->foodStock[0]==food.capacity) e->rationRemainderMs=0;
            } else {
                if(!hq_food_available(e,item)) return 0;
                if(e->selectedFood==item) return 1;
                e->selectedFood=static_cast<uint8_t>(item);
            }
            break;
        }
        default: return 0;
    }
    e->samples-=cost;
    e->lastTouch=e->now;
    e->dirty=e->urgent=true;
    return 1;
}
