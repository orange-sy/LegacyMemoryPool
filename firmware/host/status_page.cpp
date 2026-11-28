#include "status_page.h"
#include "engine.h"
#include "local_environment.h"
#include "status_labels.h"

namespace {
using namespace hq;
using namespace statusArt;

constexpr Color background=rgb(7,16,21), title=rgb(216,238,234);
constexpr Color label=rgb(143,186,183), accent=rgb(103,180,172), rule=rgb(34,66,70);

void drawLabel(const Canvas &c,int x,int y,const Label &art,Color color) {
    const int stride=(art.width+7)/8;
    for(int row=0;row<art.height;++row){
        if(!c.intersects(y+row,y+row))continue;
        const auto *bits=art.pixels+row*stride;
        for(int col=0;col<art.width;++col)
            if(bits[col/8]&(128>>(col%8)))c.pixel(x+col,y+row,color);
    }
}

char *writeNumber(char *out,unsigned number) {
    char reversed[10];
    unsigned count=0;
    do {
        reversed[count++]=char('0'+number%10);
        number/=10;
    } while(number);
    while(count)*out++=reversed[--count];
    return out;
}

const Label *asciiGlyph(char ch) {
    unsigned glyph=0;
    while(asciiAlphabet[glyph] && asciiAlphabet[glyph]!=ch)++glyph;
    return asciiAlphabet[glyph]?&asciiGlyphs[glyph]:nullptr;
}

int asciiWidth(const char *text) {
    int width=0;
    for(;*text;++text)
        if(const auto *glyph=asciiGlyph(*text))width+=glyph->width;
    return width;
}

void drawAscii(const Canvas &c,int x,int y,const char *text,Color color) {
    if(!c.intersects(y,y+lineHeight-1))return;
    for(;*text;++text){
        if(const auto *glyph=asciiGlyph(*text)){
            drawLabel(c,x,y,*glyph,color);
            x+=glyph->width;
        }
    }
}

constexpr int panelLeft=173,panelRight=309;

void valueRow(const Canvas &c,int y,const Label &name,const char *value) {
    drawLabel(c,panelLeft,y,name,label);
    const int x=panelRight-asciiWidth(value);
    // A long sample total still fits at full size on the following line.
    if(x<panelLeft+name.width+3)drawAscii(c,panelLeft,y+21,value,title);
    else drawAscii(c,x,y,value,title);
}

enum Mood { calm, happy, hungry, resting, excited, scared, moodCount };

Mood moodOf(const Fish &fish) {
    if(fish.state==HQ_SCARED)return scared;
    if(fish.state==HQ_SLEEP)return resting;
    if(fish.state==HQ_FORAGE || (fish.state==HQ_INTERACT && fish.interaction!=1))return excited;
    if(fish.satiety<23)return hungry;
    if(fish.satiety>=65 && fish.trust>=35)return happy;
    return calm;
}

void drawSchool(const HqEngine &engine,const Canvas &c) {
    unsigned residentCount=0,visitorCount=0,moods[moodCount]{};
    for(unsigned i=0;i<engine.count;++i){
        const auto &fish=engine.fish[i];
        if(!fish.id || !fish.arrived || fish.leaving)continue;
        if(!engine.tank.enabled || i<HQ_TANK_RESIDENTS)++residentCount;
        else ++visitorCount;
        ++moods[moodOf(fish)];
    }
    char population[16];
    char *end=writeNumber(population,residentCount);
    if(engine.tank.enabled){
        *end++='/';
        end=writeNumber(end,visitorCount);
    }
    *end=0;
    valueRow(c,45,engine.tank.enabled?populationLabel:creatures,population);

    const Label *state=&emptyMood;
    if(residentCount+visitorCount){
        unsigned current=calm;
        for(unsigned i=happy;i<excited;++i)
            if(moods[i]>moods[current])current=i;
        if(moods[excited])current=excited;
        if(moods[scared])current=scared;
        constexpr const Label *states[]={&calmMood,&happyMood,&hungryMood,&restingMood,&excitedMood,&scaredMood};
        static_assert(sizeof(states)/sizeof(*states)==moodCount,"Mood stickers");
        state=states[current];
    }
    drawLabel(c,panelLeft,78,moodLabel,label);
    drawLabel(c,panelRight-state->width,78,*state,title);
}

void drawQr(const Canvas &c,const uint8_t *qr,int modules) {
    constexpr int quiet=4;
    const int step=modules<=29?4:3;
    const int size=(modules+2*quiet)*step;
    const int x=85-size/2, y=111-size/2;
    const int top=c.top>y?c.top:y;
    const int bottom=c.top+c.rows<y+size?c.top+c.rows:y+size;
    for(int yy=top;yy<bottom;++yy){
        c.line(x,yy,x+size-1,yy,0xffff);
        const int moduleY=(yy-y)/step-quiet;
        if(moduleY<0 || moduleY>=modules)continue;
        for(int col=0;col<modules;++col){
            if(!qrcodegen_getModule(qr,col,moduleY))continue;
            const int xx=x+(col+quiet)*step;
            c.line(xx,yy,xx+step-1,yy,0);
        }
    }
}
}

void TankStatusPage::setAddress(const char *url,size_t length) {
    qrSize=0;
    address[0]=0;
    if(!length || length>=sizeof address)return;
    uint8_t data[sizeof qr];
    for(size_t i=0;i<length;++i)data[i]=address[i]=url[i];
    address[length]=0;
    if(qrcodegen_encodeBinary(data,length,qr,qrcodegen_Ecc_MEDIUM,
        qrcodegen_VERSION_MIN,maxQrVersion,qrcodegen_Mask_AUTO,true))qrSize=qrcodegen_getSize(qr);
}

void TankStatusPage::draw(const HqEngine &engine,const hq::Canvas &c) const {
    using namespace hq;
    for(int i=0;i<c.rows*HQ_WIDTH;++i)c.pixels[i]=background;
    drawLabel(c,13,8,tankTitle,title);
    const auto &network=address[0]?lanControl:wifiOffline;
    drawLabel(c,panelRight-network.width,8,network,accent);
    c.line(13,33,306,33,rule);
    c.line(166,44,166,178,rule);
    if(qrSize)drawQr(c,qr,qrSize);
    else drawLabel(c,18,99,address[0]?useUrl:scanWhenConnected,label);

    if(c.intersects(45,78+lineHeight-1))drawSchool(engine,c);
    if(c.intersects(111,111+lineHeight-1)){
        const auto water=localEnvironment(engine,160,120);
        const unsigned deci=static_cast<unsigned>(clamp(water.temperature*10+.5f,0,999));
        char temperature[10];
        char *end=writeNumber(temperature,deci/10);
        *end++='.';
        *end++=char('0'+deci%10);
        *end++='C';
        *end=0;
        valueRow(c,111,temperatureLabel,temperature);
    }

    if(c.intersects(144,144+21+lineHeight-1)){
        char samples[11];
        *writeNumber(samples,engine.samples)=0;
        valueRow(c,144,samplesLabel,samples);
    }
    c.line(13,187,306,187,rule);
    drawLabel(c,13,190,address[0]?scanOrType:connectWifi,label);
    drawLabel(c,panelRight-backToTank.width,190,backToTank,accent);
    if(address[0])drawAscii(c,13,213,address,title);
}
