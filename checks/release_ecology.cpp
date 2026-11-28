#include "../firmware/core/benthic.h"
#include "../firmware/core/character_scene.h"
#include "../firmware/core/habitat_db.h"
#include "../firmware/core/local_environment.h"
#include "../firmware/core/protocol.h"
#include "../firmware/core/scene_objects.h"
#include "../firmware/core/shop_models.h"
#include "../firmware/core/tank.h"
#include <array>
#include <cassert>
#include <cstdio>

using namespace hq;
using Frame=std::array<Color,HQ_WIDTH*HQ_HEIGHT>;

static void begin(HqEngine &e){
    assert(hq_init(&e,sizeof e,902));
    enableTank(e);
    hq_tick(&e,1000);
    e.discovered|=1u<<11;
}
static int care(HqEngine &e,unsigned species,unsigned action,uint32_t id){
    uint8_t frame[]={170,TankBenthic,6,uint8_t(species),uint8_t(action),
                    uint8_t(id),uint8_t(id>>8),uint8_t(id>>16),uint8_t(id>>24),0};
    frame[9]=hq_crc8(frame,9);
    return hq_command(&e,frame,sizeof frame);
}
static void residents(){
    HqEngine e{};
    begin(e);
    const unsigned fishCount=e.count;
    tickBenthic(e,29000,.04f);
    assert(e.tank.benthicSeen==3 && e.count==fishCount && tankResidents(e)==3);
    for(unsigned type=0;type<benthicCount;++type){
        auto &a=e.tank.benthic[type];
        assert(a.state==BenthicVisitor && a.id);
        assert(!care(e,type,BedAdopt,a.id));
        assert(!care(e,type,BedFeed,a.id+100));
        const auto stock=e.foodStock[e.selectedFood];
        assert(care(e,type,BedFeed,a.id));
        assert(e.foodStock[e.selectedFood]==stock-1);
        assert(!care(e,type,BedFeed,a.id));
        hq_tick(&e,e.now+40);
        assert(a.action==BedEat && a.meals==1 && a.growth>0 && a.trust>=12);
        assert(care(e,type,BedAdopt,a.id));
        assert(a.state==BenthicResident && tankCanName(e,a.id));
    }
    assert(e.tank.benthicKept==3);
    uint8_t out[benthicStatusBytes];
    benthicStatus(e,out);
    assert(out[0]==3 && out[1]==3 && out[6]==BenthicResident);
    const auto snailId=e.tank.benthic[1].id;
    const auto crabId=e.tank.benthic[0].id;
    const auto crabGrowth=e.tank.benthic[0].growth;
    uint8_t save[tankSaveBytes];
    assert(hq_save(&e,save,sizeof save)==sizeof save);
    auto read=[&](HqEngine &restored,size_t size){
        hq_init(&restored,sizeof restored,903);
        enableTank(restored);
        return hq_restore(&restored,save,size);
    };
    HqEngine restored{};
    assert(read(restored,sizeof save));
    hq_tick(&restored,7000);
    assert(restored.tank.benthic[0].id==crabId && restored.tank.benthic[0].growth==crabGrowth);
    assert(restored.tank.benthic[1].id==snailId && tankCanName(restored,snailId));
    auto &snail=restored.tank.benthic[1];
    snail.x=weedPoint(restored,10,0).x;
    snail.satiety=30;snail.action=BedRest;snail.decisionAt=restored.now;
    unsigned algae=0;for(auto mass:restored.grass[0])algae+=mass;
    tickBenthic(restored,40,.04f);
    unsigned left=0;for(auto mass:restored.grass[0])left+=mass;
    assert(left+1==algae && snail.action==BedGraze && snail.satiety>30);
    restored.scare=true;
    tickBenthic(restored,40,.04f);
    assert(restored.tank.benthic[0].action==BedHide);
    assert(care(restored,1,BedRelease,snailId) && !tankCanName(restored,snailId));
    assert(!snail.id && restored.tank.benthicKept==3);
    assert(!care(restored,1,BedFeed,snailId));
    tickBenthic(restored,31000,.04f);
    assert(snail.id && snail.id!=snailId && snail.state==BenthicVisitor);
    // Exercise the latest released TNK7 trailer, keeping the old base and economy.
    constexpr unsigned hashed=tankSpeechSaveBytes-HQ_SAVE_BYTES-4;
    auto *tail=save+HQ_SAVE_BYTES;
    tail[0]='T';tail[1]='N';tail[2]='K';tail[3]='7';
    uint32_t hash=0xffffffffu;
    for(unsigned i=0;i<hashed;++i){
        hash^=tail[i];
        for(unsigned bit=0;bit<8;++bit)hash=(hash>>1)^(hash&1u?0xedb88320u:0u);
    }
    hash=~hash;
    for(unsigned i=0;i<4;++i)tail[hashed+i]=hash>>(8*i);
    HqEngine previous{};
    assert(read(previous,tankSpeechSaveBytes));
    assert(!previous.tank.benthicSeen && previous.tank.benthic[0].remaining==benthicInterval(0));
    assert(previous.samples==e.samples && previous.tank.decorOwned==e.tank.decorOwned);
}

static void habitatChoices(){
    HqEngine e{};
    begin(e);
    e.shopActive=2;e.tank.installed=2;
    const auto pump=localSource(e,1);
    Fish current{};
    current.id=4;current.species=9;current.arrived=true;current.nerve=.9f;current.social=.75f;
    current.x=pump.x>160?80:250;current.y=pump.y;current.depth=pump.y;
    Fish quiet=current;
    quiet.id=10;quiet.species=1;quiet.nerve=.3f;quiet.social=.3f;
    quiet.x=pump.x;quiet.y=pump.y;
    assert(habitatPreference(current).flow>habitatPreference(quiet).flow);
    assert(habitatPreference(current).quiet<habitatPreference(quiet).quiet);
    float x=0,y=0,speed=0;
    assert(environmentSteering(e,current,x,y,speed));
    assert(tankAmenities(e,current.environmentTarget.x,current.environmentTarget.y).flow>tankAmenities(e,current.x,current.y).flow);
    assert(environmentSteering(e,quiet,x,y,speed));
    assert(tankAmenities(e,quiet.environmentTarget.x,quiet.environmentTarget.y).quiet>tankAmenities(e,quiet.x,quiet.y).quiet);
    current.pellet=1;
    assert(!environmentSteering(e,current,x,y,speed) && !current.environmentAction);
    quiet.leaving=true;
    assert(!environmentSteering(e,quiet,x,y,speed) && !quiet.environmentAction);
}
static void storyMilestones(){
    HqEngine e{};
    begin(e);
    assert(!(e.tank.achievementFlags>>NewHabitatStory));
    e.tank.decorOwned|=1u<<8;
    uint8_t change[]={2,8};
    assert(tankCommand(e,TankDecorPlace,change,sizeof change));
    tickTankEconomy(e,0);
    assert(e.tank.achievementFlags&(1u<<NewHabitatStory));
    change[1]=6;
    assert(tankCommand(e,TankDecorPlace,change,sizeof change));
    auto settings=e.settings;
    settings.night_enabled=1;settings.night_start=22*60;settings.night_end=6*60;
    hq_set_settings(&e,&settings);
    hq_set_clock(&e,23*60*60,0);
    hq_tick(&e,e.now+40);
    assert(e.night && e.tank.achievementFlags&(1u<<NightStory));
    recordTankAchievement(e,ConchWakeStory);
    uint8_t data[tankSaveBytes];
    assert(hq_save(&e,data,sizeof data)==sizeof data);
    HqEngine copy{};
    hq_init(&copy,sizeof copy,904);
    enableTank(copy);
    assert(hq_restore(&copy,data,sizeof data));
    hq_set_clock(&copy,13*60*60,0);
    hq_tick(&copy,2000);
    assert(!copy.night && (copy.tank.achievementFlags>>NewHabitatStory)==7);
}

template<class Paint>
static void forms(const char *name,unsigned id,Paint paint){
    static Frame pictures[3];
    for(unsigned stage=1;stage<=3;++stage){
        auto &image=pictures[stage-1];
        image.fill(0);
        const Canvas c(image.data(),0,HQ_HEIGHT);
        paint(c,stage);
        unsigned visible=0;for(auto px:image)visible+=px!=0;
        if(visible<4)std::fprintf(stderr,"%s %u, form %u only has %u pixels\n",name,id,stage,visible);
        assert(visible>=4);
    }
    if(pictures[0]==pictures[1] || pictures[0]==pictures[2] || pictures[1]==pictures[2])
        std::fprintf(stderr,"%s %u has identical representations\n",name,id);
    assert(pictures[0]!=pictures[1] && pictures[0]!=pictures[2] && pictures[1]!=pictures[2]);
}

static void review(FILE *art){
    HqEngine e{};
    begin(e);
    e.now=4980;
    for(unsigned species=0;species<HQ_SPECIES;++species)
        forms("fish",species,[&](const Canvas &c,unsigned mode){
            static Frame blank,stripes;
            e.count=0;
            hq_render_preview(&e,blank.data(),0,HQ_HEIGHT,mode);
            e.count=1;
            auto &fish=e.fish[0];
            fish={};fish.id=1;fish.species=species;fish.arrived=true;
            fish.x=160;fish.y=118;fish.vx=25;fish.growth=adultGrowth;fish.facingRight=true;
            for(unsigned back=0;back<historySize;++back)
                fish.path[(historySize-back)%historySize]={fish.x-back*.5f,fish.y};
            hq_render_preview(&e,c.pixels,0,HQ_HEIGHT,mode);
            for(int y=0;y<HQ_HEIGHT;y+=16)hq_render_preview(&e,stripes.data()+y*HQ_WIDTH,y,16,mode);
            for(unsigned i=0;i<blank.size();++i){
                assert(c.pixels[i]==stripes[i]);
                if(c.pixels[i]==blank[i])c.pixels[i]=0;
            }
            e.count=0;
        });
    for(unsigned id=0;id<benthicCount;++id){
        forms("benthic",id,[&](const Canvas &c,unsigned stage){
            drawBenthicSpecimen(c,id,stage,160,124,true,1.f,1);
            if(art)for(int y=101;y<133;++y)assert(std::fwrite(c.pixels+y*HQ_WIDTH+134,2,52,art)==52);
        });
    }
    for(unsigned id=0;id<HQ_SHOP_ITEMS;++id){
        forms("equipment",id,[&](const Canvas &c,unsigned stage){fixture(c,160,116,id,stage);});
        for(unsigned stage=1;stage<=3;++stage){
            static Frame on,off;
            on.fill(0);off.fill(0);
            e.tank.installed=1u<<id;e.shopActive=0;
            apparatus(e,Canvas(off.data(),0,HQ_HEIGHT),habitats[0],stage);
            e.shopActive=1u<<id;
            apparatus(e,Canvas(on.data(),0,HQ_HEIGHT),habitats[0],stage);
            assert(on!=off);
        }
    }
    e.tank.installed=e.shopActive=0;
    for(unsigned id=0;id<HQ_FOODS;++id)
        forms("pellet",id,[&](const Canvas &c,unsigned stage){morsel(c,160,120,id,stage);});
    for(unsigned id=0;id<HQ_PROPS;++id)
        forms("prop",id,[&](const Canvas &c,unsigned stage){propPortrait(c,160,126,id,stage);});
    e.ambientTank.ballX=160;e.ambientTank.ballY=115;
    for(unsigned i=0;i<3;++i){
        e.tank.playActive=1u<<i;
        forms("plaything",i,[&](const Canvas &c,unsigned stage){drawTankPlaythings(e,c,stage);});
    }
    for(unsigned i=0;i<6;++i){
        e.tank.relicActive=1u<<i;
        forms("relic",i,[&](const Canvas &c,unsigned stage){drawTankRelics(e,c,stage);});
    }
    for(unsigned i=1;i<=unsigned(Encounter::alien);++i){
        e.ambientTank.active=static_cast<Encounter>(i);
        e.ambientTank.shipX=155;
        unsigned age=i==unsigned(Encounter::leaps)?440:4500;
        e.ambientTank.started=e.now-age;
        forms("encounter",i,[&](const Canvas &c,unsigned stage){
            drawAmbientTank(e,c,stage,false);drawAmbientTank(e,c,stage,true);
        });
    }
    const unsigned defaults[]={0,3,6};
    for(unsigned i=0;i<HQ_TANK_DECORS;++i){
        unsigned position=0;
        while(!tankDecorFits(position,i))++position;
        for(unsigned stage=1;stage<=3;++stage){
            static Frame usual,newView;
            usual.fill(0);newView.fill(0);
            e.tank.decor[position]=i==defaults[position]?i+1:defaults[position];
            tankBackdrop(e,Canvas(usual.data(),0,HQ_HEIGHT),stage);
            e.tank.decor[position]=i;
            tankBackdrop(e,Canvas(newView.data(),0,HQ_HEIGHT),stage);
            assert(newView!=usual);
        }
        e.tank.decor[position]=defaults[position];
    }
    for(char glyph:"01x?A7{};"){
        if(!glyph)break;
        static Frame frame;
        frame.fill(0);sceneMark(Canvas(frame.data(),0,HQ_HEIGHT),156,119,glyph,rgb(207,255,210));
        unsigned visible=0;for(auto px:frame)visible+=px!=0;assert(visible>=3);
    }
}
int main(int argc,char **argv){
    residents();
    habitatChoices();
    storyMilestones();
    FILE* art=argc>1?std::fopen(argv[1],"wb"):nullptr;
    if(argc>1)assert(art);
    review(art);
    if(art)std::fclose(art);
    std::puts("Seabed care, habitat choice, TNK7 upgrade, and three render modes passed.");
}
