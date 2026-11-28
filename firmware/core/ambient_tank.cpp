#include "ambient_tank.h"
#include "engine.h"
#include "tank.h"
#include "character_scene.h"

namespace hq {
namespace {
constexpr uint32_t firstRipple=20000, rippleRange=45001;
constexpr uint32_t firstEncounter=3*minute, encounterRange=4*minute+1;
constexpr uint32_t leapSpacing=640, jumpTime=900;
constexpr unsigned leapCount=3;

unsigned drawRandom(AmbientTank &tank,unsigned limit) {
    tank.rng^=tank.rng<<13;
    tank.rng^=tank.rng>>17;
    tank.rng^=tank.rng<<5;
    return tank.rng%limit;
}

unsigned duration(Encounter event) {
    switch(event){
        case Encounter::shadow:return 9800;
        case Encounter::plankton:return 7600;
        case Encounter::leaps:return 3200;
        case Encounter::silverSchool:return 11200;
        case Encounter::bottomSchool:return 13600;
        case Encounter::bubbleCurtain:return 7200;
        case Encounter::alien:return 9200;
        case Encounter::none:return 0;
    }
    return 0;
}

int leapX(const AmbientTank &tank,unsigned which,float progress) {
    const int left=55+which*83+int(34*progress+.5f);
    return tank.fromRight?HQ_WIDTH-1-left:left;
}

int encounterX(const AmbientTank &tank,unsigned age,unsigned time,int extent) {
    const int left=-extent+(HQ_WIDTH+2*extent)*static_cast<int>(age)/static_cast<int>(time);
    return tank.fromRight?HQ_WIDTH-1-left:left;
}

// Body cross sections from tail stock to rounded head. Interpolation also
// keeps the silhouette crisp when the prism is drawing a partial frame.
constexpr int whaleProfile[][3]={
    {-47,-3,3},{-36,-5,5},{-28,-10,7},{-13,-17,11},{5,-19,15},
    {24,-17,16},{37,-12,13},{46,-6,8},{49,0,4},
};

void shadow(const Canvas &c,const AmbientTank &tank,unsigned age,unsigned stage,Color ink) {
    const int x=encounterX(tank,age,duration(Encounter::shadow),81);
    const int y=145+static_cast<int>(5*wave(age*.0013f));
    const int direction=tank.fromRight?-1:1;
    if(!c.intersects(y-28,y+27))return;
    const Color back=fade(ink,118), belly=fade(ink,83), body=fade(ink,52);
    const Color fin=fade(ink,77), light=fade(ink,133);
    auto line=[&](int a,int b,int d,int f,Color color){
        c.line(x+direction*a,y+b,x+direction*d,y+f,color);
    };
    const int swing=static_cast<int>(4*wave(age*.004f));
    line(-43,0,-58,swing,back);
    line(-58,swing,-73,swing-11,back);
    line(-73,swing-11,-67,swing-2,back);
    line(-67,swing-2,-61,swing+3,back);
    line(-61,swing+3,-76,swing+10,belly);
    line(-76,swing+10,-63,swing+8,belly);
    line(-63,swing+8,-47,3,belly);
    if(stage==3)
        for(int dy=-3;dy<=3;++dy)line(-63,swing+dy,-43,dy,fin);
    for(unsigned i=1;i<sizeof whaleProfile/sizeof *whaleProfile;++i){
        const auto &a=whaleProfile[i-1], &b=whaleProfile[i];
        for(int dx=a[0];dx<b[0];++dx){
            const int span=b[0]-a[0], step=dx-a[0];
            const int top=(a[1]*(span-step)+b[1]*step)/span;
            const int bottom=(a[2]*(span-step)+b[2]*step)/span;
            const int px=x+direction*dx;
            if(stage==3){
                c.line(px,y+top,px,y+bottom,body);
                c.line(px,y+(bottom+top)/2+4,px,y+bottom,fade(ink,67));
            }
            c.pixel(px,y+top,back);
            c.pixel(px,y+bottom,belly);
        }
    }
    line(46,-6,49,0,back);
    line(49,0,49,4,back);
    line(49,4,46,8,belly);
    line(-32,-7,-24,-15,back);
    line(-24,-15,-25,-10,back);
    line(14,9,-4,25,fin);
    line(-4,25,-11,24,fin);
    line(-11,24,4,13,fin);
    line(28,9,45,4,belly);
    c.pixel(x+direction*34,y+1,light);
    if(stage!=1){
        line(24,12,36,10,fin);
        line(25,14,34,13,fin);
    }
}

void plankton(const Canvas &c,const AmbientTank &tank,unsigned age,unsigned stage,Color ink) {
    const int center=encounterX(tank,age,duration(Encounter::plankton),45);
    for(unsigned i=0;i<19;++i){
        const int x=center+static_cast<int>((i*29u)%73)-36;
        const int y=91+static_cast<int>((i*17u)%39)+static_cast<int>(7*wave(age*.002f+i*.52f));
        const unsigned phase=(age/110+i*5)%12;
        const Color light=fade(ink,55+phase*7);
        if(stage==1)sceneMark(c,x,y,phase>=9?'*':'.',light);
        else if(stage==2 && phase>=9)c.ellipse(x,y,2,1,light);
        else c.pixel(x,y,light);
        if(stage==3 && phase>=9){
            c.pixel(x-1,y,fade(light,135));
            c.pixel(x+1,y,fade(light,135));
            c.pixel(x,y-1,fade(light,135));
            c.pixel(x,y+1,fade(light,135));
        }
    }
}

void leaps(const HqEngine &e,const Canvas &c,unsigned age,unsigned stage,Color ink) {
    const auto &tank=e.ambientTank;
    const int direction=tank.fromRight?-1:1;
    for(unsigned i=0;i<leapCount;++i){
        const unsigned delay=i*leapSpacing;
        if(age<delay || age-delay>=jumpTime)continue;
        const float progress=float(age-delay)/jumpTime;
        const int x=leapX(tank,i,progress);
        const float surface=e.water.surface(x);
        const float rise=4*progress*(1-progress);
        const int y=static_cast<int>(clamp(surface+6-(6+clamp(surface-3,5,18))*rise,3,239));
        const int lift=progress<.5f?1:-1;
        const int tailY=y+static_cast<int>(wave((age-delay)*.043f));
        const Color rim=fade(ink,205), tail=fade(ink,168);
        if(stage==1){
            c.line(x-3*direction,y,x+3*direction,y,rim);
            c.line(x-direction,y-1,x+2*direction,y-1,ink);
            c.pixel(x-4*direction,tailY,tail);
        }else{
            c.line(x-3*direction,y,x-direction,y-2,rim);
            c.line(x-direction,y-2,x+3*direction,y-lift,rim);
            c.line(x+3*direction,y-lift,x+5*direction,y,rim);
            c.line(x+5*direction,y,x+2*direction,y+2,rim);
            c.line(x+2*direction,y+2,x-3*direction,y,rim);
            c.line(x-3*direction,y,x-7*direction,tailY+2,tail);
            c.line(x-3*direction,y,x-7*direction,tailY-2,tail);
            if(stage==3)c.line(x-2*direction,y,x+3*direction,y,fade(ink,147));
        }
        c.pixel(x+2*direction,y-1,ink);
    }
}
void shoal(const Canvas &c,const AmbientTank &tank,unsigned age,unsigned stage,bool deep){
    const int x=encounterX(tank,age,duration(deep?Encounter::bottomSchool:Encounter::silverSchool),82);
    const int depth=deep?187:83, side=tank.fromRight?-1:1;
    if(!c.intersects(depth-18,depth+18))return;
    const Color ink=deep?rgb(111,157,176):rgb(126,174,167);
    for(int i=0;i<(deep?7:11);++i){
        const int ax=x-side*(i*8+(i%3)*4);
        const int ay=depth+(i%4)*7-12+int(wave(age*.003f+i*.47f)*5);
        const int tail=int((age/170+i)%3)-1;
        const Color fin=fade(ink,105+(i%4)*19), belly=fade(ink,154);
        if(stage==1){
            c.pixel(ax+side*2,ay,belly);c.line(ax-side,ay,ax+side,ay,fin);
            c.pixel(ax-side*3,ay+tail,fin);
        }else{
            c.line(ax-side*2,ay,ax+side,ay-2,fin);
            c.line(ax+side,ay-2,ax+side*3,ay,belly);
            c.line(ax+side*3,ay,ax+side,ay+1,belly);
            c.line(ax+side,ay+1,ax-side*2,ay,fin);
            c.line(ax-side*2,ay,ax-side*4,ay+tail,fin);
            if(stage==3)c.line(ax,ay,ax+side*2,ay,belly);
        }
        if(deep)c.pixel(ax+side,ay,fade(ink,220));
    }
}
void bubblesFrom(const HqEngine &e,const Canvas &c,int x,unsigned age,unsigned count,unsigned stage){
    const Color rim=rgb(87,142,146), shine=rgb(149,191,179);
    for(unsigned i=0;i<count;++i){
        const unsigned travel=(age/34+i*19)%157;
        const int y=213-int(travel);
        const int px=x+int(i%3)*7-7+int(8*wave(travel*.095f+i));
        if(y<=e.water.surface(px)+3)continue;
        const bool large=(i&3)==0;
        if(stage==1)sceneMark(c,px,y,large?'o':'.',rim);
        else if(stage==2)c.ellipse(px,y,large?3:2,large?3:2,rim);
        else c.bubble(px,y,large,rim,shine);
    }
}
void spacecraft(const Canvas &c,const AmbientTank &tank,unsigned age,unsigned stage){
    const bool beam=age>=1900 && age<7200;
    const int x=tank.shipX+(age<1900?int(age)*64/1900-64:age>=7200?int(age-7200)*70/2000:0);
    const int y=43+int(wave(age*.003f)*3);
    const Color shell=rgb(154,188,201), glass=rgb(119,178,173);
    if(beam){
        const Color ray=fade(glass,57);
        c.line(x-3,y+8,x-39,199,ray);
        c.line(x+3,y+8,x+39,199,ray);
        for(int i=-3;i<=3;++i){
            const int py=y+13+(age/21+28*(i+3))%138;
            c.pixel(x+i*(py-y)/14,py,fade(glass,146));
        }
    }
    if(stage==1)sceneWord(c,x-10,y,"<==>",shell);
    else{
        c.ellipse(x,y,21,5,shell);c.ellipse(x,y-4,9,5,glass);
        if(stage==3)c.line(x-15,y,x+15,y,fade(shell,151));
        for(int i=-2;i<=2;++i)c.pixel(x+6*i,y+2,((age/160+i+3)%3)==0?glass:shell);
    }
}
void moveBall(HqEngine &e,float dt){
    auto &t=e.ambientTank;
    if(!(e.tank.playActive&1)){
        t.ballX=t.ballY=t.ballVx=t.ballVy=0;t.ballHits=0;
        return;
    }
    const float depth=83.f+55.f*e.tank.ballDepth;
    if(t.ballX==0){t.ballX=155;t.ballY=depth;}
    if(e.now-t.ballRound>25000){t.ballRound=e.now;t.ballHits=0;}
    t.ballVx+=(e.water.currentX(t.ballX,t.ballY)*.8f+(156-t.ballX)*.29f)*dt;
    t.ballVy+=((depth-t.ballY)*3.2f+e.water.currentY(t.ballX,t.ballY)*.7f)*dt;
    t.ballVx*=1-.93f*dt;t.ballVy*=1-1.65f*dt;
    const float x=t.ballX+t.ballVx*dt,y=t.ballY+t.ballVy*dt;
    const float ceiling=clamp(e.water.surface(clamp(x,11,308))+11,12,208);
    t.ballX=clamp(x,11,308);t.ballY=clamp(y,ceiling,216);
    if(x!=t.ballX)t.ballVx*=-.64f;
    if(y!=t.ballY)t.ballVy*=-.57f;
    if(e.now-t.lastBallHit<360)return;
    for(unsigned i=0;i<e.count;++i){
        const auto &f=e.fish[i];
        if(!f.id || !f.arrived || f.leaving)continue;
        if(absolute(f.x-t.ballX)>40 || absolute(f.y-t.ballY)>29)continue;
        const auto nose=fishMouth(e,f,i);
        const float dx=t.ballX-nose.x,dy=t.ballY-nose.y;
        if(dx*dx+dy*dy>144.f)continue;
        t.lastBallHit=e.now;
        t.ballVx=clamp(f.vx*1.5f+dx*3,-125,125);
        t.ballVy=clamp(f.vy*1.3f+dy*4-20,-100,95);
        if(i<HQ_TANK_RESIDENTS){
            t.ballHits|=1u<<i;
            if(__builtin_popcount(t.ballHits)>=3)recordTankAchievement(e,BallTeamAchievement);
        }
        break;
    }
}
}

void initAmbientTank(HqEngine &e) {
    auto &tank=e.ambientTank;
    tank.rng=e.rng^0xa511e9b3u;
    if(!tank.rng)tank.rng=1;
    tank.nextRipple=e.now+firstRipple+drawRandom(tank,rippleRange);
    tank.nextEncounter=e.now+firstEncounter+drawRandom(tank,encounterRange);
}

void updateAmbientTank(HqEngine &e,float dt) {
    auto &tank=e.ambientTank;
    moveBall(e,dt);
    if(playthingRunning(e,Gramophone) && !e.sleep && static_cast<int32_t>(e.now-tank.nextRecordNote)>=0){
        sound(e,HQ_RECORD);tank.nextRecordNote=e.now+22000;
    }
    if(static_cast<int32_t>(e.now-tank.nextRipple)>=0){
        const int x=16+drawRandom(tank,HQ_WIDTH-32);
        const float impulse=2.7f+.18f*drawRandom(tank,16);
        e.water.inject(x,impulse);
        recordTankAchievement(e,RippleAchievement);
        tank.nextRipple=e.now+firstRipple+drawRandom(tank,rippleRange);
    }
    if(tank.active!=Encounter::none){
        const uint32_t age=e.now-tank.started;
        if(tank.active==Encounter::alien && tank.exchangeTarget && age>=4700){
            if(tank.exchangeTarget==e.tank.exchangeId && finishTankExchange(e))tank.exchangeReturned=e.nextFishId-1;
            tank.exchangeTarget=0;
        }
        if(tank.active==Encounter::leaps && age<duration(tank.active)){
            while(tank.landings<leapCount && age>=jumpTime+tank.landings*leapSpacing){
                e.water.inject(leapX(tank,tank.landings,1),3.4f);
                ++tank.landings;
            }
        }
        if(age>=duration(tank.active))tank.active=Encounter::none;
    }
    if(tank.active!=Encounter::none || static_cast<int32_t>(e.now-tank.nextEncounter)<0)return;
    const unsigned last=static_cast<unsigned>(tank.previous);
    constexpr unsigned encounterCount=6;
    const unsigned pick=last?(last+drawRandom(tank,encounterCount-1))%encounterCount:drawRandom(tank,encounterCount);
    tank.active=tank.previous=static_cast<Encounter>(1+pick);
    if(canExchange(e) && drawRandom(tank,4)==0){
        tank.active=Encounter::alien;tank.exchangeTarget=e.tank.exchangeId;
        tank.exchangeReturned=0;
        for(unsigned i=0;i<tankResidents(e);++i)if(e.fish[i].id==tank.exchangeTarget){
            tank.shipX=clamp(e.fish[i].x,49,265);
        }
    }else recordTankAchievement(e,pick<3?FirstEncounterAchievement+pick:SilverSchoolAchievement+pick-3);
    if(tank.active==Encounter::shadow && playthingRunning(e,Gramophone))
        recordTankAchievement(e,WhaleRecordAchievement);
    tank.started=e.now;
    tank.fromRight=drawRandom(tank,2)!=0;
    tank.landings=0;
    tank.nextEncounter=e.now+firstEncounter+drawRandom(tank,encounterRange);
}

void drawAmbientTank(const HqEngine &e,const Canvas &c,unsigned stage,bool foreground) {
    const auto &tank=e.ambientTank;
    const unsigned age=e.now-tank.started;
    if(foreground){
        if(tank.active==Encounter::leaps)leaps(e,c,age,stage,rgb(155,213,203));
        return;
    }
    const auto ink=habitats[e.region].primary;
    if(tank.active==Encounter::shadow)shadow(c,tank,age,stage,ink);
    else if(tank.active==Encounter::plankton)plankton(c,tank,age,stage,ink);
    else if(tank.active==Encounter::silverSchool || tank.active==Encounter::bottomSchool)
        shoal(c,tank,age,stage,tank.active==Encounter::bottomSchool);
    else if(tank.active==Encounter::bubbleCurtain)
        bubblesFrom(e,c,tank.fromRight?243:76,age,14,stage);
    else if(tank.active==Encounter::alien)spacecraft(c,tank,age,stage);
}
void drawTankPlaythings(const HqEngine &e,const Canvas &c,unsigned stage){
    const auto &t=e.ambientTank;
    const unsigned active=e.tank.playActive;
    if((active&1) && t.ballX){
        const int x=int(t.ballX+.5f),y=int(t.ballY+.5f);
        const Color edge=rgb(202,128,107),light=rgb(240,202,139);
        if(stage==1)c.bubble(x,y,true,edge,light);
        else{
            if(stage==3)for(int dy=-4;dy<=4;++dy){
                const int half=dy<-2 || dy>2?3:5;
                c.line(x-half,y+dy,x+half,y+dy,fade(edge,111+(dy+4)*9));
            }
            c.ellipse(x,y,6,5,edge);
            c.line(x-4,y+2,x+3,y-3,light);
            c.pixel(x-2,y-3,light);
        }
    }
    if(active&(1u<<Gramophone)){
        const Color cabinet=rgb(105,86,79), horn=rgb(169,136,93);
        if(stage==1){
            sceneWord(c,266,221,"[==]",cabinet);
            sceneWord(c,282,200,"/<",horn);
            sceneMark(c,280,208,'|',horn);
        }else{
            c.line(265,219,287,219,cabinet);c.line(265,224,287,224,cabinet);
            c.line(265,219,265,224,cabinet);c.line(287,219,287,224,cabinet);
            if(stage==3)for(int y=220;y<224;++y)c.line(266,y,286,y,fade(cabinet,143));
            c.ellipse(275,218,8,2,horn);
            c.line(281,216,281,205,horn);c.line(281,205,292,199,horn);
            c.ellipse(292,200,4,6,horn);
        }
        if(playthingRunning(e,Gramophone)){
            c.pixel(270+e.now/190%8,218,horn);
            const int rise=e.now/210%13;
            c.pixel(292+rise/2,190-rise,fade(horn,168-rise*8));
        }
    }
    if(active&(1u<<BubbleTower)){
        const Color glass=rgb(82,149,154);
        if(stage==1){
            sceneWord(c,31,222,"[_]",glass);
            sceneWord(c,32,212,"|:|",fade(glass,187));
        }else{
            c.ellipse(39,223,10,3,glass);
            c.line(34,221,34,211,glass);c.line(44,221,44,211,glass);
            c.line(34,211,44,211,glass);
            if(stage==3)c.line(35,219,43,219,fade(glass,144));
        }
        if(playthingRunning(e,BubbleTower))bubblesFrom(e,c,39,e.now,7,stage);
    }
}
}
