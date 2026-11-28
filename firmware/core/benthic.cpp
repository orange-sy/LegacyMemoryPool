#include "benthic.h"
#include "tank.h"
#include "character_scene.h"

namespace hq {
namespace {
constexpr uint32_t retryMs=30000;
constexpr unsigned trustToStay=12;
constexpr unsigned floorY=220;

void resetAnimal(Benthic &animal,uint32_t wait){
    animal={};
    animal.remaining=wait;
}
bool hasGrass(const HqEngine &e){
    for(const auto amount:e.grass[0])if(amount>=34)return true;
    return false;
}
void feedAnimal(HqEngine &e,Benthic &animal,unsigned fullness,unsigned trust){
    animal.satiety=clamp(animal.satiety+fullness,0,100);
    animal.trust=clamp(animal.trust+trust,0,100);
    animal.growth=clamp(animal.growth+40000,0,adultGrowth);
    if(animal.meals<255)++animal.meals;
    animal.action=BedEat;
    animal.actionUntil=e.now+1400;
    e.dirty=e.urgent=true;
}
unsigned closestFood(const HqEngine &e,float x,float reach){
    unsigned nearest=12;
    for(unsigned i=0;i<12;++i){
        const auto &food=e.food[i];
        const float distance=absolute(food.x-x);
        if(food.live && food.y>=210 && distance<reach){nearest=i;reach=distance;}
    }
    return nearest;
}
float home(unsigned type){return type==0?82.f:225.f;}
}

void tickBenthic(HqEngine &e,uint32_t runtime,float dt){
    if(!e.tank.enabled || !(e.discovered&(1u<<11)))return;
    for(unsigned type=0;type<benthicCount;++type){
        auto &a=e.tank.benthic[type];
        const unsigned flag=1u<<type;
        if(a.state!=BenthicResident){
            a.remaining=a.remaining>runtime?a.remaining-runtime:0;
            if(!a.remaining){
                if(a.state==BenthicVisitor){
                    resetAnimal(a,retryMs);
                    e.dirty=e.urgent=true;
                }else if(type==0 || hasGrass(e)){
                    a.id=e.nextFishId++;a.state=BenthicVisitor;a.remaining=benthicVisitMs;
                    a.satiety=26;a.x=home(type);a.goal=a.x;
                    e.tank.benthicSeen|=flag;
                    e.dirty=e.urgent=true;
                }
            }
        }
        if(!a.id)continue;
        if(a.x<17 || a.x>302)a.x=a.goal=home(type);
        if(a.state==BenthicResident && a.satiety>=20 && a.growth<adultGrowth && runtime){
            a.growth=clamp(a.growth+(runtime>1000?1000:runtime),0,adultGrowth);
            e.dirty=true;
        }
        if(e.scare && type==0){
            a.action=BedHide;a.goal=home(type);
        }else if(e.now-a.actionUntil<0x80000000u || a.action!=BedEat){
            const unsigned pellet=a.satiety<88?closestFood(e,a.x,type==0?92.f:63.f):12;
            if(pellet<12){
                a.goal=e.food[pellet].x;
                if(absolute(a.goal-a.x)<9){
                    e.food[pellet].live=false;
                    feedAnimal(e,a,34,12);
                }else a.action=BedWalk;
            }else if(e.now-a.decisionAt<0x80000000u){
                a.decisionAt=e.now+(type==0?2300:3600);
                a.action=BedRest;
                if(type==1 && a.satiety<62){
                    unsigned clump=6;
                    float distance=120;
                    for(unsigned i=0;i<6;++i){
                        const float x=weedPoint(e,3*i+1,0).x;
                        if(e.grass[0][i]>=34 && absolute(x-a.x)<distance){
                            clump=i;distance=absolute(x-a.x);a.goal=x;
                        }
                    }
                    if(clump<6){
                        if(distance<10){
                            --e.grass[0][clump];
                            a.satiety=clamp(a.satiety+7,0,100);
                            if(a.state==BenthicResident){
                                a.growth=clamp(a.growth+12000,0,adultGrowth);
                            }
                            a.action=BedGraze;
                            e.dirty=true;
                        }else a.action=BedWalk;
                    }
                }
                if(a.action==BedRest){
                    const float reach=type==0?46.f:27.f;
                    a.goal=home(type)+wave((e.now/1000+a.id%19u)*.83f)*reach;
                    a.action=BedWalk;
                }
            }
        }
        a.goal=clamp(a.goal,18,301);
        const float dx=a.goal-a.x;
        if(absolute(dx)>1 && a.action!=BedEat && a.action!=BedGraze){
            a.right=dx>0;
            const float step=(a.action==BedHide?42.f:type==0?22.f:9.f)*dt;
            a.x+=clamp(dx,-step,step);
        }else if(a.action==BedWalk || (a.action==BedHide && !e.scare))a.action=BedRest;
    }
}

void digestBenthic(HqEngine &e,unsigned amount){
    for(auto &animal:e.tank.benthic)if(animal.id && animal.satiety){
        animal.satiety=animal.satiety>amount?animal.satiety-amount:0;
        e.dirty=true;
    }
}

bool careBenthic(HqEngine &e,unsigned type,unsigned action,uint32_t id){
    if(type>=benthicCount || !id)return false;
    auto &animal=e.tank.benthic[type];
    if(animal.id!=id)return false;
    if(action==BedAdopt){
        if(animal.state!=BenthicVisitor || animal.trust<trustToStay || !animal.meals)return false;
        animal.state=BenthicResident;
        animal.remaining=0;
        e.tank.benthicKept|=1u<<type;
    }else if(action==BedRelease){
        resetAnimal(animal,retryMs);
    }else if(action==BedFeed){
        if(animal.satiety>=88 || !e.foodStock[e.selectedFood] || closestFood(e,animal.x,13)<12)return false;
        unsigned grain=0;while(grain<12 && e.food[grain].live)++grain;
        if(grain==12)return false;
        e.food[grain]={clamp(animal.x+6,18,301),212,true,e.selectedFood};
        e.bottomTime[grain]=0;e.foodDrift[grain]=0;
        --e.foodStock[e.selectedFood];
        e.lastTouch=e.now;
    }else return false;
    e.dirty=e.urgent=true;
    return true;
}

void benthicStatus(const HqEngine &e,uint8_t *out){
    out[0]=e.tank.benthicSeen;out[1]=e.tank.benthicKept;
    for(unsigned i=0;i<benthicCount;++i){
        const auto &a=e.tank.benthic[i];
        auto *row=out+2+i*12;
        for(unsigned b=0;b<4;++b)row[b]=a.id>>(8*b);
        row[4]=a.state;row[5]=a.growth/(adultGrowth/100);row[6]=a.satiety;
        row[7]=a.trust;row[8]=a.meals;row[9]=a.action;
        row[10]=a.state==BenthicVisitor && a.meals && a.trust>=trustToStay;
        row[11]=a.state==BenthicVisitor?(a.remaining+999)/1000:0;
    }
}

void drawBenthicSpecimen(const Canvas &c,unsigned type,unsigned stage,int x,int y,bool right,float size,unsigned foot){
    const Color body=type==0?rgb(207,119,99):rgb(103,180,148);
    const Color edge=type==0?rgb(245,175,116):rgb(164,224,158);
    const Color shade=fade(body,128);
    const int direction=right?1:-1;
    auto xx=[&](int value){return x+int(direction*value*size);};
    auto yy=[&](int value){return y+int(value*size);};
    auto stroke=[&](int a,int b,int p,int q,Color color){c.line(xx(a),yy(b),xx(p),yy(q),color);};
    if(!c.intersects(yy(-17),yy(5)))return;
    if(stage==1){
        if(type==0){
            sceneWord(c,x-12,y-8,"{o=o}",edge);
            sceneWord(c,x-10,y-2,foot?"//\\\\":"\\\\//",body);
            sceneMark(c,xx(13),yy(-6),right?'>':'<',edge);
        }else{
            sceneMark(c,xx(-4),yy(-8),'@',edge);
            sceneWord(c,x-10,y-2,"~__",body);
            sceneMark(c,xx(11),yy(-8),':',edge);
        }
        return;
    }
    const bool filled=stage==3;
    auto oval=[&](int px,int py,int rx,int ry,Color color,bool solid){
        const int cx=xx(px),cy=yy(py),width=int(rx*size+.5f),height=int(ry*size+.5f);
        if(!solid){c.ellipse(cx,cy,width,height,color);return;}
        if(!c.intersects(cy-height,cy+height))return;
        for(int dy=-height;dy<=height;++dy){
            int span=width;
            while(span && span*span*height*height+dy*dy*width*width>width*width*height*height)--span;
            c.line(cx-span,cy+dy,cx+span,cy+dy,color);
        }
    };
    if(type==0){
        for(int i=-2;i<=2;++i){
            const int step=(i+foot+2)%2;
            stroke(i*3,-4,i*5,2-step,body);
            stroke(i*5,2-step,i*5-2,4-step,edge);
        }
        oval(0,-5,11,6,filled?shade:edge,filled);
        if(filled){oval(0,-7,9,4,body,true);stroke(-5,-10,4,-10,edge);}
        stroke(7,-5,13,-7,body);stroke(13,-7,15,-11,edge);
        stroke(13,-7,17,-8,edge);stroke(-6,-9,-5,-13,edge);stroke(3,-10,5,-13,edge);
        c.pixel(xx(-5),yy(-13),edge);c.pixel(xx(5),yy(-13),edge);
    }else{
        oval(-3,-7,8,8,filled?shade:edge,filled);
        if(filled){oval(-4,-9,6,6,body,true);stroke(-8,-12,-3,-14,edge);}
        stroke(-7,-9,-5,-12,edge);stroke(-5,-12,1,-10,edge);
        stroke(1,-10,0,-5,edge);stroke(0,-5,-4,-6,edge);
        stroke(-4,-6,-3,-9,edge);
        if(filled)oval(3,-1,12,2,body,true);
        else{stroke(-12,0,14,0,body);stroke(-6,2,10,2,edge);}
        stroke(9,-1,11,-8,edge);stroke(12,-1,15,-6,edge);
        c.pixel(xx(11),yy(-8-foot),edge);c.pixel(xx(15),yy(-6),edge);
    }
}

void drawBenthic(const HqEngine &e,const Canvas &c,unsigned stage){
    if(!c.intersects(202,231))return;
    for(unsigned type=0;type<benthicCount;++type){
        const auto &a=e.tank.benthic[type];
        if(!a.id)continue;
        const float size=.72f+.28f*(float(a.growth)/adultGrowth);
        const unsigned foot=a.action==BedWalk?(e.now/(type==0?170:340))&1u:0;
        Canvas layer=c;
        if(a.action==BedHide && absolute(a.goal-a.x)<10)layer.opacity=104;
        drawBenthicSpecimen(layer,type,stage,static_cast<int>(a.x),floorY+(type==1?4:0),a.right,size,foot);
    }
}
}
