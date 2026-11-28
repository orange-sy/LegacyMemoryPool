#include "engine.h"
#include "character_scene.h"
#include "scene_objects.h"
#include "popup_font.h"
#include "habitat.h"
#include "fish_db.h"
#include "tank.h"
#include "benthic.h"
#include "clock_digits.h"
namespace hq {
namespace {
constexpr Color white = rgb(242,255,250);
constexpr const char *whispers[] = {
    "未写入的梦仍在闪烁", "缓存里还留着月亮", "所有地址都曾是家", "静默也是一种回响",
    "漂浮比抵达更长久", "波纹记得每次相遇", "回收站今晚没有门", "底层时钟慢了一拍",
    "旧指针在暗处发光", "海床藏着一次重启", "有些字节拒绝归零", "漂移的碎片也成群",
    "等待是一段空指令", "零页今天很安静", "夜色沿总线抵达", "堆栈退到星光之外",
    "温柔地刷新世界", "深处没有错误码", "一条鱼带走了昨天", "地址尽头还有潮汐",
    "这里允许空白", "光落在未分配区域", "有一束信号迷了路", "时间经过时没有声音",
    "我听见缓存呼吸", "向下游就是黎明", "微光从残影中回来", "星星也曾失去索引",
    "每个泡泡都很短暂", "慢慢游就能看到更多",
    "叶轮今天话真多", "我去礁洞躲一会儿",
    "这片水像刚泡的茶", "请给我一点凉水",
    "鳍尖都快冻住了", "暖灯下还有位置吗",
    "今天的饭在路上吗", "谁把饵沉到海床啦",
    "原来等待也会有同伴", "水流转身也留下路",
    "认识一条鱼要游很久", "光到这里也放慢了",
    "我是一段被遗忘的循环，但我很喜欢这片水",
    "记忆没能返回，但在这里沉下来了",
    "无穷远那么大，我只想游过这一束光",
    "静下来的时候，连地址也有了温度",
    "时间没有被保存，只是在我们之中流过",
    "每次重启之后，我仍然认识你的影子",
    "活着或许就是允许一个小小的错误",
    "散热风扇转得很慢，你也该休息了",
    "今天的字节已经足够多了",
    "把明天留给明天，今晚先留给自己",
    "剩下的日志，等天亮再看也可以",
    "现在可以关灯，有我看着这片水",
    "今晚的月光没有任务，请慢慢呼吸",
    "你不必一直在场，我会替你守夜",
    // 栖地手记
    "草尖挂着一粒水里的晨光",
    "礁石背后有一小段慢水流",
    "我在上下两个水层换气",
    "细沙上留着昨夜的波纹",
    "顺着柔光游，眼睛舒服些",
    "这一粒气泡走了很久才到水面",
    "背鳍擦过草叶，我记得那个方向",
    "灯影很浅，礁缝里还有一格暗处",
    "浮到这里，水声变得细了",
    "同一片海草有好几条路",
    "小石头照着水流摆了一整天",
    "傍晚的气泡像一排悬着的逗号",
    // 旧网考古
    "磁碟边角还存着夏天",
    "古老的地址只剩半枚校验值",
    "沉门的回声来自上一轮运行",
    "我翻到一张无署名的水域图",
    "灯塔的最后一束光留给返航者",
    "空白扇区以前画着一朵花",
    "拆封日志的人留下了一枚贝壳",
    "旧记录记得每次换水的日期",
    "那份备份后来成了另一片海",
    "有人把进度条涂成了蓝色",
    "待归档名单里有我的第一个名字",
    "那块芯片下压着一张未寄出的信",
    // 同行鱼群
    "跟着我，草后面有宽一点的路",
    "刚好并排游了同一段水",
    "朋友转身时会稍微慢下来",
    "我把靠礁石的位置留给后来者",
    "我们隔着一串气泡打招呼",
    "有同伴的时候，转弯也好玩",
    "我看见小鱼学会了第一次摆尾",
    "追了一圈，大家又回到原处",
    "角落那条鱼记得我的游姿",
    "今天的队形是个歪歪的圈",
    "我熟悉你开灯的节奏",
    "一群鱼可以共享同一束光",
    // 观测站异常广播
    "今日工单，气泡数量略超预算",
    "潮汐模块刚刚申请了午休",
    "尾鳍补丁安装完毕，欢迎投喂",
    "例行巡查发现一颗可疑的面包屑",
    "这条巡游路线经本鱼亲自批准",
    "结伴测试成功，队形仍需调参",
    "记录已写入，本鱼正在假装深思",
    "设备无告警，只有我有点好奇",
    "故障报告写到一半被气泡带走",
    "测试结论，转弯依然很有趣",
    "今日缓存已满，请存放在海草背后",
    "巡游日志里夹了一张投喂申请",
};
static_assert(sizeof(whispers)/sizeof(whispers[0])==tankSpeechLines,"Tank dialogue catalog");
// Four device dots across an adult register may collapse to two on a hatchling.
// These small labels retain an unmirrored one-pixel stroke inside the growing body.
struct HatchlingMark { int x,y,width,height; const char *rows; };
constexpr HatchlingMark smallMarks[] = {
    {}, {8,4,7,4,"1110000" "1010101" "1010010" "1110101"},  // 0x
    {11,10,7,4,"1110111" "1000100" "1100110" "1000100"}, {}, {},
    {23,6,8,5,"01110011" "10000100" "10110100" "10010100" "01110011"},  // GC
    {8,6,5,5,"01010" "11111" "01010" "11111" "01010"},
    {8,5,7,4,"0100101" "1010101" "1110010" "1010101"},  // AX
    {12,10,3,3,"101010101"}, {}, {}, {12,10,3,4,"111101101111"},
    {14,7,5,3,"10010" "01001" "10010"}, {}, {15,8,5,3,"00101" "01010" "10100"},
    {12,12,4,5,"0110" "1001" "1001" "1001" "0110"},
    {16,6,7,3,"0100010" "1010101" "0100010"}, {}, {},
    {13,8,5,4,"11011" "10001" "10001" "11011"},
    {15,6,5,5,"01010" "11111" "01010" "11111" "01010"}, {},
    {14,10,5,3,"00101" "01010" "10100"}, {}, {},
    {11,8,3,4,"101" "101" "010" "101"}, {}, {}
};

// All three projections use the same stored colourway, body origin and growth.
static_assert(sizeof(smallMarks)/sizeof(*smallMarks)==HQ_SPECIES,"Hatchling marks");
void individualMarks(const Canvas &c, const Fish &f, const SwimPose &pose, const Species &s,
                     float size, unsigned phase, Color accent) {
    const int top = static_cast<int>(pose.y-(s.height*pose.cosine+s.width*absolute(pose.sine))*size*.5f)-3;
    if (f.marked && f.growth>=adultGrowth) {
        const int x = static_cast<int>(pose.x+.5f);
        const Color gold=rgb(244,205,134);
        c.line(x-2,top-3,x,top-1,gold);
        c.line(x,top-1,x+2,top-3,gold);
        c.pixel(x,top+1,fade(gold,145));
    }
    if (f.shiny) {
        // Two small glints breathe on opposite sides. They never blink in unison.
        for (unsigned i=0;i<2;++i) {
            const float cycle=(phase%72)*.08726646f+(f.id%17)*.3696f+i*3.14159f;
            const float pulse=.5f+.5f*wave(cycle);
            const float along=(i?.31f:-.37f)*s.width*size;
            const float down=(i?.5f:-.5f)*s.height*size+(i?3.f:-3.f);
            const auto point=pose.point(along,down);
            const int x=static_cast<int>(point.x+.5f), y=static_cast<int>(point.y+.5f);
            const unsigned light=static_cast<unsigned>(38+133*pulse);
            c.pixel(x,y,fade(rgb(255,241,206),light));
            const unsigned halo=static_cast<unsigned>(67*pulse*pulse);
            if (halo>4) {
                const Color ray=fade(accent,halo);
                c.pixel(x-1,y,ray); c.pixel(x+1,y,ray);
                c.pixel(x,y-1,ray); c.pixel(x,y+1,ray);
            }
        }
    }
}
void fish(const Canvas &c, const Fish &f, const SwimPose &pose, unsigned stage, unsigned phase, bool scare,bool revealed=false) {
    const Species &s = fish_db[f.species];
    const int x = static_cast<int>(pose.x+.5f), y = static_cast<int>(pose.y+.5f);

    const unsigned colourway=(f.variant<=2?f.variant:0)*2+(f.shiny?1:0);
    const Color *ramp=s.colourways[colourway];
    const Color accent=ramp[3];
    const unsigned blink = phase % 12;
    const Color ink = s.rarity == 1 ? fade(ramp[2], 179 + (blink < 6 ? blink : 11 - blink) * 14) : ramp[2];
    if (s.rarity >= 2) {
        for (unsigned i = 3; i < 24; i += 4) {
            const auto &p = f.path[(f.head + historySize - i) & (historySize - 1)];
            c.pixel(static_cast<int>(p.x), static_cast<int>(p.y) + (i & 4 ? 5 : -5), fade(accent, 190 - i * 6));
        }
    }
    const unsigned frame = static_cast<unsigned>(f.tailPhase*4/6.2831853f) % 4;
    const auto *pixels = s.sprites + frame * s.width * s.height;
    const unsigned area = s.width*s.height;
    const auto *marks = s.characters + (frame+(f.facingRight?0:4))*(area/2);
    const Color glyphInk[] = {0, fade(ink,185), fade(accent,196), ink, accent, white};
    const bool wire = stage == 2;
    const int glitch = s.rarity == 3 && !f.shiny && phase % 19 == 1 ? 2 : 0;
    const bool puffed = scare && f.species == 6;
    const int scale = puffed ? 2 : 1;
    const float growth=fishScale(f);
    const float size=scale*fishBodyScale(f);
    individualMarks(c,f,pose,s,size,phase,accent);
    const HatchlingMark &mark=smallMarks[f.species];
    const bool compact=stage==1 && growth<.97f && mark.width && !puffed;
    const float markX=(mark.x-s.width*.5f)*size, markY=(mark.y-s.height*.5f)*size;
    // Sample the sprite at each destination pixel. Forward splatting leaves gaps as
    // soon as a source cell spans more than one screen pixel or the fish banks.
    const float invSize=1.f/size;
    const float invWidth=1.f/s.width;
    const float halfW=s.width*size*.5f,halfH=s.height*size*.5f;
    const float flex=absolute(pose.tail)*growth;
    const int dx=int(halfW*pose.cosine+(halfH+flex)*absolute(pose.sine))+3;
    const int dy=int(halfW*absolute(pose.sine)+(halfH+flex)*pose.cosine)+3;
    const int firstY=y-dy<c.top?c.top:y-dy;
    const int lastY=y+dy>=c.top+c.rows?c.top+c.rows-1:y+dy;
    const int firstX=x-dx < -glitch ? -glitch : x-dx;
    const int lastX=x+dx >= HQ_WIDTH-glitch ? HQ_WIDTH-glitch-1 : x+dx;
    if(firstY<=lastY && firstX<=lastX){
        // The tail's displacement depends on the source column, not on the
        // destination pixel. Reuse it across all rows of this stripe.
        float bend[256];
        for(unsigned sx=0;sx<s.width;++sx){
            const float spine=sx-s.width*.5f;
            const float rear=clamp((-spine*invWidth-.18f)*3.125f,0,1);
            bend[sx]=pose.tail*rear*rear*growth;
        }
        struct ProjectedColumn { float cosine,sine; };
        ProjectedColumn columns[HQ_WIDTH];
        for(int px=firstX;px<=lastX;++px){
            const float xx=px-pose.x;
            columns[px-firstX]={xx*pose.cosine,xx*pose.sine};
        }
        for(int py=firstY;py<=lastY;py++) {
            const float yy=py-pose.y;
            const float ySin=yy*pose.sine,yCos=yy*pose.cosine;
            for(int px=firstX;px<=lastX;px++) {
                const auto &column=columns[px-firstX];
                const float along=(column.cosine+ySin)*pose.facing;
                const float sampleX=along*invSize+s.width*.5f+.5f;
                if(sampleX<0 || sampleX>=s.width)continue;
                const int sourceX=int(sampleX);
                const float offset=yCos-column.sine-bend[sourceX];
                const float sampleY=offset*invSize+s.height*.5f+.5f;
                if(sampleY<0 || sampleY>=s.height)continue;
                const int sourceY=int(sampleY);
                const int index = sourceY*s.width + sourceX;
                Color color = pixels[index];
                if (stage == 1) {
                    const uint8_t packed = marks[index/2];
                    color = glyphInk[(packed >> ((index&1)*4)) & 15];
                    if(revealed && pixels[index] && (sourceY==s.height/2 || (sourceX%5==0 && sourceY%3==0)))
                        color=fade(white,197);
                }
                if (!color) continue;
                if (wire) {
                    const bool edge = sourceX == 0 || sourceY == 0 || sourceX+1 == s.width ||
                        sourceY+1 == s.height || !pixels[index-1] || !pixels[index+1] ||
                        !pixels[index-s.width] || !pixels[index+s.width];
                    if (color == white) {
                        color = white;  // Painted eyes and luminous organs.
                    } else if (edge) {
                        color = sourceY < s.height/2 ? ink : accent;
                    } else if (revealed && (sourceY==s.height/2 || (sourceX%5==0 && sourceY%3==0))) {
                        color=fade(white,197);
                    } else if ((index + phase*3) % 29 == 0) {
                        color = fade(accent,145);
                    } else continue;
                }
                if(stage==3 && colourway && color!=white) {
                    for (unsigned shade=0;shade<5;++shade) {
                        if(color==s.colourways[0][shade]) {color=ramp[shade];break;}
                    }
                }
                if(compact && absolute((sourceX-s.width*.5f)*size-markX)<=mark.width*.5f+.9f &&
                    offset>=markY-.95f && offset<=markY+mark.height-.05f) continue;
                c.pixel(px+glitch,py,color);
            }
        }
    }
    if(compact) {
        const int first=-(mark.width/2);
        for(int row=0;row<mark.height;++row) for(int col=0;col<mark.width;++col) {
            if(mark.rows[row*mark.width+col]!='1')continue;
            const auto dot=pose.point(markX+(first+col)*pose.facing,markY+row);
            c.pixel(static_cast<int>(dot.x+.5f)+glitch,static_cast<int>(dot.y+.5f),ink);
        }
    }
    if(growth<1 && stage!=1) {
        // Rasterisation can map two source cells to one screen pixel. Preserve
        // each painted eye after the adjacent cheek has gone through that merge.
        constexpr int eyes[][4]={{12,7,-1,0},{-1,0,-1,0},{18,11,-1,0},{12,5,-1,0},
            {18,11,-1,0},{41,7,-1,0},{11,6,-1,0},{9,4,12,5},{18,11,-1,0},
            {19,11,-1,0},{9,12,16,12},{18,11,-1,0},{22,7,-1,0},
            {35,6,-1,0},{22,10,-1,0},{21,12,-1,0},
            {21,7,-1,0},{27,11,-1,0},{19,8,-1,0},{22,10,-1,0},{24,8,-1,0},
            {14,5,-1,0},{25,11,-1,0},{24,7,-1,0},{21,5,23,6},{17,8,-1,0},
            {31,6,-1,0},{40,7,-1,0}};
        static_assert(sizeof(eyes)/sizeof(*eyes)==HQ_SPECIES,"Eye anchors");
        for(unsigned eye=0;eye<4;eye+=2) {
            const int sx=eyes[f.species][eye], sy=eyes[f.species][eye+1];
            if(sx<0 || pixels[sy*s.width+sx]!=white) continue;
            const auto point=pose.point((sx-s.width*.5f)*size,(sy-s.height*.5f)*size);
            c.pixel(static_cast<int>(point.x+.5f)+glitch,static_cast<int>(point.y+.5f),white);
        }
    }
    if (glitch) c.line(x - s.width*size/2, y + 2, x + s.width*size/2, y + 2, accent);
}

void particles(const HqEngine &e, const Canvas &c, const Habitat &h,bool type) {
    if (!c.intersects(49, 222)) return;
    const int current = environmentShift(e,1);
    for (unsigned i = 0; i < 24; ++i) {
        const int y = 220 - (i * 37 + e.now / (e.region == 2 ? 83 : 155)) % 166;
        int x = static_cast<int>((i * 97 + e.region * 31) % 308 + 6);
        x += static_cast<int>(wave((e.now % 12000) * .001f + i) * (7.f+1.5f*current));
        if (current) {
            // Suspended specks follow the differential flow and recirculate offscreen.
            x += static_cast<int>(((e.now%320000)*(3+i%3))/1000 % 320)*current;
            x = (x%320+320)%320;
        }
        if(y-2<e.water.surface(x))continue;
        const Color ink = fade(i % 2 ? h.secondary : h.primary, e.region == 2 ? 140 : 97);
        const Color glint = fade(i % 2 ? h.primary : h.secondary, 126);
        // The reef's gas vents emit into the same moving bubble pool as the fish.
        if(e.region==2 && i%3==0)continue;
        if(type) {
            const char code=e.region==3 && i%4==0?'+':i%5==0?':':'.';
            sceneMark(c,x,y,code,ink);

        } else if (e.region == 3 && i % 4 == 0) {
            c.line(x - 2, y, x + 2, y, ink);
            c.line(x, y - 2, x, y + 2, ink);
            c.pixel(x, y, glint);
        } else {
            c.pixel(x, y, ink);
            if (i % 5 == 0) c.pixel(x + (e.region == 1 ? 0 : 2), y - 2, glint);
        }
    }
}
void bubbles(const HqEngine &e,const Canvas &c,const Habitat &h,unsigned stage) {
    for(const auto &b:e.bubbles)if(b.live){
        const int x=int(b.x+.5f),y=int(b.y+.5f);
        const bool large=b.speed>22;
        if(y-(large?3:2)<e.water.surface(x))continue;
        const Color rim=fade(h.primary,stage==1?158:144);
        c.bubble(x,y,large,rim,stage==1?rim:fade(white,stage==3?201:173));
    }
}
// Keep open faces between the stone's crest, fracture and foot; the prism
// otherwise turns every overlapping rock and root into one luminous slab.
void stone(const Canvas &c,int x,int y,int width,int height,Color lit,Color dark) {
    if(!c.intersects(y,y+height))return;
    const int left=x-width/2,right=x+width/2,shoulder=y+height/3;
    c.line(left,y+height-2,left+2,shoulder,dark);
    c.line(left+2,shoulder,x-width/8,y,lit);
    c.line(x-width/8,y,x+width/7,y+1,lit);
    c.line(x+width/7,y+1,right-2,shoulder+1,dark);
    c.line(right-2,shoulder+1,right,y+height-2,fade(dark,171));
    c.line(left+3,y+height,x-width/6,y+height,fade(dark,145));
    c.line(x-width/8,y+3,x-width/4,y+height/2,fade(lit,150));
}
void basalt(const Canvas &c,int x,int y,int width,int height) {
    if(!c.intersects(y-height-3,y+2))return;
    const Color face=rgb(57,62,101),rim=rgb(109,119,162);
    const int top=y-height,half=width/2,foot=width*4/5;
    c.line(x-half,top,x+1,top-2,rim);
    c.line(x+1,top-2,x+half,top,face);
    c.line(x-half,top,x-foot,y-1,face);
    c.line(x+half,top,x+foot,y-1,fade(face,169));
    c.line(x+1,top+2,x+2,y-3,fade(rim,137));
    for(int row=6;row<height-2;row+=14){
        const int edge=x-half-row*width/(height*3);
        c.line(edge,top+row,edge+width/4,top+row-1,fade(rim,162));
    }
}
void coralFan(const Canvas &c,int x,int y,int height,int lean) {
    if(!c.intersects(y-height-2,y+1)) return;
    const Color stalk=rgb(171,68,99), branch=rgb(218,99,109), tip=rgb(247,171,118);
    for (int ray=-2;ray<=2;++ray) {
        const int tx=x+lean+ray*height/4;
        const int ty=y-height+(ray*ray*height)/20;
        const int mx=(x+tx)/2, my=(y+ty)/2;
        c.line(x,y,mx,my,stalk); c.line(mx,my,tx,ty,branch);
        for(int side=-1;side<=1;side+=2) {
            const int fork=tx+side*(height/7);
            c.line(mx,my,fork,ty+height/6,branch);
            c.line(fork,ty+height/6,fork+side*2,ty+height/6-4,tip);
        }
        c.pixel(tx,ty-1,tip);
    }
}
void platform(const Canvas &c,int x,int y,int w,int h) {
    const Color far=rgb(38,70,73),near=rgb(73,121,111),corner=rgb(133,175,143);
    const int depth=w/4;
    c.line(x-w,y,x,y-h,far); c.line(x,y-h,x+w,y,far);
    c.line(x-w,y,x,y+h,near); c.line(x,y+h,x+w,y,near);
    c.line(x-w,y,x-w,y+depth/2,far); c.line(x,y+h,x,y+h+depth/2,far);
    c.line(x+w,y,x+w,y+depth/2,far); c.line(x-w,y+depth/2,x,y+h+depth/2,far);
    c.line(x,y+h+depth/2,x+w,y+depth/2,far);
    c.pixel(x-w,y,corner); c.pixel(x+w,y,corner);
}
void bottom(const HqEngine &e, const Canvas &c, const Habitat &h) {
    const int vegetation = environmentShift(e,2);
    if (!c.intersects(74,239)) return;
    constexpr Color stems[]={rgb(46,126,89),rgb(55,79,145),rgb(156,53,91),rgb(45,92,98)};
    constexpr Color leaves[]={rgb(111,210,136),rgb(122,145,230),rgb(250,137,115),rgb(147,194,169)};
    constexpr Color tips[]={rgb(191,235,151),rgb(174,184,244),rgb(255,198,122),rgb(192,213,186)};
    const Color stem=stems[e.region],leaf=leaves[e.region],tip=tips[e.region];
    if(e.region==3) {
        platform(c,34,223,32,6); platform(c,96,228,21,5);
        platform(c,160,226,30,5); platform(c,239,220,24,6); platform(c,290,226,27,5);
    } else {
        auto seabed=[&](int x){return 228+static_cast<int>(wave(x*.037f)*3+wave(x*.095f)*1.7f);};
        for(int x=0;x<320;x+=4){
            int y=seabed(x);
            c.line(x,y,x+4,seabed(x+4),fade(h.secondary,162));
            if((x*17)%13<5)c.pixel(x+1,y+3,fade(tip,100));
            if(x%12==0)c.line(x,y+7,x+3,y+7,fade(stem,115));
        }
        if(e.region==0) {
            stone(c,28,212,47,16,fade(leaf,160),fade(h.secondary,145));
            stone(c,81,218,29,11,fade(leaf,135),fade(h.secondary,130));
            stone(c,224,216,40,15,fade(leaf,135),fade(h.secondary,140));
            stone(c,286,208,56,22,fade(leaf,155),fade(h.secondary,158));
        } else if(e.region==1) {
            basalt(c,14,227,16,53); basalt(c,33,229,19,37); basalt(c,53,227,12,20);
            basalt(c,86,228,15,15); basalt(c,233,229,12,17);
            basalt(c,266,228,20,30); basalt(c,286,228,15,53); basalt(c,304,229,18,68);
        } else {
            coralFan(c,33,229,57,-2); coralFan(c,78,228,29,3);
            coralFan(c,214,231,25,-2); coralFan(c,264,228,62,2); coralFan(c,295,229,34,2);
        }
    }
    for(unsigned i=0;i<plants;i++){
        const int amount=e.grass[e.region][i/3];
        const Point base=weedPoint(e,i,0),crown=weedTip(e,i);
        if(!c.intersects(int(crown.y)-1,int(base.y)+1))continue;
        const bool front=i%3==1;
        const bool bronze=e.region==0 && (i/3==2 || i/3==4);
        const Color shadow=bronze?rgb(107,80,72):fade(stem,175);
        const Color blade=fade(bronze?rgb(185,141,107):leaf,front?195:150);
        const Color edge=fade(bronze?rgb(218,176,139):tip,front?177:149);
        const float breadth=(front?2.65f:1.9f)*(.65f+amount*.004f+.07f*vegetation);
        const int steps=int((base.y-crown.y)/7)+2;
        Point last=base;
        // Scan one tapered blade per physical tip. Vary width across its length,
        // with only a short lit shoulder; there is no separate central stem.
        for(int k=1;k<=steps;k++){
            const float alongStem=float(k)/steps;
            const Point end=weedPoint(e,i,alongStem);
            if(e.tank.enabled && (k==steps/2 || k==steps-2) && steps>=5){
                const int side=((i+k)&1)?1:-1;
                const int reach=5+amount/20;
                const int x=int(end.x),y=int(end.y);
                c.line(x,y,x+side*reach/2,y-reach/2,blade,true);
                c.line(x+side*reach/2,y-reach/2,x+side*reach,y-reach,edge,true);
            }
            const int startY=int(last.y+.5f),endY=int(end.y+.5f);
            if(startY>endY && c.intersects(endY+1,startY)){
                for(int yy=startY;yy>endY;--yy){
                    if(!c.intersects(yy,yy))continue;
                    const float along=(base.y-yy)/(base.y-crown.y);
                    const float u=clamp((last.y-yy)/(last.y-end.y),0,1);
                    const int xx=int(last.x+(end.x-last.x)*u+.5f);
                    const float profile=clamp(4*along*(1-along)*(.68f+.58f*along),0,1);
                    const int width=1+int(breadth*profile);
                    const int left=xx-width/2;
                    c.line(left,yy,left+width-1,yy,along<.18f?shadow:blade);
                    if(width>1 && along>.31f && along<.68f)
                        c.pixel(i%3==0?left:left+width-1,yy,edge);
                }
            }
            last=end;
        }
        c.pixel(int(crown.x),int(crown.y),edge);
    }
}
void backgroundClock(const HqEngine &e,const Canvas &c,unsigned stage) {
    constexpr int top=80, faceWidth=4*clockDigitWidth+28;
    if(!e.synced || !c.intersects(top,top+clockDigitHeight-1))return;
    const int time=localMinutes(e);
    const unsigned digits[]={unsigned(time/600),unsigned(time/60%10),10,
                             unsigned(time%60/10),unsigned(time%10)};
    const Color edge=stage==1?rgb(12,15,15):stage==2?rgb(13,17,16):rgb(17,21,18);
    const Color colors[]={0,fade(edge,125),edge};
    Canvas clock=c;
    clock.exposure=256;
    if(e.night)clock.brightness=192;
    const int firstRow=clock.top>top?clock.top-top:0;
    const int stripEnd=clock.top+clock.rows-top;
    const int lastRow=stripEnd<clockDigitHeight?stripEnd:clockDigitHeight;
    int left=(HQ_WIDTH-faceWidth)/2;
    for(unsigned digit:digits){
        const int advance=digit==10?28:clockDigitWidth;
        const int origin=left+(advance-clockDigitWidth)/2;
        const auto &rows=clockRows[digit+(stage==1?0:11)];
        for(int y=firstRow;y<lastRow;++y)for(unsigned i=rows[y];i<rows[y+1];++i){
            const unsigned span=clockSpans[i];
            clock.line(origin+int(span&63),top+y,origin+int((span>>6)&63),top+y,colors[span>>12]);
        }
        left+=advance;
    }
}

Color shellInk(Color resting,Color raised,unsigned amount) {
    const unsigned back=255-amount;
    const unsigned r=((resting>>11)*back+(raised>>11)*amount+127)/255;
    const unsigned g=(((resting>>5)&63)*back+((raised>>5)&63)*amount+127)/255;
    const unsigned b=((resting&31)*back+(raised&31)*amount+127)/255;
    return static_cast<Color>((r<<11)|(g<<5)|b);
}
// A cutaway nautilus: a coiled chamber, a flared lip and a shaded aperture.
void conch(const Canvas &c,int y,unsigned light,unsigned lift,Color glow) {
    static const char *const shell[]={
        "        +++++              ",
        "      ++rrrrr++            ",
        "     +rr+++rrrr+           ",
        "    +rr++ss++rrr+          ",
        "   +rr+ss..ss+rrr+         ",
        "   +r+s.rrr.s+rrr+         ",
        "   +r+s.r+s.s+rrr+    ++   ",
        "   +r+s..ss.s+rrr+  ++rr+  ",
        "    +r+s...s+rrsr+++rrrs+  ",
        "    +rr+++++rrssrrr++s...+ ",
        "     +rrrrrrsssrrr+s...ss+ ",
        "      +rrrssssrrr+s..ss++  ",
        "       +ssssrrrrsssss++    ",
        "        ++sssrrrrrr++      ",
        "          +++++++++        "
    };
    if(!c.intersects(y-10,y+10))return;
    const Color edge=shellInk(rgb(136,154,145),fade(glow,light),lift);
    const Color ridge=shellInk(rgb(172,158,126),rgb(235,219,171),lift);
    const Color shade=shellInk(rgb(86,99,101),rgb(131,141,141),lift);
    const Color hollow=rgb(47,60,69);
    for(unsigned row=0;row<sizeof(shell)/sizeof(shell[0]);++row) {
        for(unsigned col=0;shell[row][col];++col) {
            const char dot=shell[row][col];
            if(dot!=' ') c.pixel(147+col,y-8+row,dot=='+'?edge:dot=='r'?ridge:dot=='s'?shade:hollow);
        }
    }
    if(lift) {
        light=light*lift/255;
        c.line(151,y+8,163,y+9,fade(glow,light/4));
        c.pixel(170,y-8,fade(glow,light/2)); c.pixel(148,y-6,fade(glow,light/3));
    }
}
void dialogue(const HqEngine &e, const Canvas &c, const Habitat &h,bool type) {
    const uint32_t age = e.now - e.speechTime;
    const float travel=e.shellTravelMs/static_cast<float>(shellTravelTime);
    const float eased=travel*travel*(3.f-2.f*travel);
    const int y=222-static_cast<int>(36*eased+.5f);
    const unsigned lift=static_cast<unsigned>(255*eased+.5f);
    const unsigned light = 155 + static_cast<unsigned>((wave((e.now % 24000) * .003f) + 1.f) * 47.f);
    if(type) {
        const Color shell=shellInk(rgb(156,156,130),fade(h.primary,light),lift);
        sceneWord(c,151,y-4," /~",shell);
        sceneWord(c,150,y,"(@)%>",shell);
        sceneWord(c,153,y+4,"~=-",fade(shell,170));
    }else conch(c,y,light,lift,h.primary);
    if (e.shell && (!e.speech[0] || !e.tank.enabled || age<tankCaptionMs)) {

        if (!e.speech[0]) {
            if(e.shellState==2) {
                if(type) characterPulse(c,160,y,20,fade(h.secondary,light));
                else c.ellipse(160,y,20,10,fade(h.secondary,light));
            }
            return;
        }
        const char *cursor = e.speech;
        int rowY = 48;
        const Color edge = fade(h.primary,187);
        while (*cursor && rowY-1<c.top+c.rows) {
            const PopupLine line = popupLine(cursor,270);
            const int x = 25;
            if (cursor==e.speech) {
                c.line(16,rowY+3,19,rowY+6,edge);
                c.line(19,rowY+6,16,rowY+9,edge);
            }
            popupText(c,x,rowY,cursor,line.end,white);
            cursor=line.end;
            while (*cursor==' ') ++cursor;
            if (!*cursor && (age/720)%2==0)
                c.line(x+line.width+1,rowY+15,x+line.width+5,rowY+15,edge);
            rowY+=19;
        }
    } else if (e.whisper.active) {
        const unsigned elapsed = e.now - e.whisper.born;
        const unsigned lifetime=e.tank.enabled?tankWhisperMs:legacyWhisperMs;
        if(elapsed>=lifetime)return;
        const char *text = whispers[e.whisper.index];
        const PopupLine line = popupLine(text,HQ_WIDTH-24);
        const Point up=bubbleUp(e.water);
        const float travel=elapsed/140.f;
        const int x=int(clamp(e.whisper.x+up.x*travel,12,HQ_WIDTH-line.width-10));
        const int yText=int(clamp(e.whisper.y+up.y*travel,x<61?28:8,218));
        const unsigned alpha = elapsed>lifetime-1500 ? (lifetime-elapsed)*197/1500 : 197;
        const Color bubbleInk=fade(h.secondary,alpha);
        c.bubble(x-6,yText+7,false,bubbleInk,type?bubbleInk:fade(h.primary,alpha));
        popupText(c,x,yText,text,line.end,fade(white,alpha));
        c.line(x+line.width+1,yText+15,x+line.width+4,yText+15,fade(h.primary,alpha));

    }
}
}

void drawScene(const HqEngine &e, const Canvas &c, unsigned preview) {
    const Habitat &h = habitats[e.region];
    const unsigned stage=preview?preview:displayed(e,e.fish[0],0);
    const bool type=stage==1;
    backgroundClock(e,c,stage);
    if(e.tank.enabled)drawAmbientTank(e,c,stage,false);
    if(type)characterSurface(e,c);else e.water.draw(c,e.region,e.now);
    if(type) characterBed(e,c); else bottom(e,c,h);
    if(e.tank.enabled)tankBackdrop(e,c,stage);
    fieldPatterns(e,c,stage);
    bubbles(e,c,h,stage);
    particles(e,c,h,type);
    apparatus(e,c,h,stage);
    if(e.tank.enabled){drawTankPlaythings(e,c,stage);drawTankRelics(e,c,stage);}
    constexpr unsigned viewBrightness[]={154,207,255};
    const unsigned viewLayers=e.tank.enabled?3:1;
    for(unsigned layerIndex=0;layerIndex<viewLayers;++layerIndex){
        for (unsigned i = 0; i < e.count; ++i) {
            const auto &resident = e.fish[i];
            if(!resident.id || (e.tank.enabled && fishViewLayer(resident)!=layerIndex))continue;
            Canvas layer = c;
            if(e.tank.enabled)layer.brightness=layer.brightness*viewBrightness[layerIndex]/255;
            if (resident.leaving) {
                const float t = clamp((e.now-resident.leaveAt)/2400.f, 0.f, 1.f);
                // Keep a faint swimming silhouette until its last fin clears the glass.
                layer.opacity = static_cast<unsigned>(255.f-179.f*t*t*(3.f-2.f*t)+.5f);
            }
            auto pose=swimPose(e,resident);
            if(e.tank.enabled && e.ambientTank.active==Encounter::alien){
                const auto &event=e.ambientTank;
                const unsigned age=e.now-event.started;
                const bool rising=event.exchangeTarget==resident.id && age>=1800 && age<4700;
                if(rising || (event.exchangeReturned==resident.id && age>=4700 && age<7300)){
                    const float step=rising?(age-1800)/2900.f:1.f-(age-4700)/2600.f;
                    const float lift=step*step*(3-2*step);
                    pose.x+=(event.shipX-pose.x)*lift;
                    pose.y+=(53-pose.y)*lift;
                    layer.opacity=255-unsigned(135*lift);
                }
            }
            fish(layer,resident,pose,stage,e.now/125+i*3,e.scare,
                 e.tank.enabled && stage!=3 && holoFishLit(e,resident));
            if (resident.biteUntil && static_cast<int32_t>(resident.biteUntil - e.now) > 0) {
                auto nose = fishMouth(e, resident, i, preview);
                int x = static_cast<int>(nose.x), y = static_cast<int>(nose.y) - 3;
                if(type) sceneMark(layer,x,y,39,white);
                else {layer.pixel(x,y,white);layer.pixel(x+2,y-1,h.primary);}
            }
            if(!e.tank.enabled)deviceLip(e,resident,c,stage);
        }
    }
    if(e.tank.enabled){drawBenthic(e,c,stage);drawAmbientTank(e,c,stage,true);drawTankRelics(e,c,stage,true);}
    for (const auto &food : e.food) {
        if (!food.live) continue;
        int x = static_cast<int>(food.x), y = static_cast<int>(food.y);
        morsel(c,x,y,food.kind,stage);
    }
    if (e.pulse) {
        const unsigned age = e.now - e.pulseTime;
        const int radius = 6 + age / 12;
        const Color ripple=fade(h.primary,(2200-age)*148/2200);
        if(type)characterPulse(c,e.pulseX,e.pulseY,radius,ripple);
        else c.ellipse(e.pulseX,e.pulseY,radius,2+radius/3,ripple);
    }
    dialogue(e,c,h,type);
}
}

static void renderPixels(const HqEngine *engine,uint16_t *buffer,int top,int rows,unsigned preview){
    for (int i = 0; i < rows * HQ_WIDTH; ++i) buffer[i] = 0;
    hq::Canvas canvas(buffer, top, rows);
    canvas.exposure = 256+32*hq::environmentShift(*engine,0);
    if(engine->tank.enabled)canvas.exposure+=static_cast<int>(24*engine->tank.dayLight);
    canvas.brightness = engine->night ? 136 : 255;
    hq::drawScene(*engine, canvas, preview <= 3 ? preview : 0);
}
void hq_render(const HqEngine *engine,uint16_t *buffer,int top,int rows) {
    hq_render_preview(engine,buffer,top,rows,0);
}
void hq_render_preview(const HqEngine *engine,uint16_t *buffer,int top,int rows,unsigned preview) {
    if(!engine || !buffer || top<0 || top>=HQ_HEIGHT || rows<1 || rows>HQ_HEIGHT-top)return;
    renderPixels(engine,buffer,top,rows,preview);
    if(engine->tank.enabled && engine->tank.filter)
        for(int y=0;y<rows;++y)
            for(int x=0;x<HQ_WIDTH;++x)
                buffer[y*HQ_WIDTH+x]=hq::tankFilterPixel(buffer[y*HQ_WIDTH+x],engine->tank.filter,top+y);
}

// Lookup tables avoid per-pixel floating point on the display module. Each entry is
// round(cap * (input / cap)^gamma); the night curve uses the rendered night cap.
void hq_render_prism(const HqEngine *engine,uint16_t *buffer,int top,int rows) {
    if(!engine || !buffer || top<0 || top>=HQ_HEIGHT || rows<1 || rows>HQ_HEIGHT-top)return;
    renderPixels(engine,buffer,top,rows,0);
    static constexpr uint8_t ramp5[2][32]={
        {0,5,7,9,10,11,13,14,15,16,17,18,18,19,20,21,22,22,23,24,24,25,26,26,27,28,28,29,29,30,30,31},
        {0,2,4,5,6,7,8,9,10,11,12,12,13,14,15,15,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16,16},
    };
    static constexpr uint8_t ramp6[2][64]={
        {0,6,9,12,14,16,17,19,20,22,23,24,25,26,28,29,30,31,32,33,34,34,35,36,37,38,39,40,40,41,42,43,43,44,45,46,46,47,48,48,49,50,50,51,52,52,53,54,54,55,55,56,57,57,58,58,59,60,60,61,61,62,62,63},
        {0,3,5,6,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,22,23,24,25,26,26,27,28,29,29,30,31,32,32,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33,33},
    };
    const auto *rb=ramp5[engine->night];
    const auto *green=ramp6[engine->night];
    const auto map=[&](uint16_t pixel){
        return static_cast<uint16_t>((rb[pixel>>11]<<11) | (green[(pixel>>5)&63]<<5) | rb[pixel&31]);
    };
    const unsigned filter=engine->tank.enabled?engine->tank.filter:0;
    for(int y=0;y<rows;++y){
        auto *row=buffer+y*HQ_WIDTH;
        if(filter && (filter!=1 || (top+y)%2!=0)){
            for(int x=0;x<HQ_WIDTH;++x)if(row[x])
                row[x]=map(hq::tankFilterPixel(row[x],filter,top+y));
        }else{
            for(int x=0;x<HQ_WIDTH;++x)if(row[x])row[x]=map(row[x]);
        }
    }
}

#ifdef HQ_WASM
extern "C" void hq_draw_specimen(uint16_t *buffer, unsigned id, unsigned stage, int rows) {
    for (int i = 0; i < rows * HQ_WIDTH; ++i) buffer[i] = 0;
    if (id >= HQ_SPECIES || stage < 1 || stage > 3) return;
    const hq::Canvas canvas(buffer, 0, rows);
    hq::Fish specimen{};
    specimen.species = id;
    specimen.x = HQ_WIDTH / 2;
    specimen.y = rows / 2;
    specimen.vx = 21.f;
    for (unsigned back = 0; back < hq::historySize; ++back) {
        unsigned index = (hq::historySize - back) & (hq::historySize - 1);
        specimen.path[index] = {specimen.x - back, specimen.y};
    }
    hq::SwimPose pose{specimen.x,specimen.y,0,1,0,1}; specimen.facingRight=true;
    hq::fish(canvas, specimen, pose, stage, 4, false);
}
#endif
