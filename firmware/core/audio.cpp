#include "audio.h"
#include "engine.h"
size_t hq_audio(unsigned cue, unsigned volume, int16_t *out, size_t capacity) {
    constexpr float turn = 6.28318530718f;
    if (!volume || volume > 2 || cue < HQ_FEED || cue > HQ_RECORD) return 0;
    const unsigned count = cue == HQ_FEED ? 2050 : cue == HQ_EVOLVE ? 4850 : 5800;
    if (!out) return count;
    const unsigned end = capacity < count ? capacity : count;
    float phase = 0.f, overtone = 0.f;
    for (unsigned i = 0; i < end; ++i) {
        const float t = static_cast<float>(i) / count;
        float frequency = 0.f;
        if (cue == HQ_FEED) frequency = 790.f - 490.f * t;
        if (cue == HQ_EVOLVE) frequency = t < .33f ? 440.f : t < .66f ? 554.f : 659.f;
        if (cue == HQ_PULSE) frequency = 587.f - 195.f * t;
        if (cue == HQ_RECORD) frequency = t < .32f ? 349.23f : t < .65f ? 523.25f : 440.f;
        phase += frequency * turn / 16000.f;
        overtone += frequency * 1.5f * turn / 16000.f;
        if (phase > turn) phase -= turn;
        if (overtone > turn) overtone -= turn;
        const float attack = hq::clamp(t * 36.f, 0.f, 1.f);
        const float tail = (1.f - t) * (1.f - t);
        const float tone = hq::wave(phase) + (cue == HQ_EVOLVE ? .4f * hq::wave(overtone) : 0.f);
        if(cue==HQ_RECORD){
            const unsigned beat=i%1934;
            const float envelope=hq::clamp(beat/90.f,0,1)*(1.f-beat/1934.f);
            out[i]=static_cast<int16_t>(tone*envelope*(volume==1?3700:6200));
            continue;
        }
        out[i] = static_cast<int16_t>(tone * attack * tail * (volume == 1 ? 9200 : 14800));
    }
    return end;
}
