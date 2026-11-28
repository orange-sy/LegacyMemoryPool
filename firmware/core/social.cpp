#include "social.h"
#include "layout.h"

namespace hq {
Point deviceAnchor(unsigned item) {
    constexpr Point positions[]={{102,119},{251,198},{47,178}};
    return positions[item<3 ? item : 0];
}

namespace {
bool eligible(const HqEngine &e,const Fish &f) {
    return f.id && f.arrived && !f.leaving && !f.pellet && !e.sleep && !e.scare &&
           !e.shell && !e.night && (e.discovered&(1u<<11));
}
Fish *partner(HqEngine &e,uint32_t id) {
    for(unsigned i=0;i<e.count;i++) if(e.fish[i].id==id)return &e.fish[i];
    return nullptr;
}
void finish(HqEngine &e,Fish &f) {
    if(f.state==HQ_INTERACT)f.state=HQ_IDLE;
    f.interaction=0; f.devicePhase=0; f.partnerId=0; f.deviceItem=255;
    f.socialRest=f.socialDue=e.now+7500+(f.id%9)*730;
}
void pair(HqEngine &e,Fish &a,Fish &b) {
    bool play=a.species!=7 && ((a.socialRound+b.socialRound+a.id+b.id)%3==0);
    ++a.socialRound; ++b.socialRound;
    Point centre={(a.x+b.x)*.5f,clamp((a.y+b.y)*.5f,76.f,178.f)};
    float direction=centre.x<160.f ? 1.f : -1.f;
    uint32_t end=e.now+(play?3400:4800);
    a.partnerId=b.id; b.partnerId=a.id;
    a.interaction=b.interaction=play?2:1;
    a.socialUntil=b.socialUntil=end;
    a.socialOrigin=b.socialOrigin=centre;
    a.socialDir=b.socialDir=direction;
    a.socialSide=a.x<b.x || (a.x==b.x && a.id<b.id) ? -1 : 1;
    b.socialSide=-a.socialSide;
}
bool nearDevice(const HqEngine &e,const Fish &f,unsigned prop){
    Point p=layoutAnchor(e,3+prop);
    return absolute(f.x-p.x)<125 && absolute(f.y-p.y)<97;
}
bool tryDevice(HqEngine &e,Fish &f,bool sheltered) {
    if(!e.propActive)return false;
    for(unsigned n=0;n<(sheltered?1u:3u);n++){
        unsigned prop=sheltered?1:(f.socialRound+f.id+n)%3;
        if(!(e.propActive&(1u<<prop)) || (prop==1 && !sheltered && (f.nerve>.55f || f.curiosity<.50f)) || (!sheltered && !nearDevice(e,f,prop)))continue;
        if(f.species==7 && prop!=1)continue;
        bool occupied=false;
        for(unsigned i=0;i<e.count;i++)if(e.fish[i].interaction==3 && e.fish[i].deviceItem==prop)occupied=true;
        if(occupied)continue;
        f.interaction=3; f.deviceItem=static_cast<uint8_t>(prop); ++f.socialRound;
        f.socialOrigin=layoutAnchor(e,3+prop);
        f.devicePhase=0;f.devicePhaseAt=e.now;f.socialUntil=e.now+14500;
        f.socialDir=f.x<f.socialOrigin.x?1.f:-1.f;
        if(absolute(f.x-f.socialOrigin.x)<14 && absolute(f.vx)>5)f.socialDir=f.vx>0?1.f:-1.f;
        return true;
    }
    return false;
}
void deviceCourse(HqEngine &e,Fish &f,float &x,float &y,float &speed){
    const Point p=layoutAnchor(e,3+f.deviceItem);
    if(p.x!=f.socialOrigin.x || p.y!=f.socialOrigin.y){finish(e,f);return;}
    const float dir=f.socialDir;
    const unsigned phase=f.devicePhase;
    const float t=(e.now-f.devicePhaseAt)*.001f;
    float along=0,depth=0,reach=8;
    bool timed=false;
    if(f.deviceItem==0){
        // Line up to one side, carry momentum through the opening, then fan out.
        constexpr float lane[]={-26,10,32,61},drop[]={-5,0,2,-12},rate[]={42,48,45,39};
        along=lane[phase];depth=drop[phase];speed=rate[phase];
        if(phase==1)reach=5;
    }else if(f.deviceItem==1){
        // A cautious fish probes the arch, breathes inside, then leaves by the same opening.
        constexpr float lane[]={-24,-1,1,-51},drop[]={-10,-2,0,-20},rate[]={37,29,14,34};
        along=lane[phase];depth=drop[phase];speed=rate[phase];
        if(phase==1)reach=5;
        if(phase==2){along+=3*wave(t*3);depth+=2*wave(t*2);timed=true;}
    }else{
        // The rotor wake rises above the blades and bends back downstream.
        constexpr float lane[]={-30,-14,0,54},drop[]={-7,-18,0,-30},rate[]={42,38,43,40};
        along=lane[phase];depth=drop[phase];speed=rate[phase];
        if(phase==2){
            const float u=clamp(t/2.15f,0,1);
            along=-14+43*u;depth=-18-14*wave(u*3.14159f)+8*u;
        }
    }
    x=clamp(p.x+dir*along,20,299);y=clamp(p.y+depth,55,213);
    const float dx=x-f.x,dy=y-f.y;
    const bool there=dx*dx+dy*dy<=reach*reach;
    const bool done=timed ? t>=1.55f+.15f*(f.id%4) :
        (there && (f.deviceItem!=2 || phase!=2 || t>=2.15f));
    if(!done)return;
    if(phase==3){
        f.goalX=clamp(x+(dir*(f.deviceItem==1?-48.f:48.f)),22,297);
        f.depth=y;f.nextTurn=1200;finish(e,f);
    }else{
        ++f.devicePhase;f.devicePhaseAt=e.now;
    }
}
bool tryPartner(HqEngine &e,Fish &f) {
    Fish *best=nullptr; float nearest=135.f*135.f;
    for(unsigned i=0;i<e.count;i++){
        Fish &other=e.fish[i];
        if(other.id==f.id || other.species!=f.species || other.interaction || !eligible(e,other))continue;
        if(other.socialRest && static_cast<int32_t>(e.now-other.socialRest)<0)continue;
        float dx=f.x-other.x,dy=f.y-other.y;
        if(absolute(dy)>70)continue;
        float score=dx*dx+dy*dy;
        if(score<nearest){best=&other; nearest=score;}
    }
    if(!best)return false;
    pair(e,f,*best);
    return true;
}
}

void cancelInvalidDeviceVisits(HqEngine &e){
    for(unsigned i=0;i<e.count;i++){
        Fish &f=e.fish[i];if(f.interaction!=3)continue;
        const Point p=layoutAnchor(e,3+f.deviceItem);
        if(!(e.propActive&(1u<<f.deviceItem)) || p.x!=f.socialOrigin.x || p.y!=f.socialOrigin.y)finish(e,f);
    }
}
void socialSteering(HqEngine &e,Fish &f,float &x,float &y,float &speed,float dt) {
    if(!eligible(e,f)){
        if(f.interaction)finish(e,f);
        return;
    }
    Fish *other=f.partnerId?partner(e,f.partnerId):nullptr;
    if(f.interaction){
        bool ended=static_cast<int32_t>(e.now-f.socialUntil)>=0;
        if(f.interaction==3)ended|=!(e.propActive&(1u<<f.deviceItem));
        else ended|=!other || other->partnerId!=f.id || !eligible(e,*other);
        if(ended){finish(e,f);return;}
    }else{
        bool sheltered=f.nerve<.55f && e.scareTime && e.now-e.scareTime>=2400 &&
            e.now-e.scareTime<8400 && f.lastShelter!=e.scareTime;
        if(sheltered && tryDevice(e,f,true)){f.lastShelter=e.scareTime;}
        else{
            if(!f.socialDue){f.socialDue=e.now+1500+(f.id%11)*340;return;}
            if(static_cast<int32_t>(e.now-f.socialDue)<0)return;
            bool visit=f.curiosity>.35f && ((f.socialRound+f.id)%2==0);
            if(!(visit && tryDevice(e,f,false)) && !tryPartner(e,f) && !tryDevice(e,f,false)){
                f.socialDue=e.now+900+static_cast<unsigned>((1.f-f.social)*2200);
                return;
            }
        }
        other=f.partnerId?partner(e,f.partnerId):nullptr;
    }
    f.state=HQ_INTERACT;
    float remaining=(f.socialUntil-e.now)*.001f;
    if(f.interaction==3){
        deviceCourse(e,f,x,y,speed);
        return;
    }
    float side=f.socialSide;
    float t=(f.interaction==1?4.8f:3.4f)-remaining;
    float mid=f.socialOrigin.x;
    if(f.interaction==1){
        // Each partner keeps its own lane through a common, slowly turning course.
        x=clamp(mid+f.socialDir*(13.f+24.f*t),55,264)+side*24.f;
        y=f.species==7?217.f:f.socialOrigin.y+side*10.f+5.f*wave(1.45f*t);
        speed=f.species==7?25.f:38.f;
        if(other && f.id>other->id)f.tailPhase+=dt*2.f*wave(other->tailPhase-f.tailPhase);
    }else{
        // Approach, mirror a nod, then fan out. The horizontal lanes never cross.
        float beat=wave(t*2.8f);
        x=clamp(mid,55,264)+side*(32.f-9.f*beat);
        y=f.socialOrigin.y+side*12.f*beat; speed=34.f;
    }
}
}
