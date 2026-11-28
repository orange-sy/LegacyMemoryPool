#pragma once
#include <stddef.h>
#include <stdint.h>

namespace hq {
class WakeWord {
    enum : unsigned { fftSize=256, hop=160, bands=18, buckets=12, hidden=24, history=81, inputs=bands*buckets };
    struct Model {
        float threshold, scale1, scale2, biases[hidden], outBias;
        int8_t weights[hidden][inputs], outWeights[hidden];
        bool load(const uint8_t *data);
        bool matches(const float (&reduced)[buckets][bands]) const;
    };
    float samples[fftSize], hann[fftSize], real[fftSize], imag[fftSize];
    float twiddleR[fftSize/2],twiddleI[fftSize/2];
    float frames[history][bands];
    Model primary, confirmation;
    unsigned sampleAt, passed, frameAt, count;
    int16_t first;
    bool paired, odd, ready, confirm;
    void spectrum();
    bool classify(unsigned width) const;
public:
    bool load(const uint8_t *data,size_t bytes);
    void reset();
    bool loaded() const { return ready; }
    bool accept(int16_t pcm);
};
}
