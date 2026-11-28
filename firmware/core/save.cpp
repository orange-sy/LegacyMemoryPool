#include "engine.h"
#include "layout.h"
#include "fish_db.h"
#include "tank.h"
#include "benthic.h"

namespace {
constexpr unsigned bytes = HQ_SAVE_BYTES;
constexpr uint32_t magic = 0x56535148; // HQSV
constexpr unsigned feederVersion = 7, identityVersion = 8, careVersion = 9, atlasVersion = 10, layoutVersion = 11;
constexpr unsigned schoolSlots = 4 * HQ_FISH;
constexpr unsigned recordBytes = 12;
constexpr unsigned identityBytes=519+recordBytes*(schoolSlots+HQ_POINTERS)+7;
constexpr unsigned individualCount=schoolSlots+HQ_POINTERS;
constexpr unsigned careBytes=identityBytes+2*individualCount+8+12+16+24+8+2;
constexpr unsigned cardBytes=(6*HQ_SPECIES+7)/8;
constexpr unsigned atlasBytes=careBytes+4+(cardBytes-12)+4*(HQ_SPECIES-16);
static_assert(bytes==atlasBytes+sizeof(HqEngine::layouts),"v11 regional equipment layouts");

struct Writer {
    uint8_t *p;
    void u8(unsigned value) { *p++ = value; }
    void u16(unsigned value) { u8(value); u8(value >> 8); }
    void u32(uint32_t value) { u16(value); u16(value >> 16); }
};
struct Reader {
    const uint8_t *p;
    unsigned u8() { return *p++; }
    unsigned u16() { const unsigned first = u8(); return first | (u8() << 8); }
    uint32_t u32() { const uint32_t first = u16(); return first | (uint32_t(u16()) << 16); }
};

void writeIndividual(Writer &w, const hq::Individual &fish) {
    w.u32(fish.id); w.u32(fish.growth); w.u8(fish.species);
    w.u8(fish.variant); w.u8(fish.shiny); w.u8(fish.trait);
}
hq::Individual readIndividual(Reader &r) {
    hq::Individual fish{};
    fish.id=r.u32(); fish.growth=r.u32(); fish.species=r.u8();
    fish.variant=r.u8(); fish.shiny=r.u8(); fish.trait=r.u8();
    return fish;
}
// The saved occupancy byte duplicates the species of its individual record.
// Keep the old IDs byte-for-byte and assign spare zero-low-nibble codes to new species.
unsigned packedSchool(unsigned entry) {
    if(!entry) return 0;
    const unsigned species=hq::schoolSpecies(entry);
    if(species<15) return ((entry>>5)<<4)|(species+1);
    return species==15 ? 0xf0 : (species-15)<<4;
}
bool validateIndividuals(Reader records, const uint16_t school[4][HQ_FISH],
                         uint32_t nextId, unsigned seen, unsigned recall, const uint8_t *care,unsigned speciesCount) {
    if(!nextId || seen>>speciesCount || recall>HQ_POINTERS) return false;
    for(unsigned i=0;i<schoolSlots+HQ_POINTERS;i++){
        Reader current{records.p+i*recordBytes};
        const auto fish=readIndividual(current);
        const unsigned satiety=care ? care[2*i] : 0;
        const unsigned trust=care ? care[2*i+1] : 0;
        if(satiety>100 || trust>100 || (!fish.id && (satiety || trust))) return false;
        const unsigned cached=i<schoolSlots ? school[i/HQ_FISH][i%HQ_FISH] : 0;
        if(!fish.id){
            if(cached || (recall && i==schoolSlots+recall-1) || fish.growth || fish.species ||
               fish.variant || fish.shiny || fish.trait) return false;
            continue;
        }
        if(fish.id>=nextId || fish.growth>hq::adultGrowth || fish.species>=speciesCount ||
           fish.variant>=3 || fish.shiny>1 || fish.trait>=16) return false;
        if(i<schoolSlots && (cached!=hq::schoolEntry(fish.species,fish.trait))) return false;
        if(i>=schoolSlots && fish.growth!=hq::adultGrowth) return false;
        Reader previous=records;
        for(unsigned j=0;j<i;j++){
            const auto other=readIndividual(previous);
            if(other.id!=fish.id) continue;
            if(i<schoolSlots || j>=schoolSlots || fish.species!=other.species ||
               fish.growth!=other.growth || fish.trait!=other.trait || fish.shiny!=other.shiny ||
               fish.variant!=other.variant || (care && (satiety!=care[2*j] || trust!=care[2*j+1]))) return false;
        }
    }
    return true;
}

uint32_t checksum(const uint8_t *data, unsigned length) {
    uint32_t crc = 0xffffffff;
    for (unsigned i = 0; i < length; ++i) {
        crc ^= data[i];
        for (unsigned bit = 0; bit < 8; ++bit) crc = (crc >> 1) ^ (crc & 1u ? 0xedb88320u : 0);
    }
    return ~crc;
}
void writeTank(Writer &w,const HqEngine &e) {
    const auto &t=e.tank;
    const auto *start=w.p;
    w.u32(0x394b4e54); // TNK9
    w.u8(t.research);w.u8(t.mute);w.u8(t.installed);
    w.u8(t.ruleEnabled);w.u8(t.ruleSpecies);w.u8(t.ruleRarity);w.u8(t.ruleShiny);w.u8(t.ruleTrait);
    w.u16(t.decorOwned);
    for(auto value:t.decor)w.u8(value);
    for(auto value:t.fed)w.u8(value);
    w.u8(t.storeTier);
    for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i)w.u8(e.individuals[0][i].favorite);
    for(const auto &fish:t.archive){writeIndividual(w,fish);w.u8(fish.satiety);w.u8(fish.trust);w.u8(fish.favorite);}
    for(const auto &preset:t.presets){
        w.u8(preset.groups);
        for(auto value:preset.decor)w.u8(value);
        w.u8(preset.installed);w.u8(preset.running);w.u8(preset.props);
        for(auto value:preset.layout)w.u8(value);
        for(auto id:preset.school)w.u32(id);
    }
    w.u8(t.fertilizerStock);w.u32(t.fertilizerRemainingMs);
    w.u16(t.achievementFlags);
    w.u16(t.achievementFlags>>16);
    w.u8(t.playOwned);w.u8(t.playActive);w.u8(t.ballDepth);
    for(const auto &preset:t.presets)w.u8(preset.playthings);
    w.u8(t.growthTech);w.u8(t.relicOwned);w.u8(t.relicActive);w.u8(t.filter);
    w.u8(t.shards);w.u8(t.shardMilestones);w.u32(t.incomeRemainder);w.u32(t.exchangeId);
    for(const auto &preset:t.presets)w.u8(preset.relics);
    w.u8(t.speechOwned);w.u8(t.speechActive);w.u8(t.speechHead);
    for(const auto index:t.speechRecent)w.u8(index);
    w.u8(t.benthicSeen);w.u8(t.benthicKept);
    for(const auto &a:t.benthic){
        w.u32(a.id);w.u32(a.growth);w.u32(a.remaining);
        w.u8(a.state);w.u8(a.satiety);w.u8(a.trust);w.u8(a.meals);
    }
    w.u32(t.appetiteElapsedMs);w.u32(t.rationElapsedMs);w.u32(t.offlineAt);w.u8(t.offlineTier);
    w.u32(checksum(start,hq::tankSaveBytes-bytes-4));
}
struct TankHeader {
    uint16_t decorOwned;
    uint8_t research,mute,installed,ruleEnabled,ruleSpecies,ruleRarity,ruleShiny,ruleTrait;
    uint8_t decor[HQ_TANK_POSITIONS],fed[HQ_TANK_VISITORS],storeTier,favorites[HQ_TANK_RESIDENTS];
};
TankHeader readTankHeader(Reader &r){
    TankHeader t{};
    t.research=r.u8();t.mute=r.u8();t.installed=r.u8();
    t.ruleEnabled=r.u8();t.ruleSpecies=r.u8();t.ruleRarity=r.u8();t.ruleShiny=r.u8();t.ruleTrait=r.u8();
    t.decorOwned=r.u16();
    for(auto &value:t.decor)value=r.u8();
    for(auto &value:t.fed)value=r.u8();
    t.storeTier=r.u8();
    for(auto &value:t.favorites)value=r.u8();
    return t;
}
hq::Individual readTankFish(Reader &r){
    auto fish=readIndividual(r);
    fish.satiety=r.u8();fish.trust=r.u8();fish.favorite=r.u8();
    return fish;
}
hq::TankPresetData readTankPreset(Reader &r){
    hq::TankPresetData preset{};
    preset.groups=r.u8();
    for(auto &value:preset.decor)value=r.u8();
    preset.installed=r.u8();preset.running=r.u8();preset.props=r.u8();
    for(auto &value:preset.layout)value=r.u8();
    for(auto &id:preset.school)id=r.u32();
    return preset;
}
bool validTank(const uint8_t *start,unsigned tankBytes,uint32_t nextId,unsigned owned,unsigned active,Reader residents) {
    const bool hasOffline=tankBytes==hq::tankSaveBytes;
    const bool hasBenthic=hasOffline || tankBytes==hq::tankBenthicSaveBytes;
    const bool hasSpeech=hasBenthic || tankBytes==hq::tankSpeechSaveBytes;
    const bool hasProgress=hasSpeech || tankBytes==hq::tankProgressSaveBytes;
    const bool hasPlaythings=hasProgress || tankBytes==hq::tankPlaySaveBytes;
    const bool hasAchievements=hasPlaythings || tankBytes==hq::tankMedalSaveBytes;
    const bool hasFertilizer=hasAchievements || tankBytes==hq::tankFertilizerSaveBytes;
    const unsigned hashed=tankBytes-bytes-4;
    Reader r{start},tail{start+hashed};
    const uint32_t expectedMagic=hasOffline?0x394b4e54:hasBenthic?0x384b4e54:hasSpeech?0x374b4e54:hasProgress?0x364b4e54:hasPlaythings?0x354b4e54:hasAchievements?0x344b4e54:hasFertilizer?0x334b4e54:0x324b4e54;
    if(tail.u32()!=checksum(start,hashed) || r.u32()!=expectedMagic)return false;
    const auto t=readTankHeader(r);
    if(t.research>15 || t.mute>1 || t.ruleEnabled>1 || t.ruleRarity>3 || t.ruleShiny>1 ||
        (t.ruleSpecies>=HQ_SPECIES && t.ruleSpecies!=255) || (t.ruleTrait>4 && t.ruleTrait!=255) ||
        t.decorOwned>>HQ_TANK_DECORS || t.storeTier>=4 || (t.installed&~owned) || (active&~t.installed))return false;
    for(auto value:t.favorites)if(value>1)return false;
    for(unsigned i=0;i<HQ_TANK_POSITIONS;++i){
        const unsigned value=t.decor[i];
        if(!hq::tankDecorFits(i,value) || !(t.decorOwned&(1u<<value)))return false;
    }
    const auto *archive=r.p;
    for(unsigned i=0;i<HQ_TANK_STORE;++i){
        const auto fish=readTankFish(r);
        if(fish.growth>hq::adultGrowth || fish.species>=HQ_SPECIES || fish.variant>=3 ||
           fish.shiny>1 || fish.trait>=16 || fish.satiety>100 || fish.trust>100 || fish.favorite>1)return false;
        if(!fish.id)continue;
        if(i>=hq::tankCapacity(t.storeTier) || fish.id>=nextId)return false;
        for(unsigned j=0;j<i;++j){
            Reader other{archive+j*hq::tankArchiveRecordBytes};
            if(other.u32()==fish.id)return false;
        }
        for(unsigned j=0;j<HQ_TANK_FISH;++j){
            Reader entry{residents.p+j*recordBytes};
            if(entry.u32()==fish.id && (j<HQ_TANK_RESIDENTS || t.fed[j-HQ_TANK_RESIDENTS]!=255))return false;
        }
    }
    for(unsigned j=0;j<HQ_TANK_PRESETS;++j){
        const auto preset=readTankPreset(r);
        if(preset.groups>7)return false;
        for(unsigned i=0;i<HQ_TANK_POSITIONS;++i){
            const unsigned value=preset.decor[i];
            if((preset.groups&1) && (!hq::tankDecorFits(i,value) || !(t.decorOwned&(1u<<value))))return false;
        }
        if((preset.running&~preset.installed) || preset.props>>HQ_PROPS)return false;
        for(unsigned i=0;i<6;++i){
            const unsigned code=preset.layout[i];
            if((preset.groups&4) && !hq::validLayout(i,code&7,1+(code>>3)))return false;
        }
    }
    if(hasFertilizer && (r.u8()>hq::fertilizerStockLimit || r.u32()>hq::fertilizerDurationMs))return false;
    if(hasAchievements && (r.u16()&~(hasPlaythings ? hq::tankAchievementMask : 0x3fff)))return false;
    if(hasPlaythings){
        if(r.u16()&~(hq::tankAchievementMask>>16))return false;
        const unsigned ownedPlay=r.u8(),activePlay=r.u8(),depth=r.u8();
        if(ownedPlay>7 || (activePlay&~hq::playStateMask) || ((activePlay&7)&~ownedPlay) ||
           ((activePlay>>4)&~(activePlay&7)) || depth>2)return false;
        for(unsigned i=0;i<HQ_TANK_PRESETS;++i){
            const unsigned preset=r.u8();
            if(((preset&7)&~ownedPlay) || ((preset>>3)&3)>2 || (preset&128) ||
               (((preset&hq::pausedPlayMask)>>4)&~(preset&7)))return false;
        }
    }
    if(hasProgress){
        const unsigned growth=r.u8(),ownedRelics=r.u8(),activeRelics=r.u8(),filter=r.u8();
        const unsigned shards=r.u8(),milestones=r.u8(),remainder=r.u32(),exchange=r.u32();
        if(growth>>hq::OfflineSampling || (activeRelics&~ownedRelics) || filter>4 || shards>13 || milestones>6 ||
           remainder>=hq::incomeUnit || (exchange && (exchange>=nextId || !(growth&(1u<<hq::AlienRelay)))))return false;
        for(unsigned i=0;i<HQ_TANK_PRESETS;++i)if(r.u8()&~ownedRelics)return false;
    }
    if(hasSpeech){
        const unsigned owned=r.u8(),active=r.u8();
        if(owned>>hq::speechPackCount || (active&~owned) || r.u8()>=16)return false;
        for(unsigned i=0;i<16;++i)if(r.u8()>hq::tankSpeechLines)return false;
    }
    if(hasBenthic){
        const unsigned seen=r.u8(),kept=r.u8();
        if((seen>>hq::benthicCount) || (kept&~seen))return false;
        uint32_t seenIds[hq::benthicCount]={};
        for(unsigned i=0;i<hq::benthicCount;++i){
            const auto id=r.u32(),growth=r.u32(),remaining=r.u32();
            const unsigned state=r.u8(),satiety=r.u8(),trust=r.u8(),meals=r.u8();
            if(state>hq::BenthicResident || growth>hq::adultGrowth || satiety>100 || trust>100 ||
               remaining>hq::benthicVisitMs || (state==hq::BenthicAbsent && (id || growth || satiety || trust || meals)))return false;
            if(state==hq::BenthicAbsent)continue;
            if(!id || id>=nextId || !(seen&(1u<<i)) ||
               (state==hq::BenthicResident && (remaining || !meals || !(kept&(1u<<i)))))return false;
            for(unsigned j=0;j<i;++j)if(id==seenIds[j])return false;
            for(unsigned j=0;j<individualCount;++j){
                Reader fish{residents.p+j*recordBytes};
                if(fish.u32()==id)return false;
            }
            for(unsigned j=0;j<HQ_TANK_STORE;++j){
                Reader fish{archive+j*hq::tankArchiveRecordBytes};
                if(fish.u32()==id)return false;
            }
            seenIds[i]=id;
        }
    }
    if(hasOffline){
        const auto appetite=r.u32(),ration=r.u32(),epoch=r.u32();
        if(appetite>=hq::tankAppetitePeriodMs || ration>=hq::tankRationPeriodMs || (epoch && epoch<hq::firstWallEpoch) || r.u8()>hq::offlineTierCount)return false;
    }
    return true;
}
void restoreTank(const uint8_t *start,unsigned tankBytes,HqEngine &e){
    Reader r{start+4};
    const auto h=readTankHeader(r);
    auto &t=e.tank;
    // An empty record in an initialized roster represents a vacant resident seat.
    t.rosterRestored=e.nextFishId>1;
    t.research=h.research;t.mute=h.mute;t.installed=h.installed;t.decorOwned=h.decorOwned;
    t.ruleEnabled=h.ruleEnabled;t.ruleSpecies=h.ruleSpecies;t.ruleRarity=h.ruleRarity;
    t.ruleShiny=h.ruleShiny;t.ruleTrait=h.ruleTrait;t.storeTier=h.storeTier;
    for(unsigned i=0;i<HQ_TANK_POSITIONS;++i)t.decor[i]=h.decor[i];
    for(unsigned i=0;i<HQ_TANK_VISITORS;++i)t.fed[i]=h.fed[i];
    for(unsigned i=0;i<HQ_TANK_RESIDENTS;++i)e.individuals[0][i].favorite=h.favorites[i];
    for(auto &fish:t.archive)fish=readTankFish(r);
    for(auto &preset:t.presets)preset=readTankPreset(r);
    if(tankBytes>=hq::tankFertilizerSaveBytes){
        t.fertilizerStock=r.u8();
        t.fertilizerRemainingMs=r.u32();
    } else {
        t.fertilizerStock=0;
        t.fertilizerRemainingMs=0;
    }
    t.achievementFlags=tankBytes>=hq::tankMedalSaveBytes?r.u16():0;
    if(tankBytes>=hq::tankPlaySaveBytes){
        t.achievementFlags|=uint32_t(r.u16())<<16;
        t.playOwned=r.u8();t.playActive=r.u8();t.ballDepth=r.u8();
        for(auto &preset:t.presets)preset.playthings=r.u8();
    }else t.playOwned=t.playActive=0,t.ballDepth=1;
    if(tankBytes>=hq::tankProgressSaveBytes){
        t.growthTech=r.u8();t.relicOwned=r.u8();t.relicActive=r.u8();t.filter=r.u8();
        t.shards=r.u8();t.shardMilestones=r.u8();t.incomeRemainder=r.u32();t.exchangeId=r.u32();
        for(auto &preset:t.presets)preset.relics=r.u8();
    }else{
        // Keep the existing roster and its visitor capacity on an upgrade.
        t.growthTech=15;t.relicOwned=t.relicActive=t.filter=t.shards=t.shardMilestones=0;
        t.incomeRemainder=t.exchangeId=0;
    }
    if(tankBytes>=hq::tankSpeechSaveBytes){
        t.speechOwned=r.u8();t.speechActive=r.u8();t.speechHead=r.u8();
        for(auto &index:t.speechRecent)index=r.u8();
    }else{
        t.speechOwned=t.speechActive=t.speechHead=0;
        for(auto &index:t.speechRecent)index=0;
    }
    t.benthicSeen=t.benthicKept=0;
    for(unsigned i=0;i<hq::benthicCount;++i){
        t.benthic[i]={};
        t.benthic[i].remaining=hq::benthicInterval(i);
    }
    if(tankBytes>=hq::tankBenthicSaveBytes){
        t.benthicSeen=r.u8();t.benthicKept=r.u8();
        for(auto &a:t.benthic){
            a.id=r.u32();a.growth=r.u32();a.remaining=r.u32();
            a.state=r.u8();a.satiety=r.u8();a.trust=r.u8();a.meals=r.u8();
        }
    }
    t.appetiteElapsedMs=t.rationElapsedMs=t.offlineAt=0;
    t.offlineTier=0;
    if(tankBytes==hq::tankSaveBytes){
        t.appetiteElapsedMs=r.u32();t.rationElapsedMs=r.u32();t.offlineAt=r.u32();t.offlineTier=r.u8();
    }
}
}

size_t hq_save(const HqEngine *e, void *data, size_t capacity) {
    const unsigned total=e->tank.enabled ? hq::tankSaveBytes : bytes;
    if (!data || capacity < total) return total;
    auto *buffer = static_cast<uint8_t *>(data);
    Writer w{buffer};
    w.u32(magic); w.u16(layoutVersion); w.u16(bytes);
    w.u32(e->samples); w.u32(e->tech); w.u16(e->discovered);
    w.u8(e->region); w.u8(e->beacons[0]); w.u8(e->beacons[1]); w.u8(e->eventCount);
    w.u16(e->settings.night_start); w.u16(e->settings.night_end);
    w.u8(e->settings.night_enabled); w.u8(e->settings.auto_sleep);
    w.u8(e->settings.volume | (e->sensorDisabled << 4)); w.u8(e->settings.form);
    // Preserve the offset of every field from the twelve-species format.
    auto writeStudy=[&](float value){
        constexpr unsigned stageCeilings[] = {0,3999,7999,10000};
        unsigned rounded=static_cast<unsigned>(value*100.f+.5f);
        unsigned limit=value>=80.f && value<100.f ? 9999 : stageCeilings[hq::form(value)];
        w.u16(rounded<limit?rounded:limit);
    };
    for(unsigned i=0;i<12;i++)writeStudy(e->dex[i]);
    for (unsigned i = 0; i < HQ_EVENTS; ++i) {
        HqEvent event{};
        if (i < e->eventCount) hq_event(e, e->eventCount - 1 - i, &event);
        w.u32(event.time); w.u8(event.species); w.u8(event.region); w.u8(event.kind); w.u8(event.form);
    }
    w.u8(e->lesson); w.u32(e->serial);
    for(unsigned i=0;i<12;i++)w.u16(e->meals[i]);
    for (const auto &water:e->school) for(auto fish:water) w.u8(packedSchool(fish));
    w.u8(e->shopOwned); w.u8(e->shopActive); w.u8(e->pendingInviteMask); w.u8(e->inviteSlot); w.u32(e->lastInviteToken);
    for(const auto &water:e->individuals) for(const auto &fish:water) writeIndividual(w,fish);
    for(const auto &fish:e->pointers) writeIndividual(w,fish);
    w.u32(e->nextFishId); w.u16(e->shinySeen); w.u8(e->recallIndex);
    for(const auto &water:e->individuals) for(const auto &fish:water){w.u8(fish.satiety); w.u8(fish.trust);}
    for(const auto &fish:e->pointers){w.u8(fish.satiety); w.u8(fish.trust);}
    w.u8(e->regionPass); w.u8(e->propOwned); w.u8(e->propActive); w.u8(e->selectedFood);
    for(auto stock:e->foodStock)w.u8(stock);
    for(unsigned i=0;i<12;i++)w.u8(e->cardSeen[i]);
    for(unsigned i=12;i<16;i++)writeStudy(e->dex[i]);
    for(unsigned i=12;i<16;i++)w.u16(e->meals[i]);
    for(const auto &zone:e->grass)for(auto grass:zone)w.u8(grass);
    for(auto remainder:e->grassRemainder)w.u16(remainder);
    w.u16(e->rationRemainderMs);
    w.u16(e->discovered>>16); w.u16(e->shinySeen>>16);
    for(unsigned i=12;i<cardBytes;i++)w.u8(e->cardSeen[i]);
    for(unsigned i=16;i<HQ_SPECIES;i++)writeStudy(e->dex[i]);
    for(unsigned i=16;i<HQ_SPECIES;i++)w.u16(e->meals[i]);
    for(unsigned zone=0;zone<4;++zone){
        const auto &layout=e->layouts[zone];
        w.u8(zone==e->region ? e->shopActive : layout[0]);
        w.u8(zone==e->region ? e->propActive : layout[1]);
        for(unsigned i=2;i<8;++i)w.u8(layout[i]);
    }
    w.u32(checksum(buffer, bytes - 4));
    if(e->tank.enabled)writeTank(w,*e);
    return total;
}

int hq_restore(HqEngine *e, const void *data, size_t size) {
    const unsigned tankBytes=static_cast<unsigned>(size);
    const bool singleTank=size==hq::tankSaveBytes || size==hq::tankBenthicSaveBytes || size==hq::tankSpeechSaveBytes || size==hq::tankProgressSaveBytes || size==hq::tankPlaySaveBytes || size==hq::tankMedalSaveBytes ||
        size==hq::tankFertilizerSaveBytes || size==hq::tankPreviousSaveBytes;
    if(singleTank!=e->tank.enabled)return 0;
    if(singleTank)size=bytes;
    if (!data || (size != bytes && size != atlasBytes && size != careBytes && size != identityBytes && size != 519 && size != 511 && size != 495 && size != 447 && size != 442) || e->started) return 0;
    const auto *buffer = static_cast<const uint8_t *>(data);
    Reader r{buffer}, tail{buffer + size - 4};
    if (tail.u32() != checksum(buffer, size - 4) || r.u32() != magic) return 0;
    const unsigned fileVersion = r.u16();
    if (r.u16() != size || (size == 442 && fileVersion != 1) ||
        (size == 447 && fileVersion != 2) || (size == 495 && fileVersion != 3 && fileVersion != 4) || (size == 511 && fileVersion != 5) || (size == 519 && fileVersion != 6 && fileVersion != feederVersion) || (size == identityBytes && fileVersion != identityVersion) || (size == careBytes && fileVersion != careVersion) || (size == atlasBytes && fileVersion != atlasVersion) || (size == bytes && fileVersion != layoutVersion)) return 0;
    const unsigned speciesCount=fileVersion>=atlasVersion?unsigned(HQ_SPECIES):fileVersion>=careVersion?16u:12u;
    const auto samples = r.u32(), tech = r.u32();
    unsigned discovery = r.u16();
    const unsigned region = r.u8(), b0 = r.u8(), b1 = r.u8(), count = r.u8();
    HqSettings s{};
    s.night_start = r.u16(); s.night_end = r.u16();
    s.night_enabled = r.u8(); s.auto_sleep = r.u8(); s.volume = r.u8(); s.form = r.u8();
    unsigned sensorDisabled = 0;
    if (fileVersion >= 4) {
        sensorDisabled = s.volume >> 4;
        if (sensorDisabled > HQ_SENSOR_MASK) return 0;
        s.volume &= 15;
    }
    constexpr unsigned nodes = sizeof(hq::costs) / sizeof(hq::costs[0]);
    if (tech >> (fileVersion<identityVersion ? 9u : fileVersion==identityVersion ? 12u : nodes) || discovery >> speciesCount || region > 3 || b0 > 4 || b1 > 4 ||
        (b0 && !(tech & (1u << 4))) || (b1 && !(tech & (1u << 5))) || (b0 && b0 == b1) ||
        count > HQ_EVENTS || s.night_start >= 1440 || s.night_end >= 1440 ||
        s.night_enabled > 1 || s.auto_sleep > 1 || s.volume > 2 || s.form > 3) return 0;
    for (unsigned i = 0; i < nodes; ++i) {
        const auto parent = hq::requiresNode[i];
        if ((tech & (1u << i)) && parent && !(tech & (1u << (parent - 1)))) return 0;
    }
    float dex[HQ_SPECIES]{};
    for (unsigned i=0;i<12;i++) {
        unsigned value = r.u16();
        if (value > 10000) return 0;
        dex[i] = value / 100.f;
    }
    HqEvent events[HQ_EVENTS];
    for (unsigned i = 0; i < HQ_EVENTS; ++i) {
        auto &event = events[i];
        event.time = r.u32(); event.species = r.u8(); event.region = r.u8();
        event.kind = r.u8(); event.form = r.u8();
        if (i < count && (event.species >= (event.kind == 4 ? nodes : speciesCount) || event.region > 3 ||
                          !event.kind || event.kind > 7 || !(event.form&15) || (event.form&15)>3 || (event.form>>4)>4)) return 0;
    }
    unsigned lesson = size==442 ? (discovery & (1u<<11) ? 7 : 0) : r.u8();
    auto serial = size==442 ? count : r.u32();
    if (lesson > 7 || serial < count) return 0;
    uint16_t meals[HQ_SPECIES]{};
    uint16_t school[4][HQ_FISH]{};
    if(fileVersion>=3){
        const unsigned slots = fileVersion < 5 ? 6u : unsigned(HQ_FISH);
        for(unsigned i=0;i<12;i++)meals[i]=r.u16();
        for(unsigned zone=0;zone<4;zone++)for(unsigned slot=0;slot<slots;slot++){
            auto &entry=school[zone][slot];
            entry=r.u8();
            if(!entry)continue;
            const unsigned code=entry;
            const unsigned species=(code&15) ? (code&15)-1 : code==0xf0 ? 15 : 15+(code>>4);
            if(species>=speciesCount || (!singleTank && hq::fish_db[species].region!=zone))return 0;
            entry=hq::schoolEntry(species,code>>4);
        }
    }
    unsigned owned=0,active=0,pending=0,slot=0;
    uint32_t token=0;
    if(fileVersion>=6){
        owned=r.u8(); active=r.u8(); pending=r.u8(); slot=r.u8(); token=r.u32();
        const unsigned allowedItems=fileVersion>=identityVersion ? unsigned(HQ_SHOP_ITEMS) : fileVersion>=feederVersion ? 7u : unsigned(HQ_FEEDER_ITEM);
        if(owned>=(1u<<allowedItems) || (active & ~owned) || pending>=16 || (pending & (pending-1)) ||
           (!pending && slot) || (pending && !(discovery & (1u<<11))) || slot>HQ_FISH) return 0;
        if(slot){
            unsigned zone=0;
            while(!(pending & (1u<<zone))) ++zone;
            constexpr unsigned sizes[]={7,6,8,6};
            if(slot>sizes[zone]+((tech>>1)&1)+((tech>>2)&1) || (!zone && slot<=2) || !school[zone][slot-1]) return 0;
        }
    }
    Reader records=r;
    uint32_t nextId=1;
    unsigned seen=0, recall=0, selectedFood=0, propOwned=0, propActive=0;
    unsigned regionPass=(discovery & (1u<<11)) ? 15 : 1;
    uint8_t foodStock[4]={static_cast<uint8_t>(hq::initialRations()),0,0,0},cards[cardBytes]{},grass[4][6];
    for(auto &zone:grass)for(auto &clump:zone)clump=55;
    uint16_t grassRemainder[4]{},rationRemainder=0;
    const uint8_t *care=nullptr;
    if(fileVersion>=identityVersion){
        r.p+=recordBytes*(schoolSlots+HQ_POINTERS);
        nextId=r.u32(); seen=r.u16(); recall=r.u8();
        if(fileVersion>=careVersion){
            care=r.p;
            r.p+=2*individualCount;
            regionPass=r.u8(); propOwned=r.u8(); propActive=r.u8(); selectedFood=r.u8();
            for(auto &stock:foodStock)stock=r.u8();
            const bool ordered=regionPass==1 || regionPass==3 || regionPass==7 || regionPass==15;
            if(!ordered || !(regionPass & (1u<<region)) || (pending & ~regionPass) || (propOwned>>3) ||
               (propActive & ~propOwned) || selectedFood>=4 ||
               (selectedFood && !foodStock[selectedFood])) return 0;
            for(auto stock:foodStock)if(stock>240)return 0;
            for(unsigned i=0;i<12;i++)cards[i]=r.u8();
            for(unsigned i=12;i<16;i++){
                unsigned value=r.u16();if(value>10000)return 0;dex[i]=value/100.f;
            }
            for(unsigned i=12;i<16;i++)meals[i]=r.u16();
            for(auto &zone:grass)for(auto &clump:zone){clump=r.u8();if(clump>100)return 0;}
            for(auto &v:grassRemainder){v=r.u16();if(v>=8000)return 0;}
            rationRemainder=r.u16();if(rationRemainder>=60000)return 0;
            if(fileVersion>=atlasVersion){
                discovery|=r.u16()<<16;
                seen|=r.u16()<<16;
                if(discovery>>speciesCount || seen>>speciesCount)return 0;
                for(unsigned i=12;i<cardBytes;i++)cards[i]=r.u8();
                for(unsigned i=16;i<speciesCount;i++){
                    unsigned value=r.u16();if(value>10000)return 0;dex[i]=value/100.f;
                }
                for(unsigned i=16;i<speciesCount;i++)meals[i]=r.u16();
            }
            for(unsigned bit=0;bit<speciesCount*6;bit++){
                if(!(cards[bit/8] & (1u<<(bit%8))))continue;
                const unsigned species=1u<<(bit/6);
                if(!(discovery&species) || (bit%6>=3 && !(seen&species)))return 0;
            }
        }
        Reader occupants=records;
        for(auto &water:school)for(auto &entry:water){
            const auto fish=readIndividual(occupants);
            if(entry && hq::schoolSpecies(entry)>=15)
                entry=hq::schoolEntry(hq::schoolSpecies(entry),fish.trait);
        }
        if(!validateIndividuals(records,school,nextId,seen,recall,care,speciesCount)) return 0;
        if(singleTank && (region || recall || !validTank(buffer+bytes,tankBytes,nextId,owned,active,records)))return 0;
        if(recall){
            Reader entry{records.p+recordBytes*(schoolSlots+recall-1)};
            const auto fish=readIndividual(entry);
            const unsigned zone=hq::fish_db[fish.species].region;
            if(pending!=(1u<<zone))return 0;
            for(unsigned i=0;i<HQ_FISH;i++){
                Reader candidate{records.p+recordBytes*(zone*HQ_FISH+i)};
                if((readIndividual(candidate).id==fish.id)!=(slot==i+1))return 0;
            }
        }
    } else if(fileVersion<3){
        // Versions 1 and 2 have a discovery ledger but no cached school.
        for(unsigned i=0;i<2;i++) if(discovery & (1u<<i)) school[0][i]=static_cast<uint8_t>(i+1);
    }
    uint8_t layouts[4][8];
    for(auto &layout:layouts){
        layout[0]=static_cast<uint8_t>(active);
        layout[1]=static_cast<uint8_t>(propActive);
        for(unsigned i=2;i<8;++i)layout[i]=8; // Original position, medium strength.
        if(fileVersion<layoutVersion)continue;
        for(auto &field:layout)field=r.u8();
        if((layout[0] & ~owned) || (layout[1] & ~propOwned))return 0;
        for(unsigned object=0;object<6;++object){
            const unsigned code=layout[2+object];
            if(!hq::validLayout(object,code&7,1+(code>>3)))return 0;
        }
    }
    if(layouts[region][0]!=active || layouts[region][1]!=propActive)return 0;
    for(unsigned zone=0;zone<4;zone++) for(unsigned i=0;i<HQ_FISH;i++){
        auto &fish=e->individuals[zone][i];
        if(fileVersion>=identityVersion) fish=readIndividual(records);
        else {
            fish={};
            if(const unsigned cached=school[zone][i]){
                fish.id=nextId++; fish.growth=hq::adultGrowth; fish.species=hq::schoolSpecies(cached);
                fish.trait=cached>>5; fish.variant=fish.trait%3;
            }
        }
    }
    for(auto &fish:e->pointers) fish=fileVersion>=identityVersion ? readIndividual(records) : hq::Individual{};
    if(care){
        for(auto &water:e->individuals) for(auto &fish:water){fish.satiety=*care++;fish.trust=*care++;}
        for(auto &fish:e->pointers){fish.satiety=*care++;fish.trust=*care++;}
    }
    if(fileVersion==identityVersion){
        // Old archives recorded species discoveries, but not each visitor's colour.
        auto record=[&](const hq::Individual &fish){
            if(!fish.id || !(discovery&(1u<<fish.species)) || (fish.shiny && !(seen&(1u<<fish.species))))return;
            unsigned bit=6*fish.species+3*fish.shiny+fish.variant;
            cards[bit/8]|=static_cast<uint8_t>(1u<<(bit%8));
        };
        for(const auto &fish:e->pointers)record(fish);
        for(unsigned i=0;i<2;i++)if(e->individuals[0][i].species==i)record(e->individuals[0][i]);
    }
    for(unsigned i=0;i<cardBytes;i++)e->cardSeen[i]=cards[i];
    for(unsigned z=0;z<4;z++){
        for(unsigned c=0;c<6;c++)e->grass[z][c]=grass[z][c];
        e->grassRemainder[z]=grassRemainder[z];
    }
    e->rationRemainderMs=rationRemainder;
    e->selectedFood=selectedFood; e->regionPass=regionPass;
    e->propOwned=propOwned; e->propActive=propActive;
    for(unsigned i=0;i<4;i++)e->foodStock[i]=foodStock[i];
    e->nextFishId=nextId; e->shinySeen=seen; e->recallIndex=recall;
    for(unsigned z=0;z<4;++z)
        for(unsigned k=0;k<8;++k)e->layouts[z][k]=layouts[z][k];
    e->shopOwned=owned;e->shopActive=active;e->pendingInviteMask=pending;e->inviteSlot=slot;e->lastInviteToken=token;
    for(unsigned i=0;i<HQ_SPECIES;i++)e->meals[i]=meals[i];
    for(unsigned z=0;z<4;z++)for(unsigned i=0;i<HQ_FISH;i++)e->school[z][i]=school[z][i];
    e->lesson = lesson; e->serial = serial;
    e->samples = samples; e->tech = tech; e->discovered = discovery; e->region = (discovery & (1u<<11)) ? region : 0;
    e->beacons[0] = b0; e->beacons[1] = b1;
    e->sensorDisabled = static_cast<uint8_t>(sensorDisabled);
    e->settings = s; e->eventCount = count; e->eventHead = count % HQ_EVENTS;
    if(singleTank)restoreTank(buffer+bytes,tankBytes,*e);
    for (unsigned i = 0; i < HQ_EVENTS; ++i) e->events[i] = events[i];
    if(singleTank && tankBytes<hq::tankMedalSaveBytes){
        for(unsigned i=0;i<count;++i)e->tank.achievementFlags|=1u<<(events[i].kind-1);
        if(e->discovered)e->tank.achievementFlags|=1u;
        if(e->lesson&3)e->tank.achievementFlags|=1u<<2;
        if(e->tech)e->tank.achievementFlags|=1u<<3;
        for(auto meals:e->meals){
            if(meals>=1)e->tank.achievementFlags|=1u<<4;
            if(meals>=10)e->tank.achievementFlags|=1u<<5;
            if(meals>=50)e->tank.achievementFlags|=1u<<6;
        }
        for(const auto &fish:e->tank.archive)if(fish.id)e->tank.achievementFlags|=1u<<hq::AdoptionAchievement;
        if(e->tank.fertilizerRemainingMs)e->tank.achievementFlags|=1u<<hq::FertilizerAchievement;
    }
    for (unsigned i = 0; i < HQ_SPECIES; ++i) e->dex[i] = dex[i];
    return 1;
}

int hq_save_due(const HqEngine *e) {
    return e->dirty && (e->urgent || e->now - e->lastSave >= 600000u);
}
void hq_saved(HqEngine *e) {
    e->lastSave = e->now;
    e->dirty = e->urgent = false;
}
