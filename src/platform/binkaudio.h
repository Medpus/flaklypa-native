#pragma once

#include <stddef.h>
#include <stdint.h>

typedef struct BinkAudio BinkAudio;

BinkAudio *BINKAUDIO_Create(int rate, int channels);
void BINKAUDIO_Destroy(BinkAudio *audio);
void BINKAUDIO_Reset(BinkAudio *audio);

/* Unpacks one packet to signed 16-bit samples with the channels interleaved. Samples missing from a damaged packet are
   silent. */
void BINKAUDIO_Decode(BinkAudio *audio, const uint8_t *data, size_t size, int16_t *samples, int count);
