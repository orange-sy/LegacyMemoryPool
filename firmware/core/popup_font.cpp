#include "popup_font.h"

#ifdef HQ_SD_POPUP
extern "C" bool hq_read_popup_glyph(uint32_t code,uint8_t *advance,uint8_t dots[18]);
#endif

namespace hq {
namespace {
struct PopupGlyph {
    uint32_t code;
    uint8_t advance, dots[18];
};
#include "popup_font_db.h"

const PopupGlyph &glyph(uint32_t code,PopupGlyph &scratch) {
    size_t low=0, high=sizeof(popupFont)/sizeof(popupFont[0]);
    while(low<high) {
        const size_t mid=low+(high-low)/2;
        if(popupFont[mid].code<code) low=mid+1;
        else high=mid;
    }
    const size_t last=sizeof(popupFont)/sizeof(popupFont[0])-1;
    if (low<=last && popupFont[low].code==code) return popupFont[low];
#ifdef HQ_SD_POPUP
    if (hq_read_popup_glyph(code,&scratch.advance,scratch.dots) &&
        (scratch.advance==6 || scratch.advance==12)) return scratch;
#else
    (void)scratch;
#endif
    return glyph(0xfffd,scratch); // The built-in replacement glyph uses one full-width cell.
}
bool invisible(uint32_t cp) {
    return cp==0x200b || cp==0x200c || cp==0x200d || cp==0x2060 || cp==0xfeff ||
           (cp>=0xfe00 && cp<=0xfe0f) || (cp>=0xe0100 && cp<=0xe01ef);
}
bool wordChar(uint32_t cp) {
    return (cp>='a' && cp<='z') || (cp>='A' && cp<='Z') ||
           (cp>='0' && cp<='9') || cp=='_';
}
bool closing(uint32_t cp) {
    return cp==0x3002 || cp==0xff0c || cp==0xff01 || cp==0xff1f ||
           cp==0xff1b || cp==0xff1a || cp==0x3001 || cp==0x201d ||
           cp==0x300d || cp==0xff09 || cp==',' || cp=='.' || cp=='!' || cp=='?';
}
}

PopupLine popupLine(const char *start,int maxWidth) {
    const char *cursor=start;
    PopupLine fit={start,0}, boundary={start,0};
    PopupGlyph scratch;
    bool wasWord=false;
    while(*cursor) {
        const char *before=cursor;
        const uint32_t cp=utf8(cursor);
        if(invisible(cp)){fit.end=cursor;continue;}
        const bool word=wordChar(cp);
        if(before!=start && !closing(cp) && !(wasWord && word)) boundary=fit;
        const int next=fit.width+glyph(cp,scratch).advance*4/3;
        if(next>maxWidth && before!=start)
            return boundary.end!=start ? boundary : fit;
        fit={cursor,next};
        wasWord=word;
    }
    return fit;
}
void popupText(const Canvas &c,int x,int y,const char *start,const char *end,Color color,bool outline) {
    if(!c.intersects(y-1,y+16))return;
    // Knock out only a one-pixel rim. Draw all rims first so a neighbouring
    // full-width character can never erase the previous character's strokes.
    PopupGlyph scratch;
    for(unsigned pass=outline?0:1;pass<2;pass++){
        int pen=x;
        const char *cursor=start;
        while(cursor<end) {
            const uint32_t cp=utf8(cursor);
            if(invisible(cp))continue;
            const PopupGlyph &g=glyph(cp,scratch);
            const int width=g.advance*4/3;
            for(int row=0;row<16;row++){
                const int yy=y+row;
                if(!c.intersects(yy-1,yy+1))continue;
                const int base=(row*3/4)*12;
                int begin=-1;
                for(int col=0;col<=width;col++){
                    const int bit=base+col*3/4;
                    const bool set=col<width && (g.dots[bit/8]&(1<<(bit%8)));
                    if(set && begin<0)begin=col;
                    if(set || begin<0)continue;
                    if(pass==0){
                        for(int dy=-1;dy<=1;dy++)c.line(pen+begin-1,yy+dy,pen+col,yy+dy,0);
                    }else c.line(pen+begin,yy,pen+col-1,yy,color);
                    begin=-1;
                }
            }
            pen+=width;
        }
    }
}
}
