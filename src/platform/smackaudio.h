#pragma once

#include <stddef.h>
#include <stdint.h>

/* Unpacks one packet to signed 16-bit samples. Samples missing from a damaged packet are silent. */
void SMACKAUDIO_Decode(const uint8_t *data, size_t size, int16_t *samples, int count);
