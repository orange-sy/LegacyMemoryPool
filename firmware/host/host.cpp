#include "engine.h"
#include "tank.h"
#include "benthic.h"
#include "local_environment.h"
#include "audio.h"
#include "protocol.h"
#include "popup_font.h"
#include "status_page.h"
#include "wake_word.h"
#include "voice_payload.h"
#include "conch_portrait.h"
#include <module_abi.h>
static module_host_api_v2 host;
static void *surface, *storage;
static HqEngine *pool,*stagedSave;
static uint16_t *stripe,*spareStripe,*frameBuffer,*displayedFrame;
static unsigned rows;
static bool writing,displayedValid;
static float levelX,levelY,levelZ;
static uint32_t consumedSound,framesSubmitted,renderUs,frameUs,displayPixels;
// An explicit local conch conversation owns a short PSRAM recording, never SD.
static constexpr unsigned maxVoiceBytes=8*16000*2;
static uint8_t *voiceBuffer;
static unsigned voiceBytes;
static char micNotice[121],replyCaption[1025];
struct CaptionRow { uint16_t offset,bytes,width; };
static CaptionRow captionRows[64];
static struct {
    char question[1025];
    CaptionRow rows[64];
    unsigned count,first,phase;
    uint32_t questionAt;
    bool dirty,painted;
} voicePanel;
static constexpr int voicePanelTop=118,voiceTextWidth=224;
static unsigned replyCaptionBytes,micNoticeBytes,captionCount,captionFirst,listenWidth;
static uint32_t replyCaptionAt,micNoticeAt;
static bool listeningCaption;
static constexpr unsigned captionScrollMs=1900;
static constexpr char listeningLabel[]=u8"正在聆听";
static TankStatusPage tankPage;
static hq::WakeWord wakeWord;
static void discardVoice(){
    if(voiceBuffer){
        volatile uint8_t *data=voiceBuffer;
        for(unsigned i=0;i<voiceBytes;i++)data[i]=0;
        host.heap.free(voiceBuffer);voiceBuffer=nullptr;
    }
    voiceBytes=0;
}

// A subtitle is published only after all ordered bytes pass the core UTF-8 validator.
static struct {
    char bytes[120];
    uint32_t updated;
    uint16_t session;
    uint8_t total, received;
} subtitle;
static int clearSubtitle(lua_State*){subtitle={};return 0;}

// All Lua calls run on the foreground interpreter. pushlstring copies its input
// before returning, so saves and PCM can share a single staging allocation.
static union { int16_t pcm[5800]; uint8_t save[hq::tankSaveBytes]; } scratch;
namespace {
// A 120-byte shell message fits at most 60 non-ASCII code points.
struct CachedGlyph { uint32_t code; uint8_t advance, dots[18]; };
CachedGlyph glyphCache[64];
unsigned glyphCount, nextGlyph, fontRecords;
constexpr unsigned popupHeaderBytes=4,popupRecordBytes=22;
void *fontFile;
uint8_t *fontData;

void openPopupFont(const char *dir){
    if(fontRecords || !dir || !*dir || !host.sd.open || !host.file.close || !host.file.seek ||
       !host.file.read || !host.file.size_bytes)return;
    char path[256];
    constexpr char resource[]="/modules/popup.bin";
    unsigned n=0;
    while(dir[n]){
        if(n+sizeof resource>=sizeof path)return;
        path[n]=dir[n];++n;
    }
    if(n && path[n-1]=='/')--n;
    for(unsigned i=0;i<sizeof resource;i++)path[n+i]=resource[i];
    // Vendor programs accept SD-root-relative paths on some host versions.
    int err=host.sd.open(path,MODULE_FILE_READ,&fontFile);
    if(err && path[0]=='/' && path[1]=='s' && path[2]=='d' && path[3]=='/')
        err=host.sd.open(path+3,MODULE_FILE_READ,&fontFile);
    if(err || !fontFile){fontFile=nullptr;return;}
    uint64_t size=0;
    char header[popupHeaderBytes];size_t read=0;
    if(host.file.size_bytes(fontFile,&size) || size<=popupHeaderBytes ||
       size>popupHeaderBytes+0x110000*popupRecordBytes ||
       (static_cast<unsigned>(size)-popupHeaderBytes)%popupRecordBytes ||
       host.file.seek(fontFile,0,MODULE_SEEK_SET) ||
       host.file.read(fontFile,header,sizeof header,&read) || read!=sizeof header ||
       header[0]!='P' || header[1]!='F' || header[2]!='B' || header[3]!='1'){
        host.file.close(fontFile);fontFile=nullptr;return;
    }
    fontRecords=(static_cast<unsigned>(size)-popupHeaderBytes)/popupRecordBytes;
    const unsigned bytes=fontRecords*popupRecordBytes;
    fontData=static_cast<uint8_t*>(host.heap.malloc(bytes,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    if(!fontData)return; // Keep the bounded SD lookup on smaller devices.
    if(host.file.read(fontFile,fontData,bytes,&read) || read!=bytes){
        host.heap.free(fontData);fontData=nullptr;
        return;
    }
    host.file.close(fontFile);fontFile=nullptr;
}
}
extern "C" bool hq_read_popup_glyph(uint32_t code,uint8_t *advance,uint8_t dots[18]){
    if(!fontRecords || code>0x10ffff)return false;
    CachedGlyph *glyph=nullptr;
    for(unsigned i=0;i<glyphCount;i++)if(glyphCache[i].code==code){glyph=&glyphCache[i];break;}
    if(!glyph){
        glyph=&glyphCache[nextGlyph];
        nextGlyph=(nextGlyph+1)%64;
        if(glyphCount<64)++glyphCount;
        glyph->code=code;glyph->advance=0;
        unsigned left=0,right=fontRecords;
        while(left<right){
            unsigned mid=left+(right-left)/2;
            uint8_t record[popupRecordBytes];size_t read=0;
            const unsigned offset=mid*popupRecordBytes;
            const uint8_t *raw=fontData ? fontData+offset : record;
            if(!fontData && (host.file.seek(fontFile,popupHeaderBytes+offset,MODULE_SEEK_SET) ||
               host.file.read(fontFile,record,sizeof record,&read) || read!=sizeof record))break;
            unsigned current=raw[0]|(unsigned(raw[1])<<8)|(unsigned(raw[2])<<16);
            if(current<code)left=mid+1;
            else if(current>code)right=mid;
            else{
                if(raw[3]==6 || raw[3]==12){
                    glyph->advance=raw[3];
                    for(unsigned i=0;i<18;i++)glyph->dots[i]=raw[4+i];
                }
                break;
            }
        }
    }
    if(!glyph->advance)return false;
    *advance=glyph->advance;
    for(unsigned i=0;i<18;i++)dots[i]=glyph->dots[i];
    return true;
}
static const module_manifest_t manifest = {MODULE_MANIFEST_MAGIC,MODULE_ABI_VERSION,sizeof(module_manifest_t),"pool","1.0.0","Legacy Memory Pool",0,MODULE_BOOTSTRAP_ABI_VERSION};
#define EXPORT extern "C" __attribute__((visibility("default"),used))
EXPORT const module_manifest_t *module_query_v1(){ return &manifest; }
static bool closeDisplay(){
    if(!surface)return true;
    for(unsigned attempt=0;attempt<24;++attempt){
        int err=0;
        if(writing){
            err=host.display.endWrite(surface);
            if(!err)writing=false;
        }
        if(!err){
            err=host.display.release(surface);
            if(!err){surface=nullptr;return true;}
        }
        if(err!=MODULE_ERR_BUSY || !host.time.delay)return false;
        host.time.delay(2);
    }
    return false;
}
EXPORT void module_destroy_v1(void *){
    discardVoice();
    if(stagedSave){host.heap.free(stagedSave);stagedSave=nullptr;}
    if(fontFile)host.file.close(fontFile);
    if(fontData)host.heap.free(fontData);
    fontData=nullptr;
    fontFile=nullptr;glyphCount=nextGlyph=fontRecords=0;
    // The DMA stripe remains owned by the display until endWrite succeeds.
    const bool released=closeDisplay();
    if(released || !writing){
        if(stripe)host.heap.free(stripe);
        if(spareStripe)host.heap.free(spareStripe);
    }
    if(displayedFrame)host.heap.free(displayedFrame);
    if(frameBuffer)host.heap.free(frameBuffer);
    if(storage)host.heap.free(storage);
    storage=surface=nullptr;stripe=spareStripe=frameBuffer=displayedFrame=nullptr;pool=nullptr;writing=false;
}
template<class Proc>
static int resolveProc(module_host_resolve_v2_fn resolver,void *ctx,uint32_t id,Proc &slot){
    slot=nullptr;
    void *address=nullptr;
    int err=module_sdk_resolve_required_v2(resolver,ctx,id,&address);
    if(!err)slot=reinterpret_cast<Proc>(address);
    return err;
}
EXPORT int32_t module_create_v2(module_host_resolve_v2_fn resolver,void *ctx,const module_open_info_t *info,void **out){
    if(!out || !resolver)return MODULE_ERR_INVALID_ARG;
    if(pool)return MODULE_ERR_BUSY;
    *out=nullptr;
    int err;
    // Only these v3 procedures are called by the foreground renderer.
#define BIND(id,slot) if((err=resolveProc(resolver,ctx,MODULE_PROC_##id##_V1,host.slot)))return err
    BIND(DISPLAY_GET_CAPS,display.get_caps);
    BIND(DISPLAY_ACQUIRE,display.acquire);
    BIND(DISPLAY_RELEASE,display.release);
    BIND(DISPLAY_START_WRITE,display.startWrite);
    BIND(DISPLAY_PUSH_IMAGE_DMA,display.pushImageDMA);
    BIND(DISPLAY_END_WRITE,display.endWrite);
    BIND(TIME_MICROS,time.micros);
    BIND(TIME_MILLIS,time.millis);
    BIND(HEAP_MALLOC,heap.malloc);
    BIND(HEAP_FREE,heap.free);
    BIND(LUA_CHECKINTEGER,lua.checkinteger);
    BIND(LUA_PUSHINTEGER,lua.pushinteger);
    BIND(LUA_PUSHLSTRING,lua.pushlstring);
    BIND(LUA_CHECKLSTRING,lua.checklstring);
    BIND(LUA_NEWTABLE,lua.newtable);
    BIND(LUA_PUSHCFUNCTION,lua.pushcfunction);
    BIND(LUA_SETFIELD,lua.setfield);
#undef BIND
    resolveProc(resolver,ctx,MODULE_PROC_TIME_DELAY_V1,host.time.delay);
    resolveProc(resolver,ctx,MODULE_PROC_SD_OPEN_V1,host.sd.open);
    resolveProc(resolver,ctx,MODULE_PROC_FILE_CLOSE_V1,host.file.close);
    resolveProc(resolver,ctx,MODULE_PROC_FILE_READ_V1,host.file.read);
    resolveProc(resolver,ctx,MODULE_PROC_FILE_SEEK_V1,host.file.seek);
    resolveProc(resolver,ctx,MODULE_PROC_FILE_SIZE_BYTES_V1,host.file.size_bytes);
    module_display_caps_t caps{};caps.size=sizeof(caps);
    if(host.display.get_caps(&caps)||caps.width!=320||caps.height!=240)return MODULE_ERR_UNSUPPORTED;
    rows=caps.max_dma_rows && caps.max_dma_rows<16 ? caps.max_dma_rows :16;
    storage=host.heap.malloc(hq_engine_bytes(),MODULE_HEAP_8BIT);
    stripe=(uint16_t*)host.heap.malloc(rows*640,MODULE_HEAP_INTERNAL|MODULE_HEAP_DMA|MODULE_HEAP_8BIT);
    if(!storage||!stripe){module_destroy_v1(nullptr);return MODULE_ERR_NO_MEMORY;}
    module_display_desc_t desc{sizeof(desc),320,240,MODULE_PIXEL_RGB565,0};
    err=host.display.acquire("pool",&desc,&surface);if(err){module_destroy_v1(nullptr);return err;}
    spareStripe=(uint16_t*)host.heap.malloc(rows*640,MODULE_HEAP_INTERNAL|MODULE_HEAP_DMA|MODULE_HEAP_8BIT);
    const auto frameBytes=HQ_WIDTH*HQ_HEIGHT*sizeof(uint16_t);
    frameBuffer=static_cast<uint16_t*>(host.heap.malloc(frameBytes,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    if(frameBuffer)
        displayedFrame=static_cast<uint16_t*>(host.heap.malloc(frameBytes,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    if(info && info->size>=offsetof(module_open_info_t,app_dir)+sizeof(info->app_dir))
        openPopupFont(info->app_dir);
    pool=hq_init(storage,hq_engine_bytes(),host.time.micros());
    micNoticeBytes=replyCaptionBytes=captionCount=captionFirst=listenWidth=0;
    listeningCaption=false;
    voicePanel={};
    displayedValid=false;
    consumedSound=framesSubmitted=renderUs=frameUs=displayPixels=0;subtitle={};tankPage={};levelX=levelY=0;levelZ=1;*out=pool;return MODULE_OK;
}
static int number(lua_State *L,int i){return (int)host.lua.checkinteger(L,i);}
static int result(lua_State *L,int n){host.lua.pushinteger(L,n);return 1;}
static int binary(lua_State *L,const void *data,size_t n){host.lua.pushlstring(L,(const char*)data,n);return 1;}
static int millis(lua_State *L){host.lua.pushinteger(L,host.time.millis());return 1;}
static int frameCount(lua_State *L){host.lua.pushinteger(L,framesSubmitted);return 1;}
static int touch(lua_State *){
    pool->lastTouch=host.time.millis();
    return 0;
}
static int frameStats(lua_State *L){
    host.lua.pushinteger(L,framesSubmitted);
    host.lua.pushinteger(L,renderUs);
    host.lua.pushinteger(L,frameUs);
    host.lua.pushinteger(L,frameBuffer?1:0);
    host.lua.pushinteger(L,displayPixels);
    return 5;
}
static int eventSerial(lua_State *L){host.lua.pushinteger(L,pool->serial);return 1;}
static int popupFont(lua_State *L){
    size_t size=0;
    openPopupFont(host.lua.checklstring(L,1,&size));
    return result(L,fontRecords);
}
static int exitDisplay(lua_State *L){return result(L,closeDisplay());}
static int wakeLoad(lua_State *L){
    size_t n=0;
    const auto *data=reinterpret_cast<const uint8_t*>(host.lua.checklstring(L,1,&n));
    return result(L,wakeWord.load(data,n));
}
static int wakeReset(lua_State *){wakeWord.reset();return 0;}
static int wakeFeed(lua_State *L){
    size_t n=0;
    const auto *data=reinterpret_cast<const uint8_t*>(host.lua.checklstring(L,1,&n));
    for(size_t i=0;i+3<n;i+=4){
        const int16_t sample=int16_t(uint16_t(data[i+2])|(uint16_t(data[i+3])<<8));
        if(wakeWord.accept(sample))return result(L,1);
    }
    return result(L,0);
}
static int voiceBegin(lua_State *L){
    discardVoice();
    voiceBuffer=static_cast<uint8_t*>(host.heap.malloc(maxVoiceBytes,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    return result(L,voiceBuffer!=nullptr);
}
static int voiceAppend(lua_State *L){
    size_t bytes=0;auto raw=reinterpret_cast<const uint8_t*>(host.lua.checklstring(L,1,&bytes));
    if(!voiceBuffer)return result(L,0);
    for(size_t i=0;i+3<bytes && voiceBytes<maxVoiceBytes;i+=4){
        voiceBuffer[voiceBytes++]=raw[i+2];voiceBuffer[voiceBytes++]=raw[i+3];
    }
    return result(L,voiceBytes);
}
static int voiceChunk(lua_State *L){
    unsigned offset=number(L,1),length=number(L,2);
    if(!voiceBuffer || offset>=voiceBytes || length>8192)return 0;
    if(length>voiceBytes-offset)length=voiceBytes-offset;
    return binary(L,voiceBuffer+offset,length);
}
static int voiceClear(lua_State*){discardVoice();return 0;}
static int voiceLevel(lua_State *L){
    size_t size=0;
    const auto *raw=reinterpret_cast<const uint8_t*>(host.lua.checklstring(L,1,&size));
    const unsigned count=size/4;
    if(!count || count>640)return result(L,0);
    unsigned high=0,low=0;
    int sum=0;
    for(unsigned i=0;i<count*4;i+=4){
        const int s=static_cast<int16_t>(raw[i+2]|(unsigned(raw[i+3])<<8));
        const unsigned energy=static_cast<unsigned>(s*s);
        high+=energy>>8;low+=energy&255;sum+=s;
    }
    const int mean=sum/static_cast<int>(count);
    const unsigned power=(high/count)*256+((high%count)*256+low)/count;
    const unsigned offset=static_cast<unsigned>(mean*mean);
    return result(L,power>offset?power-offset:0);
}
static int voiceWave(lua_State *L){
    if(!voiceBuffer || !voiceBytes)return 0;
    const unsigned size=hq::waveHeaderBytes+voiceBytes;
    auto *data=static_cast<uint8_t*>(host.heap.malloc(size,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    if(!data)return 0;
    hq::waveHeader(data,voiceBytes);
    for(unsigned i=0;i<voiceBytes;++i)data[hq::waveHeaderBytes+i]=voiceBuffer[i];
    binary(L,data,size);
    host.heap.free(data);
    return 1;
}
static int voiceBase64(lua_State *L){
    size_t size=0;
    const auto *src=reinterpret_cast<const uint8_t*>(host.lua.checklstring(L,1,&size));
    if(!size || size>maxVoiceBytes+hq::waveHeaderBytes)return 0;
    const size_t encoded=4*((size+2)/3);
    auto *dest=static_cast<char*>(host.heap.malloc(encoded,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    if(!dest)return 0;
    hq::encodeBase64(src,size,dest);
    binary(L,dest,encoded);
    host.heap.free(dest);
    return 1;
}
static int voiceReply(lua_State *L){
    size_t size=0;
    const auto *encoded=host.lua.checklstring(L,1,&size);
    const unsigned master=number(L,2);
    if(!size || size>2600000 || master>100)return 0;
    const bool raw=number(L,3)!=0;
    auto *data=raw?nullptr:static_cast<uint8_t*>(host.heap.malloc((size/4)*3,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    if(!raw && !data)return 0;
    const auto wave=raw? hq::parseVoiceWave(reinterpret_cast<const uint8_t*>(encoded),size):
        hq::parseVoiceWave(data,hq::decodeBase64(encoded,size,data));
    if(!wave.frames){if(data)host.heap.free(data);return 0;}
    const unsigned count=(wave.count/wave.rate)*hq::voiceRate+(wave.count%wave.rate)*hq::voiceRate/wave.rate;
    if(!count){if(data)host.heap.free(data);return 0;}
    auto *pcm=static_cast<uint8_t*>(host.heap.malloc(count*2,MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT));
    if(!pcm){if(data)host.heap.free(data);return 0;}
    hq::renderVoicePcm(wave,master,pcm,count);
    if(data)host.heap.free(data);
    binary(L,pcm,count*2);
    host.heap.free(pcm);
    return 1;
}
static int voiceCaption(lua_State *L){
    size_t size=0;
    const char *text=host.lua.checklstring(L,1,&size);
    const auto visible=hq::popupLine(text,286);
    size_t length=visible.end-text;
    if(length>120 || length>size)length=0;
    for(size_t i=0;i<length;++i)replyCaption[i]=text[i];
    replyCaptionBytes=visible.width ? length : 0;
    replyCaption[replyCaptionBytes]=0;
    captionCount=replyCaptionBytes?1:0;captionFirst=0;
    captionRows[0]={0,uint16_t(replyCaptionBytes),uint16_t(visible.width)};
    if(replyCaptionBytes)replyCaptionAt=host.time.millis();
    return result(L,length);
}
static size_t captionLength(const char *source,size_t size,size_t capacity){
    size_t bytes=size<capacity?size:capacity-1;
    while(bytes<size && bytes && (static_cast<uint8_t>(source[bytes])&0xc0)==0x80)--bytes;
    return bytes;
}
static unsigned wrapCaption(const char *text,CaptionRow *rows,unsigned limit,int width){
    const char *line=text;
    unsigned count=0;
    while(*line && count<limit){
        const auto fit=hq::popupLine(line,width);
        if(fit.end==line)break;
        if(fit.width)rows[count++]={uint16_t(line-text),uint16_t(fit.end-line),uint16_t(fit.width)};
        line=fit.end;
        while(*line==' ')++line;
    }
    return count;
}
static int voiceBubble(lua_State *L){
    size_t size=0;
    const char *source=host.lua.checklstring(L,1,&size);
    const size_t bytes=captionLength(source,size,sizeof replyCaption);
    bool extension=replyCaptionBytes && bytes>replyCaptionBytes;
    for(size_t i=0;extension && i<replyCaptionBytes;++i)extension=replyCaption[i]==source[i];
    const unsigned priorFirst=captionFirst;
    for(size_t i=0;i<bytes;++i)replyCaption[i]=source[i];
    replyCaption[bytes]=0;
    captionFirst=0;
    captionCount=wrapCaption(replyCaption,captionRows,64,voicePanel.phase?voiceTextWidth:270);
    replyCaptionBytes=captionCount?bytes:0;
    if(extension && captionCount>2)captionFirst=priorFirst;
    replyCaptionAt=host.time.millis()-captionFirst*captionScrollMs;
    voicePanel.dirty=true;
    return result(L,captionCount);
}
static int voiceQuestion(lua_State *L){
    size_t size=0;
    const char *source=host.lua.checklstring(L,1,&size);
    const size_t bytes=captionLength(source,size,sizeof voicePanel.question);
    __builtin_memcpy(voicePanel.question,source,bytes);
    voicePanel.question[bytes]=0;
    voicePanel.count=wrapCaption(voicePanel.question,voicePanel.rows,64,voiceTextWidth);
    voicePanel.first=0;voicePanel.questionAt=host.time.millis();voicePanel.dirty=true;
    return result(L,voicePanel.count);
}
static int voiceView(lua_State *L){
    const unsigned phase=number(L,1);
    if(phase>4 || phase==voicePanel.phase)return 0;
    if(!phase || !voicePanel.phase){
        voicePanel.painted=false;
        voicePanel.count=voicePanel.first=replyCaptionBytes=captionCount=captionFirst=0;
    }
    voicePanel.phase=phase;voicePanel.dirty=true;
    return 0;
}
static int voiceListening(lua_State *L){
    const bool next=number(L,1)!=0;
    if(next!=listeningCaption){
        listeningCaption=next;
        if(next && !listenWidth)listenWidth=hq::popupLine(listeningLabel,270).width;
    }
    return 0;
}
static void drawSpeechBubble(const hq::Canvas &canvas,int left,int top,int bottom,uint16_t border,uint16_t bg){
    if(!canvas.intersects(top,bottom))return;
    const int right=320-left;
    for(int y=top;y<=bottom;++y){
        const int inset=(y==top || y==bottom)?4:(y==top+1 || y==bottom-1)?2:0;
        canvas.line(left+inset,y,right-inset,y,border);
        if(y>top && y<bottom)canvas.line(left+inset+1,y,right-inset-1,y,bg);
    }
}
static void drawReplyCaption(const hq::Canvas &canvas){
    if(!replyCaptionBytes && !listeningCaption)return;
    const bool transcript=replyCaptionBytes!=0;
    const bool scroll=transcript && captionCount>2;
    const unsigned shown=transcript && captionCount>1?2:1;
    const int top=shown==2?191:210;
    const auto bg=pool->night?hq::rgb(9,20,24):hq::rgb(12,35,42);
    const auto border=pool->night?hq::rgb(35,66,68):hq::rgb(64,120,121);
    const auto ink=pool->night?hq::rgb(182,210,204):hq::rgb(231,247,239);
    if(listeningCaption){
        const int listenTop=transcript?top-29:top;
        if(canvas.intersects(listenTop,listenTop+24)){
            drawSpeechBubble(canvas,(320-listenWidth)/2-10,listenTop,listenTop+24,border,bg);
            hq::popupText(canvas,(320-listenWidth)/2,listenTop+4,listeningLabel,listeningLabel+sizeof listeningLabel-1,ink,false);
        }
    }
    if(!transcript || !canvas.intersects(top,237))return;
    unsigned width=captionRows[captionFirst].width;
    if(shown==2 && captionRows[captionFirst+1].width>width)width=captionRows[captionFirst+1].width;
    const int left=(320-width-(scroll?8:0))/2-10,right=320-left;
    drawSpeechBubble(canvas,left,top,234,border,bg);
    canvas.line(155,235,165,235,bg);
    canvas.line(158,236,162,236,border);
    for(unsigned i=0;i<shown;++i){
        const auto row=captionRows[captionFirst+i];
        const char *text=replyCaption+row.offset;
        hq::popupText(canvas,(320-row.width-(scroll?8:0))/2,top+4+19*i,text,text+row.bytes,ink,false);
    }
    if(scroll){
        constexpr unsigned track=29;
        const unsigned thumb=track*2/captionCount>4?track*2/captionCount:4;
        const int offset=(track-thumb)*captionFirst/(captionCount-2);
        canvas.line(right-6,top+7,right-6,top+7+track,border);
        canvas.line(right-6,top+7+offset,right-6,top+7+offset+thumb,ink);
    }
}
static int voiceNotice(lua_State *L){
    size_t n=0;const char *text=host.lua.checklstring(L,1,&n);
    if(n>120)return result(L,0);
    for(size_t i=0;i<n;i++)micNotice[i]=text[i];
    micNotice[n]=0;micNoticeBytes=hq::popupLine(micNotice,304).end-micNotice;
    if(micNoticeBytes)micNoticeAt=host.time.millis();
    return result(L,1);
}
static int sessionToken(lua_State *L){
#ifdef __XTENSA__
    // Wi-Fi is active when LAN sessions are issued. Space independent reads
    // of ESP32-S3 WDEV_RND_REG below Espressif's maximum sample frequency.
    char token[32];
    const char hex[]="0123456789abcdef";
    for(unsigned word=0;word<4;++word){
        const uint32_t started=host.time.micros();
        while(uint32_t(host.time.micros()-started)<100){}
        uint32_t random=*reinterpret_cast<volatile const uint32_t*>(0x6003507c);
        for(unsigned n=0;n<8;++n){token[word*8+n]=hex[random&15];random>>=4;}
    }
    return binary(L,token,sizeof(token));
#else
    (void)L;return 0;
#endif
}
static int statusAddress(lua_State *L){
    size_t length=0;
    const char *url=host.lua.checklstring(L,1,&length);
    tankPage.setAddress(url,length);
    return 0;
}
static int statusPage(lua_State *L){
    tankPage.visible=number(L,1)!=0;
    return 0;
}
static int say(lua_State *L){
    size_t n=0;const char *text=host.lua.checklstring(L,1,&n);
    int ok=n<=120 && hq_shell(pool,text,static_cast<unsigned>(n));
    if(ok)hq::popupLine(pool->speech,1024);
    return result(L,ok);
}
static void paintFrame(uint16_t *pixels,int top,int height){
    const hq::Canvas canvas(pixels,top,height);
    if(tankPage.visible){
        tankPage.draw(*pool,canvas);
        return;
    }
    hq_render_prism(pool,pixels,top,height);
    if(micNoticeBytes && top<64 && top+height>44)
        hq::popupText(canvas,8,46,micNotice,micNotice+micNoticeBytes,pool->night?0x8410:0xffff);
    drawReplyCaption(canvas);
}
static void drawPortrait(const hq::Canvas &canvas){
    constexpr int startX=(HQ_WIDTH-2*conchPortrait::width)/2,startY=3;
    for(int y=0;y<conchPortrait::height;++y){
        const int screenY=startY+2*y;
        if(!canvas.intersects(screenY,screenY+1))continue;
        for(int x=0;x<conchPortrait::width;){
            const auto indexAt=[&](int col){
                const auto packed=conchPortrait::pixels[(y*conchPortrait::width+col)/2];
                return (col&1)?packed&15:packed>>4;
            };
            const auto index=indexAt(x);
            int end=x+1;
            while(end<conchPortrait::width && indexAt(end)==index)++end;
            if(index){
                const auto ink=conchPortrait::palette[index];
                canvas.line(startX+x*2,screenY,startX+end*2-1,screenY,ink);
                canvas.line(startX+x*2,screenY+1,startX+end*2-1,screenY+1,ink);
            }
            x=end;
        }
    }
}
static void drawVoiceText(const hq::Canvas &canvas,const char *text,const CaptionRow *rows,
                          unsigned count,unsigned first,int y,uint16_t ink){
    for(unsigned i=0;i<2 && first+i<count;++i){
        const auto row=rows[first+i];
        const auto *start=text+row.offset;
        hq::popupText(canvas,69,y+i*17,start,start+row.bytes,ink,false);
    }
    if(count>2){
        constexpr int track=27;
        const int thumb=track*2/count>4?track*2/count:4;
        const int offset=(track-thumb)*first/(count-2);
        canvas.line(297,y+2,297,y+2+track,hq::rgb(53,70,78));
        canvas.line(297,y+2+offset,297,y+2+offset+thumb,ink);
    }
}
static void paintVoicePanel(uint16_t *pixels,int top,int height,const uint16_t *frozen,bool initial){
    const hq::Canvas canvas(pixels,top,height);
    if(initial){
        if(!frozen)paintFrame(pixels,top,height);
        for(int i=0;i<HQ_WIDTH*height;++i){
            const auto pixel=frozen?frozen[i]:pixels[i];
            pixels[i]=(pixel&0xe79c)>>2;
        }
        drawPortrait(canvas);
    }
    if(!canvas.intersects(voicePanelTop,235))return;
    const auto edge=hq::rgb(65,81,101),fill=hq::rgb(11,20,30);
    const auto label=hq::rgb(154,177,193),questionInk=hq::rgb(188,220,215),replyInk=hq::rgb(227,222,239);
    drawSpeechBubble(canvas,14,voicePanelTop,235,edge,fill);
    canvas.line(24,143,296,143,edge);
    canvas.line(24,185,296,185,edge);
    constexpr const char *states[]={u8"",u8"正在连接",u8"正在聆听",u8"正在思考",u8"正在回答"};
    constexpr const char *you=u8"你",*conch=u8"海螺";
    canvas.line(24,130,27,130,questionInk);
    canvas.line(24,131,27,131,questionInk);
    const char *state=states[voicePanel.phase];
    hq::popupText(canvas,33,124,state,hq::popupLine(state,260).end,questionInk,false);
    constexpr const char *back=u8"前倾或后倾返回";
    const auto backLine=hq::popupLine(back,140);
    hq::popupText(canvas,296-backLine.width,124,back,backLine.end,label,false);
    hq::popupText(canvas,24,151,you,hq::popupLine(you,48).end,label,false);
    hq::popupText(canvas,24,193,conch,hq::popupLine(conch,48).end,label,false);
    drawVoiceText(canvas,voicePanel.question,voicePanel.rows,voicePanel.count,voicePanel.first,151,questionInk);
    drawVoiceText(canvas,replyCaption,captionRows,captionCount,captionFirst,193,replyInk);
}
static unsigned scrollPosition(uint32_t age,unsigned count){
    if(count<=2)return 0;
    const unsigned position=age/captionScrollMs;
    return position<count-2?position:count-2;
}
struct DirtyColumns { int left,right; };
static DirtyColumns changedColumns(const uint16_t *next,const uint16_t *prev,int height){
    // Buffers and rows are word-aligned. Compare adjacent RGB565 pixels together.
    using PixelPair=uint32_t __attribute__((may_alias));
    const auto *a=reinterpret_cast<const PixelPair*>(next);
    const auto *b=reinterpret_cast<const PixelPair*>(prev);
    constexpr int pairs=HQ_WIDTH/2;
    int left=pairs,right=0;
    for(int y=0;y<height && (left || right<pairs);++y,a+=pairs,b+=pairs){
        for(int x=0;x<left;++x)if(a[x]!=b[x]){left=x;break;}
        for(int x=pairs-1;x>=right && x>=left;--x)if(a[x]!=b[x]){right=x+1;break;}
    }
    return {left*2,right*2};
}
static int tick(lua_State *L){
    const auto start=host.time.micros();
    const uint32_t now=host.time.millis();
    hq_tick(pool,now);
    const bool dialogue=voicePanel.phase!=0;
    if(replyCaptionBytes){
        const auto age=now-replyCaptionAt;
        const unsigned steps=captionCount>2?captionCount-2:0;
        if(!dialogue && age>=hq::tankCaptionMs+steps*captionScrollMs){
            replyCaptionBytes=0;
        }else{
            const unsigned next=scrollPosition(age,captionCount);
            if(next!=captionFirst){captionFirst=next;voicePanel.dirty=true;}
        }
    }
    if(dialogue){
        const unsigned next=scrollPosition(now-voicePanel.questionAt,voicePanel.count);
        if(next!=voicePanel.first){voicePanel.first=next;voicePanel.dirty=true;}
        if(voicePanel.painted && !voicePanel.dirty && !writing)return result(L,pool->sleep?1:0);
    }
    if(micNoticeBytes && now-micNoticeAt>=hq::tankCaptionMs)micNoticeBytes=0;
    if(writing){
        if(host.display.endWrite(surface))return result(L,pool->sleep?1:0);
        writing=false;
    }
    const bool opening=dialogue && !voicePanel.painted;
    const int drawTop=dialogue && voicePanel.painted && frameBuffer?voicePanelTop:0;
    uint32_t paintUs=0;
    if(frameBuffer){
        const auto begin=host.time.micros();
        if(dialogue){
            const auto *frozen=opening && framesSubmitted?displayedFrame:nullptr;
            paintVoicePanel(frameBuffer+drawTop*HQ_WIDTH,drawTop,HQ_HEIGHT-drawTop,frozen,opening);
        }else paintFrame(frameBuffer,0,HQ_HEIGHT);
        paintUs=host.time.micros()-begin;
    }
    auto *buffer=stripe;
    bool complete=true;
    unsigned pixelsSent=0;
    for(int top=displayedValid?drawTop:0;top<HQ_HEIGHT;top+=rows){
        const int h=HQ_HEIGHT-top<(int)rows?HQ_HEIGHT-top:(int)rows;
        DirtyColumns columns{0,HQ_WIDTH};
        if(frameBuffer){
            const auto *next=frameBuffer+top*HQ_WIDTH;
            if(displayedValid)columns=changedColumns(next,displayedFrame+top*HQ_WIDTH,h);
            if(columns.right<=columns.left)continue;
            const int width=columns.right-columns.left;
            if(width==HQ_WIDTH){
                __builtin_memcpy(buffer,next,h*HQ_WIDTH*sizeof(uint16_t));
            }else{
                for(int y=0;y<h;++y)
                    __builtin_memcpy(buffer+y*width,next+y*HQ_WIDTH+columns.left,width*sizeof(uint16_t));
            }
        }else{
            const auto begin=host.time.micros();
            if(dialogue)paintVoicePanel(buffer,top,h,nullptr,true);
            else paintFrame(buffer,top,h);
            paintUs+=host.time.micros()-begin;
        }
        // The previous DMA transfer can overlap preparing this stripe.
        if(writing){
            if(host.display.endWrite(surface)){complete=false;break;}
            writing=false;
        }
        if(host.display.startWrite(surface)){complete=false;break;}
        writing=true;
        const int width=columns.right-columns.left;
        if(host.display.pushImageDMA(surface,columns.left,top,width,h,buffer)){complete=false;break;}
        pixelsSent+=width*h;
        if(!spareStripe){
            if(host.display.endWrite(surface)){complete=false;break;}
            writing=false;
        }else buffer=buffer==stripe?spareStripe:stripe;
    }
    if(writing && complete){
        if(host.display.endWrite(surface))complete=false;
        else writing=false;
    }
    displayedValid=complete && displayedFrame;
    if(displayedValid){
        auto *previous=displayedFrame;
        displayedFrame=frameBuffer;
        frameBuffer=previous;
        if(opening)__builtin_memcpy(frameBuffer,displayedFrame,HQ_WIDTH*HQ_HEIGHT*sizeof(uint16_t));
    }
    if(complete){
        if(dialogue){voicePanel.painted=true;voicePanel.dirty=false;}
        ++framesSubmitted;
        renderUs=paintUs;frameUs=host.time.micros()-start;displayPixels=pixelsSent;
    }
    return result(L,pool->sleep?1:0);
}
static void put16(uint8_t *p,uint16_t value){p[0]=value;p[1]=value>>8;}
static int status(lua_State *L){
    // Preserve the original 12-species wire prefix while the in-memory arrays grow.
    static_assert(HQ_SPECIES==28 && sizeof(HqFishStatus)==6 && HQ_CARE_BYTES==130,"phone layout");
    HqStatus s{};hq_status(pool,&s);
    uint8_t wire[231]{};
    __builtin_memcpy(wire,&s.samples,4);__builtin_memcpy(wire+4,&s.tech,4);
    put16(wire+8,s.discovery);
    wire[10]=s.region;wire[11]=s.count;wire[12]=s.sleep;wire[13]=s.night;
    wire[14]=s.beacons[0];wire[15]=s.beacons[1];
    __builtin_memcpy(wire+16,s.fish,60);
    __builtin_memcpy(wire+76,s.sync,12);
    __builtin_memcpy(wire+88,&s.settings,sizeof s.settings);
    wire[96]=s.event_count;wire[97]=s.reserved;wire[98]=s.sensor_support;wire[99]=s.sensor_disabled;
    for(unsigned i=0;i<12;i++)put16(wire+100+i*2,pool->meals[i]);
    hq_habitat_status(pool,wire+124);
    wire[130]=255; // Includes transient, UTF-8 shell subtitles.
    uint8_t identity[HQ_IDENTITY_BYTES];hq_identity_status(pool,identity);
    __builtin_memcpy(wire+131,identity,4);
    uint8_t careState[HQ_CARE_BYTES];hq_care_status(pool,careState);
    __builtin_memcpy(wire+135,careState,8);
    __builtin_memcpy(wire+143,s.sync+12,4);
    for(unsigned i=0;i<4;i++)put16(wire+147+i*2,pool->meals[12+i]);
    __builtin_memcpy(wire+155,careState+126,4);
    __builtin_memcpy(wire+159,s.sync+16,12);
    for(unsigned i=0;i<12;i++)put16(wire+171+i*2,pool->meals[16+i]);
    put16(wire+195,s.discovery>>16);put16(wire+197,pool->shinySeen>>16);
    for(unsigned region=0;region<4;region++)hq_layout_status(pool,region,wire+199+8*region);
    return binary(L,wire,sizeof wire);
}
static int identities(lua_State *L){uint8_t detail[HQ_IDENTITY_BYTES];hq_identity_status(pool,detail);return binary(L,detail,sizeof detail);}
static int care(lua_State *L){static_assert(HQ_CARE_BYTES==130,"care packet layout");
    uint8_t detail[HQ_CARE_BYTES];hq_care_status(pool,detail);return binary(L,detail,sizeof detail);}
static int night(lua_State *L){return result(L,pool->night?1:0);}
static int extended(lua_State *L){
    static_assert(HQ_LOCAL_BYTES==40 && sizeof(pool->cardSeen)==21,"local ecology layout");
    uint8_t detail[49];__builtin_memcpy(detail,pool->cardSeen+12,9);
    hq_local_status(pool,detail+9);return binary(L,detail,sizeof detail);}
static int zones(lua_State *L){static_assert(HQ_ZONE_BYTES==50,"individual transition layout");
    uint8_t data[HQ_ZONE_BYTES];hq_zone_status(pool,data);return binary(L,data,sizeof data);}
static int visitors(lua_State *L){static_assert(HQ_VISITOR_BYTES==12,"visitor condition layout");
    uint8_t data[HQ_VISITOR_BYTES];hq_visitor_status(pool,data);return binary(L,data,sizeof data);}
static int event(lua_State *L){unsigned i=number(L,1);HqEvent e;if(!hq_event(pool,i,&e))return 0;
    uint8_t data[13]={2};uint32_t id=pool->serial-i;for(int j=0;j<4;j++)data[1+j]=id>>(8*j);
    const auto *src=(const uint8_t*)&e;for(int j=0;j<8;j++)data[5+j]=src[j];return binary(L,data,13);}
static int motion(lua_State *L){// The prism reverses the board-X reading relative to the visible waterline.
    hq_motion(pool,-number(L,1)/4096.f,number(L,2)/4096.f);return 0;}
static int level(lua_State *L){
    const float x=-number(L,1)/4096.f,y=number(L,2)/4096.f,z=number(L,3)/4096.f;
    const float length=x*x+y*y+z*z;
    if(z<.55f || length<.64f || length>1.49f)return result(L,0);
    float inverse=1;
    for(unsigned i=0;i<5;++i)inverse*=1.5f-.5f*length*inverse*inverse;
    levelX=x*inverse;levelY=y*inverse;levelZ=z*inverse;
    pool->imuReady=false;
    pool->water.target=0;
    return result(L,1);
}
static int motion3(lua_State *L){
    // Rotate the measured acceleration so the saved resting vector points up.
    const float x=-number(L,1)/4096.f,y=number(L,2)/4096.f,z=number(L,3)/4096.f;
    const float inPlane=levelX*x+levelY*y;
    const float shift=inPlane/(1+levelZ)+z;
    hq_motion_3d(pool,x-levelX*shift,y-levelY*shift,inPlane+levelZ*z);
    return 0;
}
static int noise(lua_State *L){hq_noise(pool,number(L,1));return 0;}
static unsigned microphonePeak(lua_State *L){
    size_t bytes=0;
    const auto *raw=reinterpret_cast<const uint8_t*>(host.lua.checklstring(L,1,&bytes));
    unsigned peak=0;
    for(size_t i=0;i+3<bytes;i+=4){
        const int sample=static_cast<int16_t>(raw[i+2]|(unsigned(raw[i+3])<<8));
        const unsigned amplitude=sample<0?-sample:sample;
        if(amplitude>peak)peak=amplitude;
    }
    return peak;
}
static int noisePcm(lua_State *L){hq_noise(pool,microphonePeak(L));return 0;}
static int voicePeak(lua_State *L){
    size_t size=0;
    const auto *raw=reinterpret_cast<const uint8_t*>(host.lua.checklstring(L,1,&size));
    const unsigned count=size/4;
    if(!count || count>640)return result(L,0);
    int lo=32767,hi=-32768,sum=0,previous=0;
    uint32_t high=0,low=0,difference=0;
    for(unsigned i=0;i<count;++i){
        const int sample=static_cast<int16_t>(raw[4*i+2]|(unsigned(raw[4*i+3])<<8));
        if(sample<lo)lo=sample;
        if(sample>hi)hi=sample;
        sum+=sample;
        const auto energy=static_cast<uint32_t>(sample*sample);
        high+=energy>>8;low+=energy&255;
        if(i){
            const int delta=(sample-previous)/2;
            difference+=static_cast<uint32_t>(delta*delta)>>8;
        }
        previous=sample;
    }
    const int mean=sum/static_cast<int>(count);
    const unsigned peak=(hi-mean>mean-lo)?hi-mean:mean-lo;
    const unsigned power=(high/count)*256+((high%count)*256+low)/count;
    const unsigned offset=static_cast<unsigned>(mean*mean);
    const unsigned variance=power>offset?power-offset:0;
    // Broad, sharp impacts put more energy in adjacent-sample differences than speech.
    const unsigned edgePower=(difference/count)*256+((difference%count)*256)/count;
    const bool impact=peak*peak/8>=variance && edgePower>=(variance+15)/16;
    host.lua.pushinteger(L,peak);
    host.lua.pushinteger(L,impact?peak:0);
    return 2;
}
static int noiseImpulse(lua_State *L){hq_noise_impulse(pool,number(L,1),number(L,2));return 0;}
// Lua uses these enable bits to avoid polling peripherals that are switched off.
static int controls(lua_State *L){
    unsigned enabled=(~pool->sensorDisabled)&HQ_SENSOR_MASK;
    return result(L,enabled|(pool->settings.volume?4:0));
}
static int utcClock(lua_State *L){hq_set_clock(pool,number(L,1),0);pool->utcOnly=true;return 0;}
static int clockSync(lua_State *L){hq_set_clock(pool,number(L,1),number(L,2));return 0;}
static int subtitleChunk(const uint8_t *f,size_t n){
    if(n<9 || n>16 || f[0]!=0xaa || f[2]!=n-4 || f[n-1]!=hq_crc8(f,n-1))return 0;
    const unsigned session=f[3]|(unsigned(f[4])<<8),total=f[5],offset=f[6],count=n-8;
    if(!session || !total || total>sizeof subtitle.bytes || offset+count>total)return 0;
    if(pool->now-subtitle.updated>30000u)subtitle={};
    if(subtitle.session!=session){
        if(offset)return 0;
        subtitle={};subtitle.session=session;subtitle.total=total;
    }
    if(total!=subtitle.total || offset>subtitle.received)return 0;
    if(offset<subtitle.received){
        if(offset+count>subtitle.received)return 0;
        for(unsigned i=0;i<count;++i)if(uint8_t(subtitle.bytes[offset+i])!=f[7+i])return 0;
        return 1;
    }
    for(unsigned i=0;i<count;++i)subtitle.bytes[offset+i]=f[7+i];
    if(offset+count==total && !hq_shell(pool,subtitle.bytes,total)){subtitle={};return 0;}
    subtitle.received+=count;subtitle.updated=pool->now;
    if(subtitle.received==total)hq::popupLine(pool->speech,1024);
    return 1;
}
static int applyCommand(const uint8_t *frame,size_t n,int format){
    if(n>=2 && frame[1]==0x13)return format>=18 && subtitleChunk(frame,n);
    if(n>=2 && format<14 && (frame[1]==0x0b || frame[1]==0x0c))return 0;
    if(format>=14){
        // Installed masks are regional. New consoles must supply a region
        // even when the requested install happens to be on the viewed map.
        if(n==6 && frame[1]==8 && frame[4]!=HQ_SHOP_BUY)return 0;
        if(n==7 && frame[1]==10 && frame[3]==HQ_MARKET_PROP && frame[5]!=HQ_SHOP_BUY)return 0;
    }
    if(format<8 && n>=2 && frame[1]==0x0a)return 0;
    if(format<6 && n>=2){
        if(frame[1]==9 || (frame[1]==8 && n==6 && (format==1 || frame[3]>=(format==4?6:7))))return 0;
        if(frame[1]==4 && n==10 && frame[0]==0xaa && frame[2]==6 &&
           hq_crc8(frame,9)==frame[9]){
            // Old phones can only see the first nine permanent research nodes.
            if((frame[4]&~1u) || frame[5] || frame[6])return 0;
            uint8_t updated[10];for(unsigned i=0;i<10;i++)updated[i]=frame[i];
            updated[4]|=(pool->tech>>8)&0xfe;
            updated[9]=hq_crc8(updated,9);
            return hq_command(pool,updated,sizeof updated);
        }
    }
    int ok=hq_command(pool,frame,n);
    if(ok && (frame[1]==0x11 || frame[1]==0x12))subtitle={};
    return ok;
}
static int command(lua_State *L){size_t n;auto s=host.lua.checklstring(L,1,&n);
    int ok=applyCommand((const uint8_t*)s,n,number(L,2));
    if(ok && s[1]==0x11)hq::popupLine(pool->speech,1024);
    return result(L,ok);}
static int restore(lua_State *L){size_t n;auto s=host.lua.checklstring(L,1,&n);return result(L,hq_restore(pool,s,n));}
static int discardStagedSave(lua_State *){
    if(stagedSave){host.heap.free(stagedSave);stagedSave=nullptr;}
    return 0;
}
static int stageSave(lua_State *L){
    size_t size=0;const auto *source=host.lua.checklstring(L,1,&size);
    discardStagedSave(L);
    if(size>hq::tankSaveBytes)return 0;
    auto *memory=host.heap.malloc(hq_engine_bytes(),MODULE_HEAP_PSRAM|MODULE_HEAP_8BIT);
    if(!memory)return 0;
    stagedSave=hq_init(memory,hq_engine_bytes(),host.time.micros());
    if(!stagedSave){host.heap.free(memory);return 0;}
    if(pool->tank.enabled)hq::enableTank(*stagedSave);
    if(size && !hq_restore(stagedSave,source,size)){discardStagedSave(L);return 0;}
    // An imported backup starts a new timeline rather than replaying its offline interval.
    stagedSave->tank.offlineAt=0;
    hq::tankCheckpoint(*stagedSave,hq::utc(*pool));
    const auto bytes=hq_save(stagedSave,scratch.save,sizeof scratch.save);
    if(!bytes){discardStagedSave(L);return 0;}
    return binary(L,scratch.save,bytes);
}
static int canNameStaged(lua_State *L){
    return result(L,stagedSave && hq::tankCanName(*stagedSave,host.lua.checkinteger(L,1)));
}
static int commitStagedSave(lua_State *L){
    if(!stagedSave)return result(L,0);
    const auto clock=hq::utc(*pool);
    const auto zone=pool->zone;
    const bool synced=pool->synced,utcOnly=pool->utcOnly;
    *pool=*stagedSave;
    discardStagedSave(L);
    pool->utcBase=clock;pool->zone=zone;pool->synced=synced;pool->utcOnly=utcOnly;
    consumedSound=0;subtitle={};
    hq_tick(pool,host.time.millis());
    return result(L,1);
}
static int save(lua_State *L){size_t n=hq_save(pool,scratch.save,sizeof scratch.save);
    return (n && n<=sizeof scratch.save)?binary(L,scratch.save,n):0;}
static int due(lua_State *L){return result(L,hq_save_due(pool));}
static int saved(lua_State *){hq_saved(pool);return 0;}
static int offlineCheckpoint(lua_State *L){hq::tankCheckpoint(*pool,number(L,1));return 0;}
static int offlineAward(lua_State *L){return result(L,hq::tankCollectOffline(*pool,number(L,1)));}
static int enableTank(lua_State *) {
    hq::enableTank(*pool);
    return 0;
}
static int achievements(lua_State *L){return result(L,pool->tank.achievementFlags);}
static int storyWake(lua_State *){
    hq::recordTankAchievement(*pool,hq::ConchWakeStory);
    return 0;
}
static int tankDetails(lua_State *L){uint8_t details[hq::tankStatusBytes];hq::tankStatus(*pool,details);return binary(L,details,sizeof details);}
static int benthicDetails(lua_State *L){
    uint8_t out[hq::benthicStatusBytes];
    hq::benthicStatus(*pool,out);
    return binary(L,out,sizeof out);
}
static int habitatProfiles(lua_State *L){
    uint8_t out[HQ_TANK_FISH*hq::habitatProfileSize];
    hq::tankHabitatProfiles(*pool,out);
    return binary(L,out,sizeof out);
}
static int enrichment(lua_State *L){
    uint8_t out[hq::tankEnvironmentBytes];
    hq::tankEnvironment(*pool,out);
    return binary(L,out,sizeof out);
}
static int tankProgression(lua_State *L){
    uint8_t out[hq::tankProgressBytes];hq::tankProgress(*pool,out);
    return binary(L,out,sizeof out);
}
static int playthings(lua_State *L){
    const uint8_t out[]={pool->tank.playOwned,pool->tank.playActive,pool->tank.ballDepth,
        hq::playthingPrices[0],hq::playthingPrices[1],hq::playthingPrices[2]};
    return binary(L,out,sizeof out);
}
static int canName(lua_State *L){return result(L,hq::tankCanName(*pool,host.lua.checkinteger(L,1)));}
static int validLabel(lua_State *L){
    size_t size=0;
    const char *text=host.lua.checklstring(L,1,&size),*end=text+size;
    if(size>36)return result(L,0);
    while(text<end){
        const auto cp=hq::utf8(text);
        if(cp<32 || (cp>=127 && cp<=159) || cp==0xfffd)return result(L,0);
    }
    return result(L,1);
}
static int tankCollection(lua_State *L){
    uint8_t page[hq::tankCollectionBytes];
    hq::tankCollection(*pool,number(L,1),number(L,2),number(L,3),number(L,4),page);
    return binary(L,page,sizeof page);
}
static int pcm(lua_State *L){auto sound=hq_sound(pool);if(!sound||sound==consumedSound)return 0;consumedSound=sound;
    auto *samples=scratch.pcm;int master=number(L,1);
    if(master<=0)return 0;
    auto n=hq_audio(sound&255,pool->settings.volume,samples,5800);
    for(size_t i=0;i<n;i++)samples[i]=samples[i]*(master>100?100:master)/100;
    return binary(L,samples,n*2);}
EXPORT int32_t module_luaopen_v1(void *,lua_State *L){
    host.lua.newtable(L);
    host.lua.pushcfunction(L,enableTank);host.lua.setfield(L,-2,"enableTank");
    host.lua.pushcfunction(L,tankDetails);host.lua.setfield(L,-2,"tank");
    host.lua.pushcfunction(L,benthicDetails);host.lua.setfield(L,-2,"benthic");
    host.lua.pushcfunction(L,habitatProfiles);host.lua.setfield(L,-2,"habitatProfiles");
    host.lua.pushcfunction(L,tankCollection);host.lua.setfield(L,-2,"collection");
    host.lua.pushcfunction(L,enrichment);host.lua.setfield(L,-2,"enrichment");
    host.lua.pushcfunction(L,tankProgression);host.lua.setfield(L,-2,"tankProgression");
    host.lua.pushcfunction(L,offlineCheckpoint);host.lua.setfield(L,-2,"offlineCheckpoint");
    host.lua.pushcfunction(L,offlineAward);host.lua.setfield(L,-2,"offlineAward");
    host.lua.pushcfunction(L,storyWake);host.lua.setfield(L,-2,"storyWake");
    host.lua.pushcfunction(L,playthings);host.lua.setfield(L,-2,"playthings");
    host.lua.pushcfunction(L,canName);host.lua.setfield(L,-2,"canName");
    host.lua.pushcfunction(L,validLabel);host.lua.setfield(L,-2,"validLabel");
    host.lua.pushcfunction(L,voicePeak);host.lua.setfield(L,-2,"voicePeak");
    host.lua.pushcfunction(L,noiseImpulse);host.lua.setfield(L,-2,"noiseImpulse");
    host.lua.pushcfunction(L,voiceBubble);host.lua.setfield(L,-2,"voiceBubble");
    host.lua.pushcfunction(L,voiceQuestion);host.lua.setfield(L,-2,"voiceQuestion");
    host.lua.pushcfunction(L,voiceView);host.lua.setfield(L,-2,"voiceView");
    host.lua.pushcfunction(L,voiceListening);host.lua.setfield(L,-2,"voiceListening");
    host.lua.pushcfunction(L,stageSave);host.lua.setfield(L,-2,"stageSave");
    host.lua.pushcfunction(L,commitStagedSave);host.lua.setfield(L,-2,"commitStagedSave");
    host.lua.pushcfunction(L,discardStagedSave);host.lua.setfield(L,-2,"discardStagedSave");
    host.lua.pushcfunction(L,canNameStaged);host.lua.setfield(L,-2,"canNameStaged");
    struct Binding{const char *name;module_lua_cfunction_t fn;};
    host.lua.pushcfunction(L,frameStats);host.lua.setfield(L,-2,"frameStats");
    host.lua.pushcfunction(L,touch);host.lua.setfield(L,-2,"touch");
    const Binding methods[]={{"tick",tick},{"frameCount",frameCount},{"popupFont",popupFont},{"exitDisplay",exitDisplay},{"millis",millis},{"sessionToken",sessionToken},{"statusAddress",statusAddress},{"statusPage",statusPage},{"night",night},{"status",status},{"achievements",achievements},{"identities",identities},{"care",care},{"extended",extended},{"zones",zones},{"visitors",visitors},{"eventSerial",eventSerial},{"event",event},{"motion",motion},{"motion3",motion3},{"level",level},{"noise",noise},{"noisePcm",noisePcm},{"controls",controls},{"clock",clockSync},{"utc",utcClock},{"command",command},{"clearSubtitle",clearSubtitle},{"restore",restore},{"save",save},{"due",due},{"saved",saved},{"pcm",pcm},{"wakeLoad",wakeLoad},{"wakeReset",wakeReset},{"wakeFeed",wakeFeed},{"voiceBegin",voiceBegin},{"voiceAppend",voiceAppend},{"voiceChunk",voiceChunk},{"voiceClear",voiceClear},{"voiceLevel",voiceLevel},{"voiceWave",voiceWave},{"voiceBase64",voiceBase64},{"voiceReply",voiceReply},{"voiceCaption",voiceCaption},{"say",say},{"voiceNotice",voiceNotice}};
    for(auto m:methods){host.lua.pushcfunction(L,m.fn);host.lua.setfield(L,-2,m.name);}return MODULE_OK;
}
