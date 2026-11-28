#pragma once
#include <stddef.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif
// Render one cue as mono PCM16 at 16 kHz. A null buffer reports its length.
size_t hq_audio(unsigned cue, unsigned volume, int16_t *samples, size_t capacity);
#ifdef __cplusplus
}
#endif
