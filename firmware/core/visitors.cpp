#include "visitors.h"
#include "visitor_db.h"
#include "local_environment.h"
#include "layout.h"

namespace hq {
namespace {
enum Element { Warm=1, Cool, Screen, Grass, Cave, Ring, Wheel };
enum Relation { Overlap=8, Near, Apart };
struct Patches { FieldPatch items[6];unsigned count; };

Patches patches(const HqEngine &e,unsigned region,unsigned element){
    Patches result{};
    if(element<=Screen){
        const auto p=regionalEquipmentField(e,region,element-1);
        if(p.gain)result.items[result.count++]=p;
    }else if(element==Grass){
        for(unsigned i=0;i<6;i++)if(e.grass[region][i]>=60 || (e.tank.enabled && e.tank.decor[2]>6 && i==5))
            result.items[result.count++]=regionalGrassField(e,region,i,true);
    }else{
        const unsigned prop=element==Cave?1:element==Ring?0:2;
        const unsigned active=region==e.region?e.propActive:e.layouts[region][1];
        if(active&(1u<<prop))
            result.items[result.count++]={regionAnchor(e,region,3+prop),38,26,1};
        if(e.tank.enabled && element==Cave && e.tank.decor[1]==4)
            result.items[result.count++]={{82,210},38,26,1};
    }
    return result;
}
// A layout describes the undisturbed pool. A splash in the active water
// must not change an invitation clue in that map or in a remote one.
bool sameWater(const FieldPatch &a,const FieldPatch &b){
    const FieldPatch &left=a.center.x<=b.center.x?a:b;
    const FieldPatch &right=a.center.x<=b.center.x?b:a;
    const int lx=int(clamp(left.center.x+.5f,0,319)),rx=int(clamp(right.center.x+.5f,0,319));
    auto inside=[](const FieldPatch &p,int x,int y){return fieldStrength(p,float(x),float(y))>=.35f;};
    auto commonRow=[&](int y){
        // At this height each ellipse covers one contiguous pixel interval.
        // Look for the rightmost pixel of the left interval towards the other centre.
        if(!inside(left,lx,y) || !inside(right,rx,y))return false;
        if(inside(left,rx,y) || inside(right,lx,y))return true;
        int low=lx,high=rx;
        while(high-low>1){
            const int mid=(low+high)/2;
            if(inside(left,mid,y))low=mid;else high=mid;
        }
        return inside(right,low,y);
    };
    const int top=int(clamp(a.center.y-a.ry,b.center.y-b.ry,231));
    const int bottom=int(clamp(a.center.y+a.ry,0,b.center.y+b.ry));
    const int middle=(int(a.center.y+b.center.y))/2;
    if(middle>=Water::airDepth && middle<=231 && commonRow(middle))return true;
    for(int y=top<Water::airDepth?int(Water::airDepth):top;y<=bottom && y<=231;y++)if(commonRow(y))return true;
    return false;
}
unsigned signals(const HqEngine &e,unsigned row){
    const unsigned region=e.tank.enabled?0:row/3;
    if(!(e.discovered&(1u<<11)) || !hq_region_available(&e,region))return 255;
    const auto &rule=visitorRules[row];
    auto a=patches(e,region,rule[1]),b=patches(e,region,rule[2]);
    unsigned flags=(a.count?1u:0u)|(b.count?2u:0u);
    for(unsigned i=0;i<a.count;i++)for(unsigned j=0;j<b.count;j++){
        const FieldPatch &p=a.items[i],&q=b.items[j];
        const float dx=p.center.x-q.center.x,dy=p.center.y-q.center.y;
        const float squared=dx*dx+dy*dy;
        if((rule[3]==Near && squared<=90.f*90.f) || (rule[3]==Apart && squared>=150.f*150.f) ||
            (rule[3]==Overlap && sameWater(p,q)))return flags|4u;
    }
    return flags;
}
}
unsigned visitorWeight(const HqEngine &e,unsigned species,unsigned base){
    const unsigned first=e.tank.enabled?0:e.region*3;
    const unsigned last=e.tank.enabled?HQ_VISITOR_BYTES:(e.region+1u)*3;
    for(unsigned row=first;row<last;row++){
        if(visitorRules[row][0]!=species)continue;
        const unsigned mask=signals(e,row);
        if(mask==255)return base;
        const unsigned count=(mask&1)+((mask>>1)&1)+((mask>>2)&1);
        return base*visitorWeights[count]/100;
    }
    return base;
}
}
void hq_visitor_status(const HqEngine *e,uint8_t out[HQ_VISITOR_BYTES]){
    if(!out)return;
    for(unsigned row=0;row<HQ_VISITOR_BYTES;row++)
        out[row]=e?static_cast<uint8_t>(hq::signals(*e,row)):255;
}
