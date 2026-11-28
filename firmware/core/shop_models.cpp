#include "shop_models.h"
#include "character_scene.h"

namespace hq {
namespace {
struct Model {
    int width,height;
    Color base,accent;
    char rows[16][24];
    const char *marks[3];
};
// The same silhouettes and their signature marks are used on the glass and in the inventory.
const Model fixtures[]={
    {17,13,rgb(154,134,114),rgb(250,222,148),{
      "      ddddd","     dbbbb bd","    dbblllbbbd","   dblwwwwwlbbd",
      "  dbww     wwbbd","  dlw       wlbd","  dlw       wlbd","   dlww   wwlbd",
      "    dbwwwwwlbd","     dbbbbbbd","       dad","       dad","     ddbbdd"},
      {" /~\\ ","( o )","  =  "}},
    {17,13,rgb(81,149,161),rgb(157,226,209),{
      "  bbbbbbbbbbbbb"," dblddddddddllbd"," dbd   aa    dbd"," dbd    aaa  dbd",
      " dbd aa  aa  dbd"," dbd aaalw   dbd"," dbd   awba  dbd"," dbd  aa  aa dbd",
      " dbd aa    a dbd"," dbd         dbd"," dbbbbbbllllbbbd","  dddddddddddd",
      "    dd    dd"},
      {"[ ~ ]","[ @ ]","[ _ ]"}},
    {19,13,rgb(135,101,81),rgb(139,223,131),{
      "    aa     aa", "     aa  aaa   aa","      a  a    aa","   aa a  a   aa",
      "    aaa  aa  a","      a   a aa"," ddlllaallalalaadd"," dbbbddbdddbddbdbd",
      "  dbabbbabbbabbbd","  dbddddddddddbd","   dbbbbbbbbbbd","    dd      dd","    dd      dd"},
      {"Y Y Y","[:::]"," === "}},
    {17,14,rgb(134,116,173),rgb(210,159,220),{
      "      bbbbbbbbb","     blaaaaaald","     baaddddabd","    baddddalbd",
      "    baaddalb d","   badddalbd","   baddalabd","  baddalabd",
      "  badalabbd"," blllla lbd"," bbbbbbbbd","     dd","     dd","   bbbb"},
      {"  / ]"," /%/ ","[ /  "}},
    {19,12,rgb(111,147,172),rgb(164,208,219),{
      "  llllllllllllll"," dbbbbbbbbbbbbbbd"," db a  a  a  a bd"," db a  a  a  a bd",
      " db a  a  a  a bd"," db a  a  a  a bd"," db a  a  a  a bd"," db a  a  a  a bd",
      " dbbbbbbbbbbbbbbd","  dddddddddddddd","   bb        bb","   dd        dd"},
      {" === ","[|||]"," === "}},
    {21,16,rgb(173,132,93),rgb(240,196,136),{
      "             a  aa","           aaa aa","         bblwba","        bbdabb  aa",
      "       bbd      aa","      lbd","    bbwb","   bbabb","  bbdd",
      " bbld"," bbwbd","  bbbd","   dd","   bbd","  llllbd"," bbbbbbbd"},
      {"  /< "," /o  ","[_   "}},
    {19,16,rgb(131,157,172),rgb(232,199,126),{
      "   lllllllllll","  bbbbbbbbbbbbb","  bbaaaaaaaaabd","  bbaddddddaabd",
      "  bbadaaadaabbd","  bbadaaddaabbd","  bbadddaaaabbd","  bbaaaaaaaabbd",
      "  bbbbbbbbbbbbd","   dbbbbbbbbbd","    dbbbbbbbd","     dbbbbbd",
      "      dbbbd","       lbd","       bbd","        a"},
      {"[:::]"," \\=/ ","  v  "}},
    {19,13,rgb(105,145,148),rgb(144,227,208),{
      "     lllllll","    dbbbbbbbd","  dbbdadddadbbd"," dbbdadadadadbbd",
      "dbbdaddadaddadbbd","dbdaaddawaddaadbd","dbbdaddadaddadbbd"," dbbdadadadadbbd",
      "  dbbdadddadbbd","    dbbbbbbbd","     abbba","      dbd","     ddddd"},
      {" /-\\ ","<~+~>"," \\_/ "}}
};
const Model rations[]={
    {15,12,rgb(180,143,102),rgb(240,224,173),{
      "     aaa","    alwwa","     aabd","      dd","  aa       aa"," alwa     allad",
      "  add     abbd","   d       dd","       aa","      allba","       abbd","        dd"},
      {"  :  "," : : ","  :  "}},
    {15,13,rgb(72,151,93),rgb(155,230,137),{
      "          aaaa","        aaalwa","      aallaabd","     allaabbd","    allaaabbd",
      "   allaabbbd","  allaabbbd","  alaabbbd","  aaabbbd","  aabbbd","  abbbd"," abbd","add"},
      {"   / ","  %  "," /   "}},
    {18,13,rgb(207,126,136),rgb(255,189,165),{
      "             a  a","     aaa    a aa","    allaaaaaaa","   allbbaalwaa","  allbbbaabbawaa",
      "  albbbaabbbaab","  abbbbaabbbad","   bbbabaabad","   dbbba  a","    dbba","   aabba",
      "  aabbd","   dd"},
      {"   //"," (c; ","  \\  "}},
    {16,13,rgb(104,150,186),rgb(179,218,235),{
      "       aa","      alwa","     allwba","    alllabba","   alllabbbba","  alllabbabbba",
      " alllabbabbabbd"," alllabbbbbbbbd","  bblabbbbbbd","   bbbbbbddd","  aa dd   aa"," aabd    aabd","  dd      dd"},
      {"  ^  "," /#/ ","  .. "}}
};

void draw(const Canvas &c,int x,int y,const Model &m,unsigned stage) {
    if(!c.intersects(y-m.height/2-3,y+m.height/2+3))return;
    if(stage==1) {
        for(int i=0;i<3;++i)
            sceneWord(c,x-10,y-5+5*i,m.marks[i],i==1?m.accent:m.base);
        return;
    }
    for(int row=0;row<m.height;++row) {
        const char *line=m.rows[row];
        for(int col=0;line[col];++col) {
            const char cell=line[col];
            if(cell==' ')continue;
            if(stage==2) {
                // Preserve aperture edges and the occasional bright functional indicator.
                auto painted=[&](int py,int px) {
                    if(py<0 || py>=m.height || px<0 || px>=24)return false;
                    const char ch=m.rows[py][px];return ch && ch!=' ';
                };
                const bool edge=!painted(row-1,col)||!painted(row+1,col)||
                                !painted(row,col-1)||!painted(row,col+1);
                const bool indicator=cell=='w' || (cell=='l' && (row+col)%3==0);
                if(!edge && !indicator)continue;
            }
            Color ink=cell=='w'?rgb(248,248,220):cell=='a'||cell=='l'?m.accent:m.base;
            if(cell=='d')ink=fade(ink,stage==3?111:177);
            if(cell=='b' && stage==3)ink=fade(ink,207);
            if(cell=='a' && stage==3)ink=fade(ink,192);
            c.pixel(x-m.width/2+col,y-m.height/2+row,ink);
        }
    }
}
}
Point equipmentAnchor(unsigned item) {
    // Ceiling clamp, sidewall fittings and floor instruments leave the swimming lanes open.
    constexpr Point anchors[]={{72,15},{11,82},{66,224},{245,16},{308,112},{202,215},{160,17},{294,18}};
    return anchors[item];
}
void fixture(const Canvas &c,int x,int y,unsigned item,unsigned stage) {
    if(item<HQ_SHOP_ITEMS)draw(c,x,y,fixtures[item],stage);
}
void rationPortrait(const Canvas &c,int x,int y,unsigned item,unsigned stage) {
    if(item<4)draw(c,x,y,rations[item],stage);
}
}
