#include <stddef.h>
#include <stdint.h>
extern "C" void *memset(void *buf,int value,size_t len){auto *to=(volatile unsigned char*)buf;for(size_t i=0;i<len;i++)to[i]=value;return buf;}
extern "C" void *memcpy(void *buf,const void *src,size_t len){auto *to=(volatile unsigned char*)buf;auto *from=(const unsigned char*)src;for(size_t i=0;i<len;i++)to[i]=from[i];return buf;}
extern "C" void *memmove(void *buf,const void *src,size_t len) {
    auto *to=static_cast<volatile unsigned char *>(buf);
    const auto *from=static_cast<const unsigned char *>(src);
    if(reinterpret_cast<uintptr_t>(to)<reinterpret_cast<uintptr_t>(from)){
        for(size_t i=0;i<len;++i)to[i]=from[i];
    }else{
        for(size_t i=len;i>0;--i)to[i-1]=from[i-1];
    }
    return buf;
}
extern "C" int abs(int value){return value<0?-value:value;}
extern "C" long labs(long value){return value<0?-value:value;}

