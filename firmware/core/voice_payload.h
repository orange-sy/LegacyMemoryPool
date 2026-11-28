#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hq {
constexpr unsigned voiceRate=16000;
constexpr unsigned waveHeaderBytes=44;
void waveHeader(uint8_t *header,unsigned bytes);
void encodeBase64(const uint8_t *data,size_t size,char *dest);
size_t decodeBase64(const char *data,size_t size,uint8_t *dest);
struct VoiceWave {
    const uint8_t *frames=nullptr;
    unsigned rate=0,count=0;
};
VoiceWave parseVoiceWave(const uint8_t *data,size_t size);
void renderVoicePcm(const VoiceWave &,unsigned master,uint8_t *dst,unsigned count);
}