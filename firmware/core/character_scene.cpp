#include "character_scene.h"

namespace hq {
// All environmental marks use this small, optically centred terminal face.
// A tiny bubble, a sediment grain and a hyphen have deliberately different ink.
void sceneMark(const Canvas &c,int x,int y,char ch,Color color) {
    if(ch==' ' || !c.intersects(y-2,y+2))return;
    static const struct {char ch;uint8_t rows[5];} marks[]={
        {'~',{0,0,9,22,0}}, {'/',{1,2,4,8,16}}, {92,{16,8,4,2,1}},
        {'|',{4,4,4,4,4}}, {'!',{4,4,4,0,4}}, {'.',{0,0,4,0,0}},
        {':',{0,4,0,4,0}}, {39,{0,2,4,0,0}}, {',',{0,0,4,8,0}},
        {'-',{0,0,14,0,0}}, {'_',{0,0,0,0,31}}, {'=',{0,14,0,14,0}},
        {'+',{0,4,14,4,0}}, {'*',{0,10,4,10,0}}, {'#',{10,31,10,31,10}},
        {'[',{6,4,4,4,6}}, {']',{12,4,4,4,12}}, {'(',{2,4,4,4,2}},
        {')',{8,4,4,4,8}}, {'<',{0,2,4,2,0}}, {'>',{0,8,4,8,0}},
        {'c',{0,6,8,8,6}}, {'o',{0,4,10,4,0}}, {'O',{14,17,17,17,14}}, {'^',{4,10,17,0,0}},
        {'Y',{17,10,4,4,4}}, {'v',{0,0,17,10,4}}, {'@',{14,17,23,21,14}},
        {'%',{17,2,4,8,17}}, {'x',{0,17,10,4,10}}, {';',{0,4,0,4,8}},
        {'0',{14,17,21,17,14}}, {'1',{4,12,4,4,14}}, {'7',{31,1,2,4,4}},
        {'A',{14,17,31,17,17}}, {'?',{14,17,2,4,4}},
        {'{',{6,4,8,4,6}}, {'}',{12,4,2,4,12}}
    };
    for(const auto &m:marks) if(m.ch==ch) {
        for(int row=0;row<5;++row)for(int col=0;col<5;++col)
            if(m.rows[row]&(16>>col)) c.pixel(x-2+col,y-2+row,color);
        break;
    }
}
void sceneWord(const Canvas &c,int x,int y,const char *word,Color color) {
    while(*word) {sceneMark(c,x,y,*word++,color);x+=5;}
}
void characterSurface(const HqEngine &e,const Canvas &c) {
    if(!c.intersects(0,HQ_HEIGHT-1))return;
    const WaterInk &ink=surfaceInks[e.region];
    for(int x=2;x<HQ_WIDTH;x+=6) {
        const float a=e.water.surface(x<3?0:x-3), b=e.water.surface(x+3);
        const float centre=e.water.surface(x);
        if(centre<=.5f || centre>=Water::floorY-.5f){
            const int wall=centre<=.5f?0:HQ_HEIGHT-1;
            c.line(x-2,wall,x+2,wall,fade(ink.reflection,138));continue;
        }
        const int height=static_cast<int>((a+b)*.5f+.5f);
        const int y=height<2?2:height>HQ_HEIGHT-3?HQ_HEIGHT-3:height;
        const unsigned crest=(x/6+e.now/340)%9;
        char glyph=b-a>1.25f?92:a-b>1.25f?'/':crest<6?'~':'-';
        sceneMark(c,x,y,glyph,fade(ink.crest,crest<3?237:191));
        if(crest==0 && y+7<HQ_HEIGHT)sceneMark(c,x+2,y+5,39,fade(ink.reflection,158));
    }
}

namespace {
void shoalRocks(const Canvas &c,int x,int y,int width,Color front,Color shadow) {
    sceneMark(c,x-width,y,'/',front);
    sceneMark(c,x+width,y,92,front);
    for(int i=-width+4;i<width;i+=5) {
        sceneMark(c,x+i,y-4,'_',front);
        sceneMark(c,x+i,y+2,(i&1)?'.':':',shadow);
    }
}
void vents(const Canvas &c,int x,int y,int height,Color face,Color edge) {
    sceneWord(c,x-3,y-height,"[]",edge);
    for(int yy=y-height+5;yy<=y;yy+=5) {
        sceneMark(c,x-5,yy,'|',face);sceneMark(c,x+5,yy,'|',face);
        if((y-yy)%10<5)sceneMark(c,x,yy,':',edge);
    }
}
void fan(const Canvas &c,int x,int y,int h,Color branch,Color tip) {
    for(int ray=-2;ray<=2;++ray) {
        const int steps=(h-ray*ray*2)/5;
        for(int n=1;n<=steps;++n) {
            const int xx=x+(ray*n*2);
            sceneMark(c,xx,y-5*n,n==steps?'Y':ray<0?92:ray>0?'/':'|',n==steps?tip:branch);
            if(n==steps-2 && ray)sceneMark(c,xx+(ray<0?-5:5),y-5*n-3,'Y',branch);
        }
    }
}
void lattice(const Canvas &c,int x,int y,int radius,Color edge,Color back) {
    sceneMark(c,x-radius,y,'<',edge);sceneMark(c,x+radius,y,'>',edge);
    for(int dx=-radius+5;dx<radius;dx+=5) {
        const int depth=(radius-(dx<0?-dx:dx))/5+1;
        sceneMark(c,x+dx,y-depth,'-',back);
        sceneMark(c,x+dx,y+depth,'_',edge);
    }
}
}

void characterBed(const HqEngine &e,const Canvas &c) {
    if(!c.intersects(74,239))return;
    constexpr Color stem[]={rgb(56,135,102),rgb(78,83,143),rgb(166,67,99),rgb(56,100,99)};
    constexpr Color leaf[]={rgb(117,192,132),rgb(129,146,214),rgb(235,139,99),rgb(141,185,159)};
    const Color root=stem[e.region], tip=leaf[e.region];
    if(e.region!=3) for(int x=2;x<320;x+=6) {
        int y=228+static_cast<int>(wave(x*.037f)*3+wave(x*.095f)*1.7f);
        sceneMark(c,x,y,x%4?'_':'~',fade(root,177));
        if(x%18==2)sceneMark(c,x+2,y+6,'.',fade(tip,126));
    }
    switch(e.region) {
    case 0:
        shoalRocks(c,28,218,20,root,fade(tip,105));shoalRocks(c,81,223,13,root,tip);
        shoalRocks(c,224,222,15,root,fade(tip,100));shoalRocks(c,286,215,25,root,tip);
        break;
    case 1:
        vents(c,14,226,53,root,tip);vents(c,33,228,37,root,tip);vents(c,53,226,20,root,tip);
        vents(c,85,227,15,root,tip);vents(c,232,229,17,root,tip);
        vents(c,266,228,30,root,tip);vents(c,286,227,53,root,tip);vents(c,304,228,68,root,tip);
        break;
    case 2:
        fan(c,33,229,57,root,tip);fan(c,78,228,29,root,tip);
        fan(c,214,231,25,root,tip);fan(c,264,228,62,root,tip);fan(c,295,229,34,root,tip);
        break;
    default:
        lattice(c,34,223,32,tip,root);lattice(c,96,228,21,tip,root);
        lattice(c,160,226,30,tip,root);lattice(c,239,220,24,tip,root);lattice(c,290,226,27,tip,root);
    }
    const int density=environmentShift(e,2);
    for(unsigned i=0;i<plants;++i) {
        const unsigned amount=e.grass[e.region][i/3];
        const Point base=weedPoint(e,i,0),crown=weedTip(e,i);
        if(!c.intersects(int(crown.y)-3,int(base.y)+3))continue;
        const int steps=int((base.y-crown.y)/(6.1f-.40f*density))+1;
        Point last=base;
        for(int n=1;n<=steps;n++){
            const float t=float(n)/steps;
            const Point p=weedPoint(e,i,t);
            const float dx=p.x-last.x;
            const char mark=n==steps?39:dx>1.25f?'/':dx<-1.25f?92:(i%3==2?')':'(');
            const Color blade=fade(n==steps?tip:root,i%3==1?211:178);
            sceneMark(c,int(p.x+.5f),int(p.y+.5f),mark,blade);
            if(e.tank.enabled && n==steps/2 && steps>=4){
                const int side=i%2?1:-1;
                c.line(int(p.x),int(p.y),int(p.x)+side*6,int(p.y)-5,blade);
                sceneMark(c,int(p.x)+side*6,int(p.y)-5,side>0?'/':92,tip);
            }
            // A narrow lit shoulder runs alongside the same curved blade.
            if(amount>45 && i%3==1 && t>.32f && t<.68f)
                c.pixel(int(p.x+.5f)+1,int(p.y+.5f),fade(tip,125));
            last=p;
        }
        c.pixel(int(crown.x),int(crown.y),tip);
    }
}
void characterPulse(const Canvas &c,int x,int y,int radius,Color ink) {
    if(radius<=0)return;
    const float half=radius/3.f+2;
    const int steps=radius/2+6;
    for(int i=0;i<steps;++i) {
        const float angle=6.2831853f*i/steps;
        sceneMark(c,x+wave(angle+1.5707963f)*radius,y+wave(angle)*half,
                  i==0?')':i==steps/2?'(':'~',ink);
    }
}
}
