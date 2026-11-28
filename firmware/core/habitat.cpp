#include "engine.h"
#include "habitat.h"
#include "local_environment.h"
#include "habitat_db.h"
#include "layout.h"
#include "tank.h"

namespace hq {
static_assert(sizeof(speciesTargets)/sizeof(*speciesTargets)==HQ_SPECIES &&
              sizeof(temperatureBands)/sizeof(*temperatureBands)==HQ_SPECIES, "Habitat catalog and school capacity differ");
static_assert(sizeof(shopItems)/sizeof(*shopItems)==HQ_SHOP_ITEMS, "Shop schema and catalog differ");
static unsigned regionalLevel(const HqEngine &e,unsigned region,unsigned axis) {
    int level = waterDefaults[region][axis];
    const unsigned active=zoneEquipment(e,region);
    if (active) {
        for (unsigned i = 0; i < HQ_FEEDER_ITEM; ++i)
            if ((active & (1u << i)) && shopItems[i].axis == static_cast<int>(axis))
                level += shopItems[i].step;
    }
    return level < 0 ? 0 : level > 4 ? 4 : static_cast<unsigned>(level);
}

unsigned environmentLevel(const HqEngine &e,unsigned axis){return regionalLevel(e,e.region,axis);}
int regionalShift(const HqEngine &e,unsigned region,unsigned axis){
    return int(regionalLevel(e,region,axis))-waterDefaults[region][axis];
}
int environmentShift(const HqEngine &e, unsigned axis) {
    if (!e.shopActive) return 0;
    return static_cast<int>(environmentLevel(e, axis)) - waterDefaults[e.region][axis];
}

static unsigned fit(const HqEngine &e, unsigned species, uint32_t identity, int temperature, int light) {
    int preference[3];
    hq_fish_preferences(species, identity, preference);
    const int low = preference[0], high = preference[1];
    const int outside = temperature < low ? low - temperature : temperature > high ? temperature - high : 0;
    unsigned distance = 0;
    for (unsigned axis = 0; axis < 3; ++axis) {
        const int target = axis == 0 ? preference[2] : speciesTargets[species][axis];
        const int level=axis==0 ? light : static_cast<int>(environmentLevel(e,axis));
        const int delta=level-target;
        distance += delta < 0 ? -delta : delta;
    }
    const int score = 100 - 8 * static_cast<int>(distance) - 5 * outside;
    return score > 4 ? static_cast<unsigned>(score) : 4;
}

unsigned habitatFit(const HqEngine &e, unsigned species) {
    return fit(e,species,0,hq_water_temperature(&e),environmentLevel(e,0));
}

unsigned residencyFit(const HqEngine &e, unsigned species, uint32_t identity) {
    return fit(e,species,identity,hq_water_temperature(&e),environmentLevel(e,0));
}

unsigned localResidencyFit(const HqEngine &e,const Fish &fish) {
    auto local=localEnvironment(e,fish.x,fish.y);
    return fit(e,fish.species,fish.id,static_cast<int>(local.temperature+.5f),static_cast<int>(local.light+.5f));
}

unsigned habitatSelectionWeight(const HqEngine &e, unsigned species, unsigned baseWeight) {
    const unsigned match = habitatFit(e,species);
    const unsigned base = 25 + match;
    unsigned weight = baseWeight * base * base / 10000u;
    if (e.shopActive & (1u << HQ_FILTER_ITEM)) {
        const unsigned filter = 50 + match;
        weight = weight * filter * filter / 10000u;
    }
    return weight ? weight : 1;
}

unsigned completeArchives(const HqEngine &e) {
    unsigned count = 0;
    for (float progress:e.dex) if (progress>=100.f) ++count;
    return count;
}

void tickFeeder(HqEngine &e) {
    const unsigned interval=e.tank.enabled?tankAppetitePeriodMs:feederPeriodMs;
    if (!(e.shopActive & (1u << HQ_FEEDER_ITEM)) || e.now - e.lastFeederCheck < interval)
        return;
    // Start a fresh cycle, including after a suspended host resumes.
    e.lastFeederCheck = e.now;
    for (const auto &pellet : e.food) if (pellet.live) return;
    for (unsigned i = 0; i < e.count; ++i) {
        if (e.fish[i].arrived && !e.fish[i].leaving && (!e.tank.enabled || e.fish[i].satiety<70)) {
            dispenseFood(e, 0, e.tank.enabled?1:feederPortion);
            return;
        }
    }
}
}

int hq_shop(HqEngine *e, unsigned item, unsigned action) {
    if (!e || item >= HQ_SHOP_ITEMS || action > HQ_SHOP_OFF || !(e->discovered & (1u << 11)))
        return 0;
    const auto &entry = hq::shopItems[item];
    const unsigned bit = 1u << item;
    if (action == HQ_SHOP_BUY) {
        const unsigned price=entry.price*(e->tank.enabled?3u:1u);
        if (e->shopOwned & bit) return 1;
        if ((entry.parent && !hq::has(*e, entry.parent - 1)) || e->samples < price)
            return 0;
        if (entry.archives && hq::completeArchives(*e)<entry.archives) return 0;
        e->samples -= price;
        e->shopOwned |= bit;

    } else {
        return hq_equip_in_zone(e,e->region,0,item,action);
    }
    e->lastTouch = e->now;
    e->dirty = e->urgent = true;
    return 1;
}

int hq_fish_preferences(unsigned species, uint32_t identity, int out[3]) {
    if (species >= HQ_SPECIES || !out) return 0;
    const int warmth = identity ? static_cast<int>(identity % 3u) - 1 : 0;
    const unsigned bucket = (identity / 3u) % 4u;
    const int lightShift = !identity ? 0 : bucket == 0 ? -1 : bucket == 3 ? 1 : 0;
    const int light = hq::speciesTargets[species][0] + lightShift;
    out[0] = hq::temperatureBands[species][0] + warmth;
    out[1] = hq::temperatureBands[species][1] + warmth;
    out[2] = light < 0 ? 0 : light > 4 ? 4 : light;
    return 1;
}

int hq_water_temperature(const HqEngine *e) {
    int degrees = hq::zoneTemperatures[e->region];
    for (unsigned i = 0; i < HQ_SHOP_ITEMS; ++i)
        if (e->shopActive & (1u << i)) degrees += hq::shopHeat[i];
    return degrees;
}

void hq_habitat_status(const HqEngine *e, uint8_t out[6]) {
    out[0] = e->shopOwned;
    out[1] = e->shopActive;
    out[2] = e->pendingInviteMask | (e->inviteSlot ? e->pendingInviteMask << 4 : 0);
    for (unsigned axis = 0; axis < 3; ++axis)
        out[3 + axis] = static_cast<uint8_t>(hq::environmentLevel(*e, axis));
}
