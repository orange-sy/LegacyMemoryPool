#include "voice_payload.h"

namespace hq {
namespace {
unsigned read16(const uint8_t *p){return static_cast<unsigned>(p[0])|(static_cast<unsigned>(p[1])<<8);}
uint32_t read32(const uint8_t *p){return read16(p)|(static_cast<uint32_t>(read16(p+2))<<16);}
void write16(uint8_t *p,unsigned n){p[0]=n;p[1]=n>>8;}
void write32(uint8_t *p,uint32_t n){write16(p,n);write16(p+2,n>>16);}
bool id(const uint8_t *p,const char *key){
    return p[0]==key[0] && p[1]==key[1] && p[2]==key[2] && p[3]==key[3];
}
unsigned value(char c){
    if(c>='A' && c<='Z')return c-'A';
    if(c>='a' && c<='z')return c-'a'+26;
    if(c>='0' && c<='9')return c-'0'+52;
    if(c=='+')return 62;
    if(c=='/')return 63;
    return 64;
}
}

void waveHeader(uint8_t *dest,unsigned bytes){
    constexpr uint8_t layout[]={
        'R','I','F','F',0,0,0,0,'W','A','V','E','f','m','t',' ',16,0,0,0,1,0,1,0,
        0,0,0,0,0,0,0,0,2,0,16,0,'d','a','t','a',0,0,0,0,
    };
    for(unsigned i=0;i<waveHeaderBytes;++i)dest[i]=layout[i];
    write32(dest+4,bytes+36);
    write32(dest+24,voiceRate);
    write32(dest+28,2*voiceRate);
    write32(dest+40,bytes);
}

void encodeBase64(const uint8_t *data,size_t size,char *dest){
    constexpr char chars[]="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    for(size_t i=0;i<size;i+=3){
        const unsigned a=data[i],b=i+1<size?data[i+1]:0,c=i+2<size?data[i+2]:0;
        *dest++=chars[a>>2];*dest++=chars[(a&3)*16+(b>>4)];
        *dest++=i+1<size?chars[(b&15)*4+(c>>6)]:'=';
        *dest++=i+2<size?chars[c&63]:'=';
    }
}
size_t decodeBase64(const char *data,size_t size,uint8_t *dest){
    if(size%4)return 0;
    size_t out=0;
    for(size_t i=0;i<size;i+=4){
        const unsigned a=value(data[i]),b=value(data[i+1]),c=value(data[i+2]),d=value(data[i+3]);
        if(a>=64 || b>=64)return 0;
        dest[out++]=(a<<2)|(b>>4);
        if(c>=64 || d>=64){
            if(i+4!=size || data[i+3]!='=')return 0;
            if(c>=64)return data[i+2]=='=' && !(b&15)?out:0;
            if(c&3)return 0;
            dest[out++]=(b<<4)|(c>>2);
            return out;
        }
        dest[out++]=(b<<4)|(c>>2);
        dest[out++]=(c<<6)|d;
    }
    return out;
}

VoiceWave parseVoiceWave(const uint8_t *data,size_t size){
    if(size<waveHeaderBytes || !id(data,"RIFF") || !id(data+8,"WAVE"))return {};
    const uint32_t riffLength=read32(data+4);
    // Some model responses retain the unknown-length header of the original stream.
    const bool streaming=riffLength==UINT32_MAX;
    if(!streaming && riffLength!=size-8)return {};
    VoiceWave wave;
    for(size_t offset=12;offset+8<=size;){
        const auto *chunk=data+offset;
        const bool audio=id(chunk,"data");
        const uint32_t declared=read32(chunk+4);
        const size_t length=streaming && audio && declared==UINT32_MAX?size-offset-8:declared;
        const auto *body=chunk+8;
        if(length>size-offset-8)return {};
        if(id(chunk,"fmt ")){
            if(length<16 || read16(body)!=1 || read16(body+2)!=1 || read16(body+14)!=16)return {};
            wave.rate=read32(body+4);
        }else if(audio){
            if(!length || length%2)return {};
            wave.frames=body;wave.count=length/2;
        }
        offset+=8+length+(length&1);
    }
    if(wave.rate<8000 || wave.rate>48000 || !wave.frames || wave.count>20*wave.rate)return {};
    return wave;
}

void renderVoicePcm(const VoiceWave &wave,unsigned master,uint8_t *dest,unsigned count){
    unsigned index=0,part=0;
    for(unsigned i=0;i<count;++i){
        const int a=static_cast<int16_t>(read16(wave.frames+index*2));
        const int b=index+1<wave.count?static_cast<int16_t>(read16(wave.frames+(index+1)*2)):a;
        const int interpolated=a+(b-a)*static_cast<int>(part)/static_cast<int>(voiceRate);
        write16(dest+2*i,interpolated*static_cast<int>(master)/100);
        part+=wave.rate;
        index+=part/voiceRate;
        part%=voiceRate;
    }
}
}
