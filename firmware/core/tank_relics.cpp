#include "tank.h"
#include "character_scene.h"
#include "fish_db.h"

namespace hq {
float tankRhythm(const HqEngine &e,const Fish &f){
    const auto &t=e.tank;
    const unsigned age=e.now-t.audioBeatAt;
    const unsigned social=36+(f.species*17+fish_db[f.species].rarity*5)%35;
    if(!t.enabled || t.audioBeatStrength<2 || age>=1180 || social<50 || f.social<.46f ||
       e.scare || e.sleep || e.tank.nightQuiet>.50f || f.pellet || !f.arrived || f.leaving || f.species==7)return 0;
    return wave(age*.023f+f.id*.36f)*(1180-age)/1180.f;
}
bool scanningRelic(const HqEngine &e,const Fish &f){
    return relicActive(e,FloppyRelic) && f.curiosity>=.61f &&
        (e.now+f.id*1241u)%17000u<3900u;
}
static int beaconEnd(const HqEngine &e){
    const unsigned time=e.now%10000;
    return 74+int(time)*67/1600;
}
bool holoFishLit(const HqEngine &e,const Fish &f){
    if(!relicActive(e,HoloBeacon) || e.now%10000>=1600 || f.x>287 || f.x<70)return false;
    const auto slope=(210.f-beaconEnd(e))/215.f;
    return absolute(f.y-(210.f+slope*(f.x-289)))<10;
}
void drawTankRelics(const HqEngine &e,const Canvas &c,unsigned stage,bool front){
    const unsigned now=e.now;
    const Color green=rgb(105,192,157),aqua=rgb(104,177,205),bone=rgb(140,138,149);
    if(front){
        for(unsigned i=0;i<e.count;++i){
            const auto &f=e.fish[i];
            if(!f.id || !f.arrived || !scanningRelic(e,f) || absolute(f.x-247)>29 || absolute(f.y-182)>18)continue;
            const int x=int(f.x)-5,y=int(f.y)-14;
            c.bubble(x-5,y+3,false,fade(aqua,147),aqua);
            sceneWord(c,x,y,((now/510+i)&1)?"?":"0xA7",fade(aqua,215));
        }
        return;
    }
    if(relicActive(e,BinaryKelp) && c.intersects(103,236)){
        for(unsigned i=6;i<=8;++i){
            auto prior=weedPoint(e,i,0);
            for(unsigned step=1;step<=8;++step){
                const auto p=weedPoint(e,i,step/8.f);
                const Color ink=(step+i)&1?green:aqua;
                const char bit=((step+now/850+i)&1)?'1':'0';
                if(stage==1)sceneMark(c,int(p.x),int(p.y),bit,fade(ink,145+step*11));
                else{
                    c.line(int(prior.x),int(prior.y),int(p.x),int(p.y),fade(ink,128+step*9),stage==3);
                    if(stage==2){
                        if(!(step%2))sceneMark(c,int(p.x)+3,int(p.y),bit,ink);
                    }else{
                        c.line(int(p.x)-2,int(p.y)+1,int(p.x)+2,int(p.y)-2,fade(ink,191));
                        if(step>=6)sceneMark(c,int(p.x)+4,int(p.y),bit,ink);
                    }
                }
                prior=p;
            }
            const auto tip=weedTip(e,i);
            const unsigned age=(now+i*811u)%3100u;
            if(age<1450)c.bubble(int(tip.x)+int(wave(age*.004f)*3),int(tip.y)-age/62,false,green,aqua);
        }
    }
    if(relicActive(e,FiberCoral) && c.intersects(157,230)){
        constexpr int ends[][2]={{62,178},{72,164},{86,157},{95,166},{105,177},{112,193}};
        for(unsigned i=0;i<6;++i){
            const int jointX=79+i*3,jointY=199-i%3*4;
            const int x=ends[i][0],y=ends[i][1];
            const Color trunk=fade(i%2?green:aqua,143);
            c.line(87,226,jointX,jointY,trunk);
            c.line(jointX,jointY,x,y,trunk,stage==3);
            c.line((x+jointX)/2,(y+jointY)/2,x+(i<3?9:-9),y+1,fade(trunk,156));
            const unsigned pulse=(now/15+i*21)%100;
            c.pixel(jointX+(x-jointX)*int(pulse)/100,jointY+(y-jointY)*int(pulse)/100,fade(aqua,235));
            if(stage==1)sceneMark(c,x,y,'+',green);else c.pixel(x,y,green);
        }
    }
    if(relicActive(e,InvertedKelp) && c.intersects(0,154)){
        auto ribbon=c;ribbon.opacity=172;
        for(unsigned i=0;i<6;++i){
            const int x=170+i*14;
            const float surface=e.water.surface(x);
            float touch=0;
            for(unsigned j=0;j<e.count;++j){
                const auto &f=e.fish[j];
                if(f.id && f.arrived && absolute(f.x-x)<20 && f.y>surface && f.y<surface+54)
                    touch+=f.vx*.095f;
            }
            int lastX=x,lastY=int(surface)+3;
            for(unsigned j=1;j<=7;++j){
                const int y=int(surface)+3+j*(5+i%3);
                const int xx=x+int(wave(now*.0027f-i*.53f-j*.8f)*j*1.4f+clamp(touch,-9,9)*j/7);
                if(stage==1)sceneMark(ribbon,xx,y,'~',fade(aqua,151-j*8));
                else ribbon.line(lastX,lastY,xx,y,fade(aqua,151-j*8),stage==3);
                lastX=xx;lastY=y;
            }
        }
    }
    if(relicActive(e,FloppyRelic) && c.intersects(199,232)){
        const bool reading=now%4700<350;
        if(stage==1){
            sceneWord(c,235,205,"/==]",bone);
            sceneWord(c,232,213,"|__|",fade(bone,158));
            sceneWord(c,231,221,reading?"[.*]":"[..]",reading?green:bone);
        }else{
            if(stage==3)for(int y=207;y<=223;++y)
                c.line(234-(y-207)/4,y,252-(y-207)/5,y,fade(bone,98+(y%4)*12));
            c.line(230,224,251,225,bone);c.line(230,224,234,204,bone);
            c.line(234,204,250,201,bone);c.line(250,201,255,208,bone);c.line(255,208,251,225,bone);
            c.line(239,206,246,205,fade(bone,166));c.line(237,215,247,213,fade(bone,166));
            if(reading)c.pixel(249,218,green);
        }
    }
    if(relicActive(e,HoloBeacon)){
        const unsigned sweep=now%10000;
        const Color outline=fade(aqua,163);
        if(stage==1){
            sceneMark(c,289,207,'O',green);
            sceneWord(c,284,218,"/|\\",outline);
            sceneWord(c,281,225,"[___]",outline);
        }else{
            if(stage==3)for(int y=213;y<227;++y)
                c.line(289-(y-210)/3,y,289+(y-210)/2,y,fade(aqua,116));
            c.line(280,227,302,227,outline);c.line(282,227,289,208,outline);
            c.line(289,208,298,227,outline);c.ellipse(289,207,4,2,green);
        }
        if(sweep<1600){
            const int y=beaconEnd(e);
            if(stage==1)for(int x=88;x<285;x+=13)
                sceneMark(c,x,y+(210-y)*(x-74)/215,'.',fade(aqua,106));
            else for(int ray=-2;ray<=2;++ray)
                if(stage==3 || ray%2==0)c.line(289,210,74,y+ray*5,fade(aqua,34+(2-absolute(ray))*8),stage==3);
        }
    }
    if(relicActive(e,Atlantis) && c.intersects(177,231)){
        for(int x=126;x<206;x+=17){
            const int top=x%3==0?196:180+(x%4)*3;
            if(stage==1){
                for(int y=top;y<225;y+=6)sceneMark(c,x,y,'|',bone);
                sceneMark(c,x,225,'=',bone);
            }else{
                if(stage==3)for(int col=1;col<4;++col)c.line(x+col,225,x+col,top+2,fade(bone,132));
                c.line(x,225,x,top,bone);c.line(x+4,225,x+4,top+2,fade(bone,153));
                c.line(x-2,225,x+7,225,bone);
            }
        }
        c.line(143,186,164,177,fade(bone,174));c.line(164,177,188,189,fade(bone,174));
        if(stage==1)sceneWord(c,149,218,"[A]",fade(green,118));
        else c.ellipse(165,210,9,10,fade(aqua,112));
    }
    if(growthHas(e,LuminousSpores) && c.intersects(34,232)){
        for(unsigned i=0;i<6;++i){
            if(e.grass[0][i]<48)continue;
            const unsigned age=(now+(i+1)*1279)%6800;
            if(age>3000)continue;
            const auto tip=weedTip(e,i*3+1);
            const int x=int(tip.x+wave(age*.004f)*5),y=int(tip.y)-int(age)/77;
            const Color ink=fade(green,220-age/21);
            c.pixel(x,y,ink);
            if(stage==3)c.pixel(x+1,y-1,fade(ink,99));
        }
    }
}
Color tankFilterPixel(Color p,unsigned filter,int y){
    if(!p || !filter)return p;
    const unsigned r=p>>11,g=(p>>5)&63,b=p&31;
    if(filter==1)return (y&1) ? Color(((r*3>>2)<<11)|((g*3>>2)<<5)|(b*3>>2)) : p;
    const unsigned level=(r*3+g*3+b)/10;
    if(filter==2){
        const unsigned l=level<6?level/3:(level*4/3>31?31:level*4/3);
        return Color((l/8<<11)|(l*2<<5)|(l/4));
    }
    if(filter==3)return Color((level<<11)|(level*2<<5)|level);
    return Color((level*2/5<<11)|(level*3/2<<5)|(level*3/5));
}
}
