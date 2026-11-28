#include "water.h"

namespace hq {
const Habitat habitats[4] = {
    {rgb(0,243,255), rgb(37,107,136), .96f},
    {rgb(77,77,255), rgb(176,38,255), .92f},
    {rgb(255,176,0), rgb(255,0,127), .95f},
    {rgb(255,255,255), rgb(57,255,20), .98f}
};

// Blue remains distinct from the optical black and from each biome's inhabitants.
const WaterInk surfaceInks[4]={
    {rgb(46,151,255),rgb(52,107,207)},
    {rgb(67,113,247),rgb(59,76,176)},
    {rgb(42,137,251),rgb(54,93,200)},
    {rgb(89,155,251),rgb(68,104,191)}
};

namespace {
constexpr float spacing=319.f/(Water::nodes-1);
float interpolate(const float *values,float x){
    if(x<=0)return values[0];
    if(x>=319)return values[Water::nodes-1];
    int i=static_cast<int>(x/spacing);
    if(x<Water::columnX(i))--i;
    else if(x>=Water::columnX(i+1))++i;
    const int left=Water::columnX(i),right=Water::columnX(i+1);
    return values[i]+(values[i+1]-values[i])*(x-left)/(right-left);
}
}
float Water::surface(float x) const {
    return projected?interpolate(gap,x):airDepth;
}
float Water::currentX(float x,float y) const {
    if(!projected)return 0;
    const float surfaceY=surface(x);
    if(surfaceY>=floorY || y<surfaceY || y>floorY)return 0;
    const float depth=(y-surfaceY)/(floorY-surfaceY);
    return interpolate(transport,x)*(1.5f-depth);
}
float Water::currentY(float x,float y) const {
    if(!projected)return 0;
    const float free=surface(x);
    if(free>=floorY || y<free || y>=floorY)return 0;
    return interpolate(vertical,x)*(floorY-y)/(floorY-free);
}
void Water::project(){
    float raw[nodes],next[nodes],weight[nodes];
    float lower=0,upper=0,datum=airDepth;
    for(int i=0;i<nodes;i++){
        raw[i]=slope*(columnX(i)-159.5f)+heights[i];
        // Pixel centres lie on the interpolation grid. The two wall pixels
        // own the half-pixel extending from their centres to the enclosure.
        int left=i?columnX(i)-columnX(i-1):1;
        int right=i+1<nodes?columnX(i+1)-columnX(i):1;
        weight[i]=.5f*(left+right);
        if(!i || lidY-raw[i]<lower)lower=lidY-raw[i];
        if(!i || floorY-raw[i]>upper)upper=floorY-raw[i];
    }
    // Project onto both walls before reconstructing the flow. Every trial
    // volume integrates the very same bounded columns sampled by the display.
    for(int pass=0;pass<=nodes;pass++){
        float volume=0,active=0;
        for(int i=0;i<nodes;i++){
            float h=raw[i]+datum;
            if(h<=lidY)h=lidY;
            else if(h>=floorY)h=floorY;
            else active+=weight[i];
            volume+=weight[i]*h;
        }
        const float residual=airDepth*HQ_WIDTH-volume;
        if(residual>-.002f && residual<.002f)break;
        if(residual>0)lower=datum;else upper=datum;
        const float proposed=active>0?datum+residual/active:lower;
        datum=(proposed>lower && proposed<upper)?proposed:.5f*(lower+upper);
    }
    float integral=0,previousDelta=0;
    for(int i=0;i<nodes;i++){
        const float h=raw[i]+datum;
        next[i]=h<lidY?lidY:h>floorY?floorY:h;
        const float change=next[i]-(projected?gap[i]:airDepth);
        if(i)integral+=(columnX(i)-columnX(i-1))*(change+previousDelta)*.5f;
        // A growing air pocket displaces water to the neighbouring columns.
        const float mean=next[i]<floorY?integral/(.016f*(floorY-next[i])):0;
        transport[i]=(i==0 || i==nodes-1)?0.f:mean>110.f?110.f:mean<-110.f?-110.f:mean;
        vertical[i]=change/.016f;
        previousDelta=change;
    }
    for(int i=0;i<nodes;i++){
        int l=i?i-1:0,r=i+1<nodes?i+1:i;
        const float tangent=(next[r]-next[l])/(columnX(r)-columnX(l));
        const float speed=vertical[i]+1.5f*transport[i]*tangent;
        vertical[i]=(next[i]<=lidY || next[i]>=floorY)?0:speed>85?85:speed<-85?-85:speed;
        gap[i]=next[i];
    }
    projected=true;
}
void Water::inject(int x, float impulse) {
    if (x < 0 || x >= HQ_WIDTH) return;
    const int center=static_cast<int>(x/spacing+.5f);
    for (int i = center - 2; i <= center + 2; ++i) {
        if (i < 0 || i >= nodes) continue;
        const int distance = i > center ? i - center : center - i;
        speeds[i] += impulse * (3 - distance) / 3;
    }
}

void Water::step(uint32_t now, const Habitat &habitat) {
    uint32_t elapsed = started ? now - clock : 16;
    started = true;
    clock = now;
    remainder += elapsed > 112 ? 112 : elapsed;
    const float slopeDamping=.90f+.45f*(habitat.damping-.92f);
    const float waveDamping=.965f+.30f*(habitat.damping-.92f);
    while (remainder >= 16) {
        remainder -= 16;
        velocity=(velocity+(target-slope)*.014f)*slopeDamping;
        slope+=velocity;
        if((target-slope)*(target-slope)<1.e-10f && velocity*velocity<1.e-10f){
            slope=target;velocity=0;
        }
        if(slope>1.28f || slope<-1.28f){
            slope=slope>0?1.28f:-1.28f;
            velocity*=.12f;
        }
        for (int i = 0; i < nodes; ++i) {
            const float left = heights[i == 0 ? i : i - 1];
            const float right = heights[i == nodes - 1 ? i : i + 1];
            const float restoring = -.024f * heights[i] + .19f * (left + right - 2.f * heights[i]);
            speeds[i] = (speeds[i] + restoring) * waveDamping;
        }
        for (int i = 0; i < nodes; ++i) {
            heights[i] += speeds[i];
            if(heights[i]*heights[i]+speeds[i]*speeds[i]<1.e-8f)heights[i]=speeds[i]=0;
            if (heights[i] < -14.f || heights[i] > 14.f) {
                heights[i] = heights[i] < 0.f ? -14.f : 14.f;
                speeds[i] *= -.25f;
            }
        }
        project();
    }
}

void Water::draw(const Canvas &canvas, uint8_t region, uint32_t now) const {
    if (!canvas.intersects(0,HQ_HEIGHT-1)) return;
    const WaterInk &ink=surfaceInks[region];
    for(int i=0;i<nodes-1;i++) {
        int left=columnX(i),right=columnX(i+1);
        float a=surface(left),b=surface(right);
        if(a<=.5f && b<=.5f){
            canvas.line(left,0,right,0,fade(ink.reflection,138));continue;
        }
        if(a>=floorY-.5f && b>=floorY-.5f){
            canvas.line(left,HQ_HEIGHT-1,right,HQ_HEIGHT-1,fade(ink.reflection,138));continue;
        }
        // The contact seam is darker than the exposed, reflecting meniscus.
        const int start=left,stop=right;
        while(a<=.5f && left<right)a=surface(++left);
        while(b<=.5f && left<right)b=surface(--right);
        if(left>start)canvas.line(start,0,left-1,0,fade(ink.reflection,138));
        if(right<stop)canvas.line(right+1,0,stop,0,fade(ink.reflection,138));
        canvas.line(left,int(a+.5f),right,int(b+.5f),ink.crest,true);
        if((i+now/150)%4==0 && right-left>=6 && a<floorY-5 && b<floorY-5) {
            const int x=(left+right)/2;
            canvas.pixel(x-2,int(surface(x-2))+3,fade(ink.crest,142));
            canvas.line(x,int(surface(x))+5,x+3,int(surface(x+3))+5,fade(ink.reflection,174));
        }
        if(left==0 || right==HQ_WIDTH-1) {
            const int wall=left==0?left:right,along=wall? -1:1;
            const int y=int(surface(wall)+.5f);
            canvas.line(wall,y>=2?y-2:0,wall+2*along,y,fade(ink.crest,198));
            if(y+3<HQ_HEIGHT)canvas.pixel(wall,y+3,fade(ink.reflection,160));
        }
    }
}
}

