#include "tank.h"

namespace hq {
void trackTankDay(HqEngine &e,int local){
    auto &t=e.tank;
    t.scheduleTempo=1;t.nightQuiet=t.dayWarmth=t.dayLight=t.dayQuiet=0;
    if(!e.synced || e.utcOnly)return;
    const int nightMinute=(local+120)%1440; // 22:00 is the start of the overnight transition.
    const auto peak=[](int minute,int middle){return clamp(1.f-absolute(minute-middle)/130.f,0,1);};
    t.nightQuiet=clamp(nightMinute/95.f,0,1)*clamp((480-nightMinute)/110.f,0,1);
    t.scheduleTempo+=.20f*peak(local,420)+.15f*peak(local,1060)-.46f*t.nightQuiet;

    constexpr float cycle=6.2831853f;
    const uint32_t seconds=utc(e)%86400;
    const float time=local+(seconds%60)/60.f;
    const float morning=clamp((time-330)/165,0,1);
    const float evening=clamp((1170-time)/180,0,1);
    const float sunlight=morning*morning*(3-2*morning)*evening*evening*(3-2*evening);
    const float drift=wave(seconds*cycle/900)+.35f*wave(seconds*cycle/320);
    t.dayWarmth=.1f+.83f*wave((time-540)*cycle/1440)+.10f*drift;
    t.dayLight=-.68f+1.12f*sunlight+.055f*drift;
    t.dayQuiet=3*t.nightQuiet+.9f*drift;
}
bool tankPrefersRest(const HqEngine &e,const Fish &f){
    const auto quiet=e.tank.nightQuiet;
    if(quiet<.60f || f.species==7 || f.species==20 || f.species==24)return false;
    const float share=.34f+.44f*f.nerve;
    return ((f.id*31+e.now/17500)%100)*.01f < share*quiet;
}
unsigned chooseTankWhisper(HqEngine &e,const Fish &f,int local,uint32_t ticket){
    struct Pool { unsigned start,count,weight; };
    auto &t=e.tank;
    const auto comfort=tankComfort(e,f);
    Pool context{};
    if(comfort.quiet<46)context={30,2,5};
    else if(comfort.temperature>25)context={32,2,5};
    else if(comfort.temperature<17)context={34,2,5};
    else if(f.satiety<23)context={36,2,5};
    else if(f.trust>52 || f.curiosity>.62f)context={38,4,5};
    const bool nightRadio=e.synced && !e.utcOnly && (local>=1320 || local<240);
    Pool pools[]={{0,30,9},context,{42,7,relicActive(e,ZenPack)?4u:0u},
        {49,7,relicActive(e,NightPack)?(nightRadio?12u:2u):0u},
        {56,12,0},{68,12,0},{80,12,0},{92,12,0}};
    for(unsigned i=0;i<speechPackCount;++i)
        if(t.speechActive&(1u<<i))pools[4+i].weight=4;
    bool recent[tankSpeechLines]{};
    for(const auto code:t.speechRecent)if(code && code<=tankSpeechLines)recent[code-1]=true;
    unsigned choices[8]{},total=0;
    for(unsigned i=0;i<8;++i)if(pools[i].weight){
        for(unsigned j=0;j<pools[i].count;++j)if(!recent[pools[i].start+j])++choices[i];
        if(choices[i])total+=pools[i].weight;
    }
    unsigned draw=(ticket&65535)%total;
    for(unsigned i=0;i<8;++i){
        if(!choices[i])continue;
        const auto &p=pools[i];
        if(draw>=p.weight){draw-=p.weight;continue;}
        unsigned index=(ticket>>16)%choices[i];
        for(unsigned j=0;j<p.count;++j)if(!recent[p.start+j] && index--==0){
            const unsigned phrase=p.start+j;
            t.speechRecent[t.speechHead]=phrase+1;
            t.speechHead=(t.speechHead+1)%16;
            e.dirty=true;
            return phrase;
        }
    }
    return 0;
}
}
