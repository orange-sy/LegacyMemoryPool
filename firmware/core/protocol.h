#pragma once
#include "aquarium.h"
#ifdef __cplusplus
extern "C" {
#endif
// AA, command, payload length, payload, CRC-8/ATM across the preceding bytes.
uint8_t hq_crc8(const uint8_t *data, size_t bytes);
int hq_command(HqEngine *, const uint8_t *frame, size_t bytes);
#ifdef __cplusplus
}
#endif
