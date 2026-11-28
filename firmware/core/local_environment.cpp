#include "local_environment.h"
#include "habitat_db.h"
#include "layout.h"
#include "social.h"
#include "tank.h"

namespace hq {
namespace {
enum Action { Roam, Warmth, Cooling, Light, WeedShade, CaveShade, DimWater,
              SeekingCurrent, CalmWater, ComfortableCover, PreferredDepth };
float influence(float x,float y,Point center,float rx,float ry) {
    float dx=(x-center.x)/rx,dy=(y-center.y)/ry;
    return clamp(1-dx*dx-dy*dy,0,1);
}
Point cover(const HqEngine &e,unsigned clump){
    return regionalGrassField(e,e.region,clump).center;
}
float comfort(LocalEnvironment field,const int pref[3]){
    const float middle=(pref[0]+pref[1])*.5f;
    const float outside=field.temperature<pref[0]?pref[0]-field.temperature:
        field.temperature>pref[1]?field.temperature-pref[1]:0;
    return outside*1.4f+absolute(field.temperature-middle)*.37f+absolute(field.light-pref[2])*1.25f;
}
bool occupied(const HqEngine &e,const Fish &fish,Point place){
    for(unsigned i=0;i<e.count;i++){
        const Fish &other=e.fish[i];
        if(other.id!=fish.id && other.environmentAction && absolute(other.environmentTarget.x-place.x)<23 &&
           absolute(other.environmentTarget.y-place.y)<16)return true;
    }
    return false;
}
struct SiteCost {
    float thermal,light,flow,quiet,cover,depth;
    float total()const{return thermal+light+flow+quiet+cover+depth;}
};
SiteCost assess(const Fish &fish,const HabitatPreference &pref,LocalEnvironment field,TankAmenities amenities,float y){
    const float lo=pref.temperature[0],hi=pref.temperature[1];
    const float outside=field.temperature<lo?lo-field.temperature:field.temperature>hi?field.temperature-hi:0.f;
    return {outside*1.2f+absolute(field.temperature-(lo+hi)*.5f)*.21f,
        absolute(field.light-pref.temperature[2])*.70f,
        absolute(amenities.flow-pref.flow)*.031f,
        clamp(pref.quiet-amenities.quiet,0,100)*.041f,
        clamp(pref.comfort-amenities.comfort,0,100)*.043f,
        clamp(absolute(y-fish.depth)-20,0,160)*.022f};
}
SiteCost atSite(const HqEngine &e,const Fish &f,const HabitatPreference &pref,Point point){
    return assess(f,pref,localEnvironment(e,point.x,point.y),tankAmenities(e,point.x,point.y),point.y);
}
unsigned reasonAtSite(SiteCost before,SiteCost after,float priorTemp,float nextTemp){
    const float improvement[]={before.thermal-after.thermal,before.light-after.light,
        before.flow-after.flow,before.quiet-after.quiet,before.cover-after.cover,before.depth-after.depth};
    unsigned best=0;
    for(unsigned i=1;i<6;++i)if(improvement[i]>improvement[best])best=i;
    const unsigned actions[]={nextTemp>=priorTemp?Warmth:Cooling,Light,SeekingCurrent,CalmWater,ComfortableCover,PreferredDepth};
    return actions[best];
}
void chooseTankSite(HqEngine &e,Fish &f){
    const auto pref=habitatPreference(f);
    const Point here={f.x,f.y};
    const auto before=atSite(e,f,pref,here);
    const float preferred=clamp(f.depth,48,213);
    float best=before.total()-.48f;
    Point choice=here;
    SiteCost target=before;
    const float shift=float(int(f.id%5)-2)*9.f;
    auto offer=[&](Point point){
        point.x=clamp(point.x,20,299);
        point.y=clamp(point.y,clamp(preferred-42,48,200),clamp(preferred+38,62,215));
        if(f.species==7 || f.species==24)point.y=clamp(point.y,184,213);
        if(occupied(e,f,point))return;
        const auto cost=atSite(e,f,pref,point);
        const float score=cost.total()+.0028f*absolute(point.x-f.x)+.004f*absolute(point.y-f.y);
        if(score<best){best=score;choice=point;target=cost;}
    };
    offer({f.x,preferred});
    offer({83.f+shift,preferred+22});
    offer({230.f+shift,preferred+20});
    offer({156.f+shift,preferred-18});
    offer({35.f+shift,preferred-12});
    offer({283.f+shift,preferred-12});
    constexpr unsigned devices[]={0,1,3};
    for(unsigned item:devices)if(e.shopActive&(1u<<item)){
        auto point=localSource(e,item);
        point.x+=shift;
        offer(point);
    }
    if(choice.x!=here.x || choice.y!=here.y){
        const auto from=localEnvironment(e,here.x,here.y);
        const auto to=localEnvironment(e,choice.x,choice.y);
        f.environmentTarget=choice;
        f.environmentAction=reasonAtSite(before,target,from.temperature,to.temperature);
        if(f.environmentAction==Light && to.light<from.light)f.environmentAction=DimWater;
        f.environmentUntil=e.now+10500+(f.id%5)*520;
    }
}
}

HabitatPreference habitatPreference(const Fish &f){
    HabitatPreference preference{};
    hq_fish_preferences(f.species,f.id,preference.temperature);
    const float individual=float(int(f.id%7)-3)*3.f;
    preference.flow=clamp(speciesTargets[f.species][1]*23.f+individual,6,94);
    preference.quiet=clamp(74.f-f.social*40.f+(1.f-f.nerve)*23.f,30,91);
    preference.comfort=clamp(29.f+speciesTargets[f.species][2]*6.f+(1.f-f.nerve)*12.f,25,69);
    return preference;
}
unsigned tankHabitatFit(const Fish &f,LocalEnvironment field,TankAmenities amenities){
    const auto cost=assess(f,habitatPreference(f),field,amenities,f.y);
    return static_cast<unsigned>(clamp(100.f-cost.total()*10.f,4,100));
}
void tankHabitatProfiles(const HqEngine &e,uint8_t *out){
    for(unsigned i=0;i<habitatProfileSize*HQ_TANK_FISH;++i)out[i]=0;
    if(!e.tank.enabled)return;
    for(unsigned i=0;i<e.count && i<HQ_TANK_FISH;++i){
        const auto &f=e.fish[i];if(!f.id || !f.arrived)continue;
        auto *row=out+i*habitatProfileSize;
        const auto pref=habitatPreference(f);
        for(unsigned j=0;j<3;++j)row[j]=pref.temperature[j];
        row[3]=pref.flow+.5f;row[4]=pref.quiet+.5f;row[5]=pref.comfort+.5f;
        row[6]=tankAmenities(e,f.x,f.y).flow+.5f;
        row[7]=f.state==HQ_IDLE?f.environmentAction:0;
    }
}

Point localSource(const HqEngine &e,unsigned item){
    return layoutSource(e,item==3?2:item);
}
static float scale(const HqEngine &e,unsigned obj){return .5f*layoutStrength(e,obj);}

float fieldStrength(const FieldPatch &p,float x,float y){
    return p.gain*influence(x,y,p.center,p.rx,p.ry);
}
FieldPatch regionalEquipmentField(const HqEngine &e,unsigned region,unsigned obj){
    constexpr unsigned items[]={0,1,3};
    constexpr float rx[]={130,144,98},ry[]={111,76,142};
    float gain=(zoneEquipment(e,region)&(1u<<items[obj]))?.5f*(1+(e.layouts[region][2+obj]>>3)):0.f;
    return {regionSource(e,region,obj),rx[obj],ry[obj],gain};
}
FieldPatch regionalGrassField(const HqEngine &e,unsigned region,unsigned clump,bool resting){
    const Point tip=regionalWeedPoint(e,region,3*clump+1,1,resting);
    const Point root=regionalWeedPoint(e,region,3*clump+1,0,resting);
    Point center={(tip.x+root.x)*.5f,clamp(tip.y+.44f*(root.y-tip.y),75,216)};
    return {center,30,clamp(root.y-center.y+8,16,66),.4f+.006f*e.grass[region][clump]};
}
float equipmentFieldStrength(const HqEngine &e,unsigned obj,float x,float y){
    if(obj>=3)return 0;
    const auto patch=regionalEquipmentField(e,e.region,obj);
    return patch.gain?fieldStrength(patch,x,y):0;
}
void localFieldStrengths(const HqEngine &e,float x,float y,float out[6]){
    for(unsigned i=0;i<6;i++)out[i]=0;
    for(unsigned i=0;i<3;i++)out[i+1]=equipmentFieldStrength(e,i,x,y);
    if(y<105)return;
    for(unsigned c=0;c<6;c++){
        if(!e.grass[e.region][c])continue;
        const Point root=weedPoint(e,3*c+1,0);
        if(absolute(x-root.x)>36)continue;
        float shade=fieldStrength(regionalGrassField(e,e.region,c),x,y);
        if(shade>out[4])out[4]=shade;
    }
    if(e.propActive&2)out[5]=influence(x,y,layoutAnchor(e,4),38,26);
}

LocalEnvironment localEnvironment(const HqEngine &e,float x,float y){
    float field[6];localFieldStrengths(e,x,y,field);
    float temperature=float(zoneTemperatures[e.region]),light=float(waterDefaults[e.region][0]);
    if(e.shopActive&1){temperature+=.20f*scale(e,0)+3.6f*field[1];light+=.28f*scale(e,0)+2.5f*field[1];}
    if(e.shopActive&2)temperature-=.6f*scale(e,1)+3.8f*field[2];
    if(e.shopActive&8)light-=.55f*scale(e,2)+2.1f*field[3];
    const float shadow=field[4]*2.5f>field[5]*3.5f?field[4]*2.5f:field[5]*3.5f;
    if(e.tank.enabled){
        temperature+=tankTemperature(e,x,y)+e.tank.dayWarmth;
        light+=e.tank.dayLight;
    }
    return {temperature,clamp(light-shadow,0,4)};
}
static unsigned strongest(const float field[6]){
    unsigned best=0;
    for(unsigned i=1;i<6;i++)if(field[i]>=.38f && field[i]>field[best])best=i;
    return best;
}
bool zoneProbe(const HqEngine &e,unsigned zone,Point &position,LocalEnvironment &value){
    if(zone>5)return false;
    if(zone==0){
        float lowest=9.f;
        // Locate open water from the actual combined source fields.
        for(int y=55;y<=205;y+=50)for(int x=20;x<=300;x+=40){
            float field[6];localFieldStrengths(e,float(x),float(y),field);
            float peak=0;for(unsigned k=1;k<6;k++)if(field[k]>peak)peak=field[k];
            if(peak<lowest){lowest=peak;position={float(x),float(y)};}
        }
        if(lowest>=.38f)return false;
    }else if(zone<4){
        unsigned item=zone==3?3:zone-1;
        if(!(e.shopActive&(1u<<item)))return false;
        position=localSource(e,item);
    }else if(zone==4){
        unsigned best=0;
        for(unsigned i=1;i<6;i++)if(e.grass[e.region][i]>e.grass[e.region][best])best=i;
        if(!e.grass[e.region][best])return false;
        position=cover(e,best);
    }else{
        if(!(e.propActive&2))return false;
        position=layoutAnchor(e,4);
    }
    value=localEnvironment(e,position.x,position.y);return true;
}
static unsigned crossingReason(const HqEngine &e,const Fish &f){
    if(f.leaving)return 11;
    if(f.state==HQ_SCARED)return 7;
    if(f.state==HQ_FORAGE)return 6;
    if(f.state==HQ_SLEEP)return 12;
    if(f.interaction==1 || f.interaction==2)return 8;
    if(f.interaction==3)return 10;
    if(f.interaction==4)return 9;
    if(e.shell && f.state==HQ_INTERACT)return 13;
    if(f.environmentAction==Warmth)return 2;
    if(f.environmentAction==Cooling)return 3;
    if(f.environmentAction==Light)return 4;
    if(f.environmentAction>=SeekingCurrent)return f.environmentAction+7;
    if(f.environmentAction>=WeedShade)return 5;
    return 1;
}
void updateFishZone(HqEngine &e,Fish &f){
    if(!f.id || !f.arrived)return;
    if(f.zoneReady && static_cast<int32_t>(e.now-f.zoneNextCheck)<0)return;
    f.zoneNextCheck=e.now+100;
    const Point prior=f.zoneLastPosition;f.zoneLastPosition={f.x,f.y};
    float field[6];localFieldStrengths(e,f.x,f.y,field);
    unsigned candidate=strongest(field);
    if(!f.zoneReady){
        f.zoneReady=true;f.currentZone=f.zoneCandidate=static_cast<uint8_t>(candidate);
        f.previousZone=255;f.zoneReason=0;return;
    }
    if(candidate!=f.currentZone && f.currentZone && field[f.currentZone]>=.24f &&
       (!candidate || field[candidate]<field[f.currentZone]+.12f))candidate=f.currentZone;
    if(candidate==f.currentZone){f.zoneCandidate=f.currentZone;return;}
    if(candidate!=f.zoneCandidate){
        f.zoneCandidate=static_cast<uint8_t>(candidate);f.zoneCandidateSince=e.now;
        f.zoneCandidateReason=static_cast<uint8_t>(crossingReason(e,f));f.zoneCandidatePosition=prior;return;
    }
    if(e.now-f.zoneCandidateSince<550)return;
    const float dx=f.x-f.zoneCandidatePosition.x,dy=f.y-f.zoneCandidatePosition.y;
    if(dx*dx+dy*dy<1.f){
        // A swaying crown can move over a resting fish; update its reading
        // without attributing a crossing to a swimming decision.
        f.currentZone=f.zoneCandidate;f.previousZone=255;f.zoneReason=0;return;
    }
    f.previousZone=f.currentZone;f.currentZone=f.zoneCandidate;f.zoneReason=f.zoneCandidateReason;f.zoneCrossedAt=e.now;
}
void refreshEnvironmentZones(HqEngine &e){
    cancelInvalidDeviceVisits(e);
    for(unsigned i=0;i<e.count;i++){
        Fish &f=e.fish[i];f.environmentAction=0;f.environmentDue=e.now;
        if(!f.arrived || !f.id){f.zoneReady=false;continue;}
        float field[6];localFieldStrengths(e,f.x,f.y,field);
        unsigned reclassified=strongest(field);
        if(!f.zoneReady || f.currentZone!=reclassified){
            f.previousZone=255;f.zoneReason=0;
        }
        f.zoneReady=true;f.currentZone=f.zoneCandidate=static_cast<uint8_t>(reclassified);
        f.zoneLastPosition={f.x,f.y};f.zoneNextCheck=e.now+100;
    }
}
bool environmentSteering(HqEngine &e,Fish &f,float &x,float &y,float &speed){
    uint8_t fixtures=(e.shopActive&11)|((e.propActive&2)?16:0);
    if(f.environmentFixtures!=fixtures){
        f.environmentFixtures=fixtures;f.environmentAction=0;f.environmentDue=e.now;
    }
    if(!f.id || !f.arrived || f.leaving || f.pellet || f.interaction || e.sleep ||
       (e.tank.enabled?tankPrefersRest(e,f):e.night) ||
       e.shell || e.scare || !(e.discovered&(1u<<11))){
        if(f.environmentAction){f.environmentAction=0;f.environmentDue=e.now+550;}
        return false;
    }
    if(f.environmentAction && static_cast<int32_t>(e.now-f.environmentUntil)>=0){
        f.environmentAction=0;f.environmentDue=e.now+2400+(f.id%6)*310;
    }
    if(!f.environmentAction && static_cast<int32_t>(e.now-f.environmentDue)>=0){
        f.environmentDue=e.now+1100+(f.id%5)*170;
        if(e.tank.enabled)chooseTankSite(e,f);
        else {
        int pref[3]; hq_fish_preferences(f.species,f.id,pref);
        const LocalEnvironment here=localEnvironment(e,f.x,f.y);
        const float current=comfort(here,pref);
        float best=current-.32f;
        Point chosen{}; unsigned action=Roam;
        auto offer=[&](Point point,unsigned reason){
            point.x=clamp(point.x,20,299);point.y=clamp(point.y,52,216);
            if(f.species==7 || f.species==24)point.y=clamp(point.y,184,213);
            if(occupied(e,f,point))return;
            const LocalEnvironment candidate=localEnvironment(e,point.x,point.y);
            float score=comfort(candidate,pref)+(.0012f*absolute(point.x-f.x)+.0018f*absolute(point.y-f.y));
            if(score<best){best=score;chosen=point;action=reason;}
        };
        const float shiftX=(int(f.id%5)-2)*15.f,shiftY=(int((f.id/5)%3)-1)*11.f;
        if(e.shopActive&1){
            Point p=localSource(e,0);p.x+=shiftX;p.y+=shiftY;
            const float middle=(pref[0]+pref[1])*.5f;
            if(pref[2]>here.light+.55f || middle>here.temperature+.55f){
                unsigned reason=middle-here.temperature>pref[2]-here.light ? Warmth : Light;
                offer(p,reason);
                const float inward=p.x<160?1.f:-1.f;
                const float deeper=p.y<132?1.f:-1.f;
                offer({p.x+inward*53.f,p.y+deeper*58.f},reason);
                offer({p.x+inward*76.f,p.y+deeper*75.f},reason);
                offer({p.x-inward*24.f,p.y+deeper*89.f},reason);
            }
        }
        if((e.shopActive&2) && here.temperature>float(pref[0]+pref[1])*.5f+.6f){
            Point p=localSource(e,1);p.x+=shiftX;p.y+=shiftY;offer(p,Cooling);
        }
        if(here.light>pref[2]+.8f){
            for(unsigned c=0;c<6;c++)if(e.grass[e.region][c]>=20)offer(cover(e,c),WeedShade);
            if(e.propActive&2)offer(layoutAnchor(e,4),CaveShade);
            if(e.shopActive&8){Point p=localSource(e,3);p.x+=shiftX;p.y+=shiftY;offer(p,DimWater);}
            if(e.shopActive&1)offer({(localSource(e,0).x<160?260.f:60.f)+shiftX,145.f+shiftY},DimWater);
        }
        if(action){
            f.environmentTarget=chosen;f.environmentAction=static_cast<uint8_t>(action);
            f.environmentUntil=e.now+7800+(f.id%5)*400;
        }
        }
    }
    if(!f.environmentAction)return false;
    // The hold and release thresholds are distinct. A fish still breathes and drifts
    // a few pixels at a comfortable spot while the usual separation forces apply.
    float phase=(e.now%240000)*.001f+f.id%23;
    x=f.environmentTarget.x+5.f*wave(phase*.72f);
    y=f.environmentTarget.y+3.f*wave(phase*.53f);
    speed=40.f;return true;
}
}

void hq_local_status(const HqEngine *e,uint8_t out[HQ_LOCAL_BYTES]){
    for(unsigned i=0;i<HQ_LOCAL_BYTES;i++)out[i]=0;
    for(unsigned i=0;i<e->count;i++){
        const auto &f=e->fish[i];if(!f.arrived || !f.id)continue;
        auto field=hq::localEnvironment(*e,f.x,f.y);
        int prefs[3];hq_fish_preferences(f.species,f.id,prefs);
        int t=static_cast<int>(field.temperature+.5f),l=static_cast<int>(field.light+.5f);
        unsigned offset=4*i;
        const uint8_t fixtures=(e->shopActive&11)|((e->propActive&2)?16:0);
        out[offset]=static_cast<uint8_t>(t);out[offset+1]=static_cast<uint8_t>(l);
        out[offset+2]=static_cast<uint8_t>((t<prefs[0]?1:t>prefs[1]?2:16)|(l<prefs[2]-1?4:l>prefs[2]+1?8:32));
        out[offset+3]=f.environmentFixtures==fixtures ? f.environmentAction : 0;
    }
}

void hq_zone_status(const HqEngine *e,uint8_t out[HQ_ZONE_BYTES]){
    for(unsigned i=0;i<HQ_FISH;i++){
        uint8_t *record=out+5*i;
        record[0]=record[1]=255;record[2]=record[3]=record[4]=0;
        if(i>=e->count)continue;
        const auto &f=e->fish[i];if(!f.zoneReady || !f.arrived)continue;
        record[0]=f.currentZone;record[1]=f.previousZone;record[2]=f.zoneReason;
        if(f.previousZone!=255){
            unsigned seconds=(e->now-f.zoneCrossedAt)/1000;
            if(seconds>65535)seconds=65535;
            record[3]=static_cast<uint8_t>(seconds);record[4]=seconds>>8;
        }
    }
}
