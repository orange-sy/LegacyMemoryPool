#include "wake_word.h"
#include "engine.h"

namespace hq {
namespace {
constexpr float tau=6.28318530718f;
constexpr unsigned edges[]={3,5,7,9,11,14,17,20,24,28,33,39,46,54,63,74,86,99,113,127};
constexpr unsigned widths[]={29,35,42,50,59,69,81};

float readFloat(const uint8_t *p){
    union { uint32_t word; float value; } v{};
    for(unsigned i=0;i<4;++i)v.word|=uint32_t(p[i])<<(8*i);
    return v.value;
}
// Range reduction for the filter-bank log. Eight odd terms of the logarithm
// series keep the PC and device features within float rounding.
float logTwo(float x){
    union { float value; uint32_t word; } v{x};
    const int exponent=int((v.word>>23)&255)-127;
    v.word=(v.word&0x7fffff)|0x3f800000;
    const float z=(v.value-1)/(v.value+1),zz=z*z;
    const float tail=1+zz*(1.f/3+zz*(1.f/5+zz*(1.f/7+zz*(1.f/9+zz*(1.f/11+zz*(1.f/13+zz/15))))));
    return exponent+2.8853900818f*z*tail;
}
}

bool WakeWord::Model::load(const uint8_t *data){
    constexpr size_t header=16+sizeof(float)*(hidden+1);
    if(data[0]!='K' || data[1]!='W' || data[2]!='S' || data[3]!='1')return false;
    threshold=readFloat(data+4);
    scale1=readFloat(data+8);
    scale2=readFloat(data+12);
    if(!(threshold>=0 && threshold<64 && scale1>0 && scale1<1 && scale2>0 && scale2<1))return false;
    for(unsigned i=0;i<hidden;++i){
        biases[i]=readFloat(data+16+4*i);
        if(!(biases[i]>-64 && biases[i]<64))return false;
    }
    outBias=readFloat(data+16+4*hidden);
    if(!(outBias>-64 && outBias<64))return false;
    data+=header;
    for(auto &row:weights)for(auto &value:row)value=static_cast<int8_t>(*data++);
    for(auto &value:outWeights)value=static_cast<int8_t>(*data++);
    return true;
}

bool WakeWord::load(const uint8_t *data,size_t size){
    ready=false;
    constexpr size_t modelSize=16+sizeof(float)*(hidden+1)+hidden*(inputs+1);
    if(!data || (size!=modelSize && size!=2*modelSize))return false;
    confirm=size==2*modelSize;
    if(!primary.load(data) || (confirm && !confirmation.load(data+modelSize)))return false;
    for(unsigned i=0;i<fftSize;++i){
        hann[i]=.5f-.5f*wave(tau*i/(fftSize-1)+tau*.25f);
        if(i<fftSize/2){
            twiddleR[i]=wave(tau*i/fftSize+tau*.25f);
            twiddleI[i]=-wave(tau*i/fftSize);
        }
    }
    ready=true;
    reset();
    return true;
}

void WakeWord::reset(){
    for(float &sample:samples)sample=0;
    sampleAt=passed=frameAt=count=0;
    paired=odd=false;
}

void WakeWord::spectrum(){
    for(unsigned i=0,j=0;i<fftSize;++i){
        real[j]=samples[(sampleAt+i)%fftSize]*hann[i];
        imag[j]=0;
        unsigned bit=fftSize/2;
        while(bit && (j&bit)){j^=bit;bit>>=1;}
        j^=bit;
    }
    for(unsigned length=2;length<=fftSize;length*=2){
        const unsigned stride=fftSize/length,half=length/2;
        for(unsigned start=0;start<fftSize;start+=length){
            for(unsigned j=0,k=0;j<half;++j,k+=stride){
                const unsigned lo=start+j,hi=lo+half;
                const float r=real[hi]*twiddleR[k]-imag[hi]*twiddleI[k];
                const float q=real[hi]*twiddleI[k]+imag[hi]*twiddleR[k];
                real[hi]=real[lo]-r;imag[hi]=imag[lo]-q;
                real[lo]+=r;imag[lo]+=q;
            }
        }
    }
    for(unsigned i=0;i<=fftSize/2;++i)real[i]=real[i]*real[i]+imag[i]*imag[i];
    auto &out=frames[frameAt];
    float largest=0;
    for(unsigned band=0;band<bands;++band){
        const unsigned from=edges[band],middle=edges[band+1],to=edges[band+2];
        float rising=0,falling=0;
        for(unsigned j=from+1;j<middle;++j)rising+=real[j]*(j-from);
        for(unsigned j=middle+1;j<to;++j)falling+=real[j]*(to-j);
        out[band]=.0001f+real[middle]+rising/(middle-from)+falling/(to-middle);
        if(out[band]>largest)largest=out[band];
    }
    const float peak=logTwo(largest);
    for(auto &v:out)v=clamp((logTwo(v)-peak)/8,-2,0);
    frameAt=(frameAt+1)%history;
    if(count<history)++count;
}

bool WakeWord::classify(unsigned width) const{
    const unsigned start=(frameAt+history-width)%history;
    float reduced[buckets][bands]={},spread=0;
    for(unsigned bucket=0;bucket<buckets;++bucket){
        const unsigned lo=bucket*width/buckets,hi=(bucket+1)*width/buckets;
        auto &dest=reduced[bucket];
        for(unsigned i=lo;i<hi;++i){
            const auto &source=frames[(start+i)%history];
            for(unsigned band=0;band<bands;++band)dest[band]+=source[band];
        }
        for(auto &value:dest)value/=hi-lo;
    }
    for(unsigned band=0;band<bands;++band){
        float low=0,high=-2;
        for(const auto &row:reduced){
            if(row[band]<low)low=row[band];
            if(row[band]>high)high=row[band];
        }
        spread+=high-low;
    }
    if(spread<=.11f*bands)return false;
    // Confirm likely matches on the same window without repeating feature extraction.
    return primary.matches(reduced) && (!confirm || confirmation.matches(reduced));
}

bool WakeWord::Model::matches(const float (&reduced)[buckets][bands]) const{
    float logit=outBias;
    for(unsigned unit=0;unit<hidden;++unit){
        float score=0;
        unsigned at=0;
        for(const auto &row:reduced)
            for(float value:row)score+=value*weights[unit][at++];
        score=score*scale1+biases[unit];
        if(score>0)logit+=score*outWeights[unit]*scale2;
    }
    return logit>=threshold;
}

bool WakeWord::accept(int16_t pcm){
    if(!ready)return false;
    paired=!paired;
    if(paired){first=pcm;return false;}
    samples[sampleAt]=(int(first)+pcm)/65536.f;
    sampleAt=(sampleAt+1)%fftSize;
    if(++passed<hop)return false;
    passed=0;spectrum();odd=!odd;
    if(!odd)return false;
    for(unsigned width:widths)if(count>=width && classify(width))return true;
    return false;
}
}
