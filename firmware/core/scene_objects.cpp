#include "scene_objects.h"
#include "local_environment.h"
#include "layout.h"
#include "character_scene.h"
#include "social.h"
#include "shop_models.h"

namespace hq {
namespace {
void echoRing(const Canvas &c,int x,int y,unsigned stage,Color rim,bool visit,uint32_t now) {
    if(!c.intersects(y-20,y+21))return;
    const Color back=fade(rim,121);
    if(stage==1) {
        sceneWord(c,x-4,y-14,"~~",rim);sceneWord(c,x-4,y+14,"__",back);
        for(int dy=-9;dy<=9;dy+=6) {
            const int offset=dy==-9 || dy==9?6:8;
            sceneMark(c,x-offset,y+dy,'(',back);sceneMark(c,x+offset,y+dy,')',rim);
        }
    } else {
        c.ellipse(x,y,8,15,back);c.ellipse(x+2,y,8,15,rim);
        if(stage==3) {
            for(int dy=-10;dy<=10;dy+=5)c.line(x+8,y+dy,x+10,y+dy,fade(rim,193));
            c.line(x-2,y-16,x+4,y-16,rim);c.line(x-2,y+16,x+3,y+16,back);
        }
    }
    if(visit) {
        const int gap=(now%1450)/240;
        const Color echo=fade(rim,176-gap*21);
        if(stage==1){sceneMark(c,x-12-gap,y,'(',echo);sceneMark(c,x+13+gap,y,')',echo);}
        else c.ellipse(x+2,y,11+gap,16+gap/2,echo);
    }
}
void shipwreck(const Canvas &c,int x,int y,unsigned stage,bool visit,uint32_t visitAge=0,Point up={0,-1}) {
    if(!c.intersects(y-23,y+31))return;
    const Color wood=rgb(134,102,78), beam=rgb(193,152,101);
    const Color port=visit?rgb(208,226,152):rgb(116,154,139);
    if(stage==1){
        sceneWord(c,x-11,y-15,"|>",beam); sceneWord(c,x-16,y-10,"/|",wood);
        sceneWord(c,x-26,y-5,"\\__   __/",beam);
        sceneWord(c,x-19,y,"\\_[   ]/",port);
        sceneWord(c,x-14,y+5,"\\____/",wood);
        sceneWord(c,x-11,y+10,"====",wood);
        sceneWord(c,x-9,y+17,"/  |",wood);
        sceneMark(c,x-12,y+22,'/',wood);sceneMark(c,x+6,y+22,'|',wood);
    } else {
        if(stage==3) for(int row=0;row<11;++row) {
            const int left=x-25+row,right=x+22-row;
            const Color shade=fade(wood,130+((row+1)%4)*20);
            // The arch is left open across all three projections.
            c.line(left,y-4+row,x-7,y-4+row,shade);
            c.line(x+7,y-4+row,right,y-4+row,shade);
            if(row>7)c.line(x-7,y-4+row,x+7,y-4+row,shade);
        }
        c.line(x-26,y-7,x-15,y+7,beam);c.line(x-15,y+7,x+11,y+10,wood);
        c.line(x+11,y+10,x+23,y-7,beam);c.line(x+23,y-7,x+8,y-5,beam);
        c.line(x-26,y-7,x-9,y-5,beam);
        c.line(x-8,y+4,x-7,y-3,port);c.line(x-7,y-3,x-2,y-7,port);
        c.line(x-2,y-7,x+4,y-6,port);c.line(x+4,y-6,x+7,y-2,port);c.line(x+7,y-2,x+8,y+4,port);
        c.line(x-12,y-6,x-9,y-22,wood);c.line(x-9,y-21,x-1,y-19,beam);
        c.line(x-1,y-19,x-10,y-16,wood);c.line(x-10,y-16,x-19,y-7,wood);
        c.line(x-10,y+9,x-16,y+26,wood);c.line(x+8,y+10,x+10,y+26,wood);
    }
    if(visit) {
        const float travel=(visitAge%1500)*.006f;
        const float sway=.65f*wave(travel*.8f);
        const int bx=int(x+6+up.x*travel-up.y*sway+.5f);
        const int by=int(y-11+up.y*travel+up.x*sway+.5f);
        c.bubble(bx,by,false,port,stage==1?port:rgb(228,239,187));
    }
}
void mill(const Canvas &c,int x,int y,unsigned stage,bool visit,uint32_t now,int direction=1,uint32_t visitAge=0) {
    const int foot=static_cast<int>(clamp(232-y,17,48));
    if(!c.intersects(y-20,y+foot+2))return;
    const Color shaft=rgb(91,137,142), tip=visit?rgb(244,224,141):rgb(210,180,124);
    if(stage==1) {
        for(int dy=6;dy<foot;dy+=5)sceneMark(c,x,y+dy,'|',shaft);
        sceneWord(c,x-5,y+foot,"/_>",shaft);
    } else {
        c.line(x,y,x-2,y+foot-1,shaft);c.line(x-8,y+foot,x+5,y+foot,shaft);
        if(stage==3)c.line(x+1,y+4,x,y+foot-2,fade(tip,135));
    }
    const float phase=(now%6000)*.001047198f;
    for(int i=0;i<3;++i) {
        float angle=phase+i*2.0943951f, dx=wave(angle+1.5707963f), dy=wave(angle);
        if(stage==1) {
            const char blade=absolute(dx)>.85f?'-':absolute(dy)>.85f?'|':dx*dy>0?92:'/';
            sceneMark(c,x+dx*5,y+dy*5,blade,shaft);
            sceneMark(c,x+dx*10,y+dy*10,blade,tip);
            if(absolute(dx)>.75f) sceneMark(c,x+dx*13,y+dy*13,dx>0?'>':'<',tip);
            else sceneMark(c,x+dx*13,y+dy*13,dy>0?'v':'^',tip);
        } else {
            int tx=x+dx*12,ty=y+dy*12;
            c.line(x,y,tx,ty,shaft);
            c.line(tx,ty,x+dx*9-dy*4,y+dy*9+dx*4,tip);
            c.line(x+dx*9-dy*4,y+dy*9+dx*4,x+dx*4,y+dy*4,tip);
            if(stage==3)c.line(x+dx*5,y+dy*5,x+dx*10-dy*2,y+dy*10+dx*2,tip);
        }
    }
    if(stage==1) sceneMark(c,x,y,'o',tip);else c.ellipse(x,y,2,2,tip);
    if(visit) {
        const int drift=(visitAge/120)%9;
        if(stage==1)sceneWord(c,x+direction*(8+drift)-2,y-16,"~~",fade(tip,145));
        else {c.line(x+direction*(4+drift),y-16,x+direction*(10+drift),y-16,fade(tip,145));c.pixel(x+direction*(13+drift),y-17,tip);}
    }
}
}

void propPortrait(const Canvas &c,int x,int y,unsigned item,unsigned stage) {
    if(item==0) echoRing(c,x,y,stage,rgb(94,199,208),false,1500);
    else if(item==1) shipwreck(c,x,y,stage,false);
    else if(item==2) mill(c,x,y,stage,false,1500);
}

// Each type has its own trace family and stagger. Even where two sources overlap,
// both remain legible without covering the black water with a filled tint.
void fieldPatterns(const HqEngine &e,const Canvas &c,unsigned stage) {
    constexpr int spots[][2]={{-17,-7},{9,10},{-3,-17},{21,-3},{-26,6},{2,1},{16,16},{-12,15},{29,7},{-20,-14}};
    constexpr unsigned items[]={0,1,3};
    constexpr Color tones[]={rgb(216,147,67),rgb(74,181,205),rgb(145,116,179)};
    for(unsigned object=0;object<3;++object) {
        if(!(e.shopActive&(1u<<items[object])))continue;
        const auto source=layoutSource(e,object);
        const unsigned level=layoutStrength(e,object);
        if(!c.intersects(int(source.y)-23,int(source.y)+23))continue;
        for(unsigned j=0;j<4+2*level;++j) {
            const int drift=int((e.now/950+j)%4);
            const int dx=spots[j][0],dy=spots[j][1];
            const int x=int(source.x)+(object==1?-dx+drift:dx)+(object==2?4:0);
            const int y=int(source.y)+(object==2?-dy:dy)-(object==0?drift:0);
            if(!c.intersects(y-3,y+3))continue;
            const float strength=equipmentFieldStrength(e,object,float(x),float(y));
            if(strength<.12f)continue;
            const unsigned opacity=unsigned(clamp(37+strength*49+(j%3)*6,30,125));
            const Color ink=fade(tones[object],opacity);
            if(stage==1) sceneMark(c,x,y,object==0?'~':object==1?'=':'/',ink);
            else if(object==2) {
                c.line(x-2,y+2,x+2,y-2,ink);
                if(stage==3)c.pixel(x+4,y-2,fade(ink,155));
            } else if(object==1) {
                c.line(x-3,y,x+1,y,ink);
                c.line(x,y+2,x+3,y+2,fade(ink,179));
            } else {
                c.line(x-3,y+1,x-1,y-1,ink);c.line(x-1,y-1,x+2,y,ink);
                if(stage==3)c.pixel(x+3,y,fade(ink,175));
            }
        }
    }
}

static void powerPorts(const HqEngine &e,const Canvas &c,unsigned object,unsigned stage) {
    constexpr int below[]={8,8,9};
    constexpr Color inks[]={rgb(219,173,95),rgb(95,191,208),rgb(173,142,206)};
    const auto p=layoutAnchor(e,object);
    const unsigned strength=layoutStrength(e,object);
    const int x=int(p.x)-3,y=int(p.y)+below[object];
    for(unsigned i=0;i<strength;i++) {
        if(stage==1) sceneMark(c,x+3*i,y,'.',inks[object]);
        else {c.pixel(x+3*i,y,inks[object]);if(stage==3)c.pixel(x+3*i,y+1,fade(inks[object],112));}
    }
}
void apparatus(const HqEngine &e,const Canvas &c,const Habitat &h,unsigned stage) {
    for(unsigned item=0;item<HQ_SHOP_ITEMS;++item) {
        if(!((e.tank.enabled?e.tank.installed:e.shopActive)&(1u<<item))) continue;
        const bool running=(e.shopActive&(1u<<item))!=0;
        const bool adjustable=item==0 || item==1 || item==3;
        const unsigned object=item==3?2:item;
        const Point p=adjustable?layoutAnchor(e,object):equipmentAnchor(item);
        fixture(c,p.x,p.y,item,stage);
        if(adjustable && running)powerPorts(e,c,object,stage);
        if(e.tank.enabled && running){
            constexpr Color lights[]={rgb(222,202,130),rgb(118,204,210),rgb(134,201,132),rgb(153,140,214),
                                      rgb(138,188,205),rgb(221,175,116),rgb(229,170,93),rgb(137,200,226)};
            const int phase=(e.now/130+item*3)%8;
            const int x=int(p.x),y=int(p.y);
            const Color ink=lights[item];
            if(stage==1)sceneMark(c,x+(phase-4)*2,y-8,item==1||item==4?'>':item==6?'.':'+',ink);
            else if(item==1 || item==4) {
                const float angle=phase*.785398f;
                for(int blade=0;blade<3;++blade){
                    const float spoke=angle+blade*2.094395f;
                    c.line(x,y,x+int(7*wave(spoke+1.570796f)),y+int(7*wave(spoke)),ink);
                }
            } else if(item==6) c.pixel(x,y+7+phase,ink);
            else {
                c.line(x-7+phase,y-7,x-4+phase,y-7,fade(ink,160+phase*12));
                if(stage==3)c.pixel(x-5+phase,y-8,fade(ink,104));
            }
        }
    }
    for(unsigned item=0;item<3;++item) {
        if(!(e.propActive&(1u<<item))) continue;
        const Point p=layoutAnchor(e,item+3);
        const Fish *visitor=nullptr;
        for(unsigned i=0;i<e.count;++i) {
            const Fish &f=e.fish[i];
            if(f.interaction==3 && f.deviceItem==item && (f.devicePhase==1 || f.devicePhase==2) &&
               absolute(f.x-p.x)<39 && absolute(f.y-p.y)<(item==2?38:29)) {
                visitor=&f;break;
            }
        }
        const bool visit=visitor!=nullptr;
        const uint32_t age=visit?e.now-visitor->devicePhaseAt:0;
        if(item==0)echoRing(c,p.x,p.y,stage,fade(rgb(106,211,201),visit?232:174),visit,age);
        else if(item==1)shipwreck(c,p.x,p.y,stage,visit,age,bubbleUp(e.water));
        else mill(c,p.x,p.y,stage,visit,e.now,visit && visitor->socialDir<0?-1:1,age);
    }
    // Use the paired animals themselves so the marks keep up with a moving school.
    for(unsigned i=0;i<e.count;++i) {
        const Fish &a=e.fish[i];
        if(!a.id || a.partnerId<=a.id || (a.interaction!=1 && a.interaction!=2)) continue;
        for(unsigned j=0;j<e.count;++j) {
            const Fish &b=e.fish[j];
            if(b.id!=a.partnerId || b.partnerId!=a.id || b.species!=a.species)continue;
            const int x=(a.x+b.x)*.5f,y=(a.y+b.y)*.5f-9;
            const Color glint=fade(h.primary,114);
            if(a.interaction==2){
                const Point up=bubbleUp(e.water);
                const float travel=(e.now%1400)*.0035f,sway=.5f*wave(travel);
                c.bubble(int(x+travel*up.x-up.y*sway+.5f),int(y+travel*up.y+up.x*sway+.5f),
                         false,glint,stage==1?glint:fade(h.primary,167));
            } else if(stage==1)sceneMark(c,x,y,'=',glint);
            else {c.line(x-2,y-1,x+1,y-1,glint);c.line(x-1,y+1,x+2,y+1,glint);}
            break;
        }
    }
}

// Only the near lip crosses the animal. The open aperture preserves its markings.
void deviceLip(const HqEngine &e,const Fish &f,const Canvas &c,unsigned stage) {
    if(f.interaction!=3 || f.deviceItem>1 || !(e.propActive&(1u<<f.deviceItem)) ||
       (f.devicePhase!=1 && f.devicePhase!=2))return;
    const Point p=layoutAnchor(e,3+f.deviceItem);
    if(absolute(f.x-p.x)>16 || absolute(f.y-p.y)>12)return;
    const int x=int(p.x),y=int(p.y);
    if(f.deviceItem==0) {
        const Color rim=rgb(110,191,182);
        if(stage==1)sceneMark(c,x+8,y,')',rim);
        else {c.line(x+9,y-5,x+10,y-2,rim);c.line(x+10,y-2,x+10,y+4,rim);}
    }else{
        const Color arch=rgb(155,139,100);
        if(stage==1)sceneMark(c,x+7,y,']',arch);
        else {c.line(x+5,y-5,x+7,y-2,arch);c.line(x+7,y-2,x+8,y+3,arch);}
    }
}

void morsel(const Canvas &c,int x,int y,unsigned kind,unsigned stage) {
    if(kind>=HQ_FOODS || !c.intersects(y-4,y+4))return;
    constexpr Color colours[]={rgb(255,195,61),rgb(113,246,107),rgb(255,111,116),rgb(162,145,255)};
    constexpr uint8_t stencil[][7]={
        {0x1c,0x3e,0x7f,0x7f,0x7f,0x3e,0x1c},
        {0x03,0x0f,0x1f,0x3e,0x7c,0x78,0x60},
        {0x1f,0x3f,0x70,0x60,0x60,0x73,0x3e},
        {0x08,0x1c,0x3e,0x7f,0x3e,0x1c,0x08},
    };
    const Color ink=colours[kind];
    const Color fill=stage==3?fade(ink,205):stage==1?fade(ink,176):fade(ink,100);
    for(int row=0;row<7;++row){
        if(!c.intersects(y+row-3,y+row-3))continue;
        const unsigned band=stencil[kind][row];
        for(int col=0;col<7;++col){
            const unsigned bit=1u<<col;
            if(!(band&bit))continue;
            const bool inner=row>0 && row<6 && col>0 && col<6 &&
                (stencil[kind][row-1]&bit) && (stencil[kind][row+1]&bit) &&
                (band&(bit>>1)) && (band&(bit<<1));
            c.pixel(x+col-3,y+row-3,inner?fill:ink);
        }
    }
}
}
