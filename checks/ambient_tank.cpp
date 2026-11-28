#include "../firmware/core/engine.h"
#include "../firmware/core/tank.h"
#include <array>
#include <cassert>
#include <cstdio>

using namespace hq;
using Image=std::array<uint16_t,HQ_WIDTH*HQ_HEIGHT>;

static void schedule(){
    HqEngine e{};
    hq_init(&e,sizeof e,280);
    enableTank(e);
    hq_tick(&e,0xffff0000u);
    auto &a=e.ambientTank;
    assert(a.nextRipple-e.now>=20000 && a.nextRipple-e.now<=65000);
    e.water=Water{};
    e.now=a.nextRipple-1;
    updateAmbientTank(e);
    for(float speed:e.water.speeds)assert(!speed);
    const auto rng=e.rng;
    ++e.now;
    updateAmbientTank(e);
    unsigned moved=0;
    for(float speed:e.water.speeds)moved+=speed!=0;
    assert(moved && e.rng==rng);
    unsigned seen=0;
    Encounter prior=Encounter::none;
    for(unsigned n=0;n<48;++n){
        const auto delay=a.nextEncounter-a.started;
        if(n)assert(delay>=3*minute && delay<=7*minute);
        e.now=a.nextEncounter;
        updateAmbientTank(e);
        assert(a.active!=Encounter::none && a.active!=prior);
        prior=a.active;
        seen|=1u<<unsigned(a.active);
        if(a.active==Encounter::leaps){
            e.now=a.started+2190;
            updateAmbientTank(e);
            assert(a.landings==3);
        }
        e.now=a.started+14000;
        updateAmbientTank(e);
        assert(a.active==Encounter::none);
    }
    assert(seen==126 && e.rng==rng);
}

static void preferences(){
    HqEngine e{};
    hq_init(&e,sizeof e,25);
    enableTank(e);
    e.discovered=(1u<<0)|(1u<<11)|(1u<<20);
    e.lesson=3;
    e.school[0][0]=schoolEntry(0,1);
    e.school[0][1]=schoolEntry(20,1);
    hq_tick(&e,40);
    assert(e.fish[0].species==0 && e.fish[1].species==20);
    float shallow=0,deep=0;
    for(unsigned t=80;t<=40000;t+=40){
        hq_tick(&e,t);
        if(t>8000){shallow+=e.fish[0].y;deep+=e.fish[1].y;}
    }
    std::printf("Mean cruise heights: shallow %.1f px, deep %.1f px\n",shallow/800,deep/800);
    assert(deep-shallow>75*800);
}

static void overlap(){
    HqEngine e{};
    hq_init(&e,sizeof e,7);
    enableTank(e);
    e.count=2;
    auto &front=e.fish[0];
    front.id=2;front.x=155;front.y=120;front.species=0;front.facingRight=true;front.growth=600000;
    auto &back=e.fish[1];
    back=front;back.id=3;back.variant=1;
    static Image both,frontOnly,backOnly,empty;
    hq_render_preview(&e,both.data(),0,HQ_HEIGHT,3);
    back.x=-200;
    hq_render_preview(&e,frontOnly.data(),0,HQ_HEIGHT,3);
    back.x=155;front.x=-200;
    hq_render_preview(&e,backOnly.data(),0,HQ_HEIGHT,3);
    back.x=-200;
    hq_render_preview(&e,empty.data(),0,HQ_HEIGHT,3);
    unsigned covered=0;
    for(unsigned i=0;i<both.size();++i){
        if(backOnly[i]==empty[i] || frontOnly[i]==empty[i] || backOnly[i]==frontOnly[i])continue;
        assert(both[i]==frontOnly[i]);
        ++covered;
    }
    assert(covered>40);
}

static void rendering(const char *path){
    HqEngine e{};
    hq_init(&e,sizeof e,88);
    enableTank(e);
    e.discovered=1u<<11;
    hq_tick(&e,40);
    for(unsigned t=80;t<=7000;t+=40)hq_tick(&e,t);
    FILE *output=path?std::fopen(path,"wb"):nullptr;
    assert(!path || output);
    static Image bare,frame,strips;
    hq_render_preview(&e,bare.data(),0,HQ_HEIGHT,3);
    for(auto event:{Encounter::shadow,Encounter::plankton,Encounter::leaps,Encounter::silverSchool,Encounter::bottomSchool,Encounter::bubbleCurtain}){
        e.ambientTank.active=event;
        const unsigned sampleAge[]={0,4900,3800,1000,5600,6800,2800};
        e.ambientTank.started=e.now-sampleAge[unsigned(event)];
        hq_render_preview(&e,frame.data(),0,HQ_HEIGHT,3);
        assert(frame!=bare);
        for(int y=0;y<HQ_HEIGHT;y+=15)hq_render_preview(&e,strips.data()+y*HQ_WIDTH,y,15,3);
        assert(frame==strips);
        if(output)assert(std::fwrite(frame.data(),2,frame.size(),output)==frame.size());
    }
    if(output)std::fclose(output);
}

int main(int argc,char **argv){
    schedule();
    preferences();
    overlap();
    rendering(argc>1?argv[1]:nullptr);
    std::puts("Ambient timing, water impulse, rare encounters, layered fish, and strip rendering passed.");
}
