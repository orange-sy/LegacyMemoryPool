#include "layout.h"
#include "local_environment.h"
#include "shop_models.h"
#include "social.h"
#include "tank.h"

namespace hq {
namespace {
constexpr unsigned movableEquipment[]={0,1,3};
}
bool validLayout(unsigned object,unsigned station,unsigned strength) {
    if(object>=6 || station>5 || strength<1 || strength>3) return false;
    if(object<3) return true;
    return strength==2 && (!station || (object==3 ? station<=3 : station>=4));
}
unsigned layoutStrength(const HqEngine &e,unsigned object) {
    return 1+(e.layouts[e.region][2+object]>>3);
}
Point regionAnchor(const HqEngine &e,unsigned region,unsigned object) {
    const unsigned station=e.layouts[region][2+object]&7;
    if (!station) return object<3 ? equipmentAnchor(movableEquipment[object]) : deviceAnchor(object-3);
    constexpr float xs[]={0,70,160,250,70,250};
    // A station has separate mounts so multiple pieces remain visible together.
    constexpr float offsets[]={-30,0,30,0,-22,22};
    const float x=xs[station]+offsets[object];
    const float y=object==3 ? 118.f : object>=4 ? 200.f : station>=4 ? 148.f : 50.f;
    return {x,y};
}
Point layoutAnchor(const HqEngine &e,unsigned object){return regionAnchor(e,e.region,object);}
Point regionSource(const HqEngine &e,unsigned region,unsigned object) {
    Point p=regionAnchor(e,region,object);
    if (e.layouts[region][2+object]&7) {
        if(object<3)p.y+=25;
    } else if(object==0) p.y+=59;
    else if(object==1){p.x+=46;p.y+=6;}
    else if(object==2) p.y+=64;
    return p;
}
Point layoutSource(const HqEngine &e,unsigned object){return regionSource(e,e.region,object);}
unsigned zoneEquipment(const HqEngine &e,unsigned zone) {
    return zone==e.region ? e.shopActive : e.layouts[zone][0];
}
void switchLayout(HqEngine &e,unsigned nextZone) {
    e.layouts[e.region][0]=e.shopActive;
    e.layouts[e.region][1]=e.propActive;
    const bool wasFeeding=(e.shopActive&(1u<<HQ_FEEDER_ITEM))!=0;
    e.shopActive=e.layouts[nextZone][0];
    e.propActive=e.layouts[nextZone][1];
    if(!wasFeeding || !(e.shopActive&(1u<<HQ_FEEDER_ITEM))) e.lastFeederCheck=e.now;
    e.region=static_cast<uint8_t>(nextZone);
}
}
void hq_layout_status(const HqEngine *e,unsigned zone,uint8_t out[HQ_LAYOUT_BYTES]) {
    if(!e || zone>=4 || !out)return;
    for(unsigned i=0;i<HQ_LAYOUT_BYTES;++i)out[i]=e->layouts[zone][i];
    if(zone==e->region){out[0]=e->shopActive;out[1]=e->propActive;}
}
int hq_configure_layout(HqEngine *e,unsigned zone,unsigned object,unsigned station,unsigned strength) {
    if(!hq_region_available(e,zone) || !hq::validLayout(object,station,strength))return 0;
    constexpr unsigned bits[]={1,2,8,1,2,4};
    if(!((object<3 ? e->shopOwned : e->propOwned)&bits[object]))return 0;
    auto &code=e->layouts[zone][2+object];
    const unsigned next=station|((strength-1)<<3);
    if(e->tank.enabled && (zone!=0 || !hq::tankLayoutAllowed(*e,object,next)))return 0;
    if(code==next)return 1;
    code=static_cast<uint8_t>(next);
    if(zone==e->region)hq::refreshEnvironmentZones(*e);
    e->dirty=e->urgent=true;
    return 1;
}
int hq_equip_in_zone(HqEngine *e,unsigned zone,unsigned category,unsigned item,unsigned action) {
    if(!hq_region_available(e,zone) || category>1 || item>=(category?unsigned(HQ_PROPS):unsigned(HQ_SHOP_ITEMS)) ||
       (action!=HQ_SHOP_ON && action!=HQ_SHOP_OFF))return 0;
    const unsigned bit=1u<<item;
    if(!((category?e->propOwned:e->shopOwned)&bit))return 0;
    auto &active=zone==e->region ? (category?e->propActive:e->shopActive) : e->layouts[zone][category];
    const bool enable=action==HQ_SHOP_ON;
    if(bool(active&bit)==enable)return 1;
    if(enable)active|=bit;else active&=~bit;
    if(zone==e->region){
        e->layouts[zone][category]=active;
        if(!category && item==HQ_FEEDER_ITEM)e->lastFeederCheck=e->now;
        hq::refreshEnvironmentZones(*e);
    }
    e->lastTouch=e->now;
    e->dirty=e->urgent=true;
    return 1;
}
