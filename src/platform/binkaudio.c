#include "platform/binkaudio.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "platform/bits.h"

#define MAX_BLOCK 4096
#define MAX_BANDS 25
#define QUANTIZER_COUNT 96
#define QUANTIZER_STEP 0.15289164787221953823f
#define OVERLAP_PART 16
#define PI 3.14159265358979323846

typedef struct {
    float re;
    float im;
} Complex;

/* The sound is stored as the spectrum of overlapping blocks. Stereo is stored as one signal with twice the rate. */
struct BinkAudio {
    int blockSize;
    int overlap;
    int bandCount;
    int bandEnds[MAX_BANDS + 1];
    float quantizers[QUANTIZER_COUNT];
    float scale;
    int hasPrevious;
    float previous[MAX_BLOCK / OVERLAP_PART];
    float block[MAX_BLOCK];
    Complex work[MAX_BLOCK / 2];
    Complex twiddles[MAX_BLOCK / 2];
};

static const int bandFrequencies[MAX_BANDS] = {100, 200, 300, 400, 510, 630, 770, 920, 1080, 1270, 1480, 1720, 2000,
    2320, 2700, 3150, 3700, 4400, 5300, 6400, 7700, 9500, 12000, 15500, 24500};

static const int runLengths[16] = {2, 3, 4, 5, 6, 8, 9, 10, 11, 12, 13, 14, 15, 16, 32, 64};

BinkAudio *BINKAUDIO_Create(int rate, int channels)
{
    BinkAudio *audio = calloc(1, sizeof(*audio));
    int nyquist, i;

    if (!audio)
        return NULL;
    audio->blockSize = (rate < 22050 ? 512 : rate < 44100 ? 1024 : 2048) * channels;
    audio->overlap = audio->blockSize / OVERLAP_PART;
    audio->scale = 2.0f / (sqrtf((float)audio->blockSize) * 32768.0f);
    for (i = 0; i < QUANTIZER_COUNT; i++)
        audio->quantizers[i] = expf(i * QUANTIZER_STEP) * audio->scale;
    nyquist = (rate * channels + 1) / 2;
    audio->bandCount = 1;
    while (audio->bandCount < MAX_BANDS && bandFrequencies[audio->bandCount - 1] < nyquist)
        audio->bandCount++;
    audio->bandEnds[0] = 2;
    for (i = 1; i < audio->bandCount; i++)
        audio->bandEnds[i] = (bandFrequencies[i - 1] * audio->blockSize / nyquist) & ~1;
    audio->bandEnds[audio->bandCount] = audio->blockSize;
    for (i = 0; i < audio->blockSize / 2; i++) {
        audio->twiddles[i].re = (float)cos(2.0 * PI * i / audio->blockSize);
        audio->twiddles[i].im = (float)sin(2.0 * PI * i / audio->blockSize);
    }
    return audio;
}

void BINKAUDIO_Destroy(BinkAudio *audio)
{
    free(audio);
}

void BINKAUDIO_Reset(BinkAudio *audio)
{
    audio->hasPrevious = 0;
}

static float binkaudio_ReadFloat(BitReader *bits)
{
    int exponent = BITS_Read(bits, 5);
    float value = ldexpf((float)BITS_Read(bits, 23), exponent - 23);

    return BITS_Read(bits, 1) ? -value : value;
}

static void binkaudio_ReadSpectrum(BinkAudio *audio, BitReader *bits)
{
    float *spectrum = audio->block;
    float quantizers[MAX_BANDS + 1];
    float quantizer;
    int band = 0;
    int i;

    spectrum[0] = binkaudio_ReadFloat(bits) * audio->scale;
    spectrum[1] = binkaudio_ReadFloat(bits) * audio->scale;
    for (i = 0; i < audio->bandCount; i++) {
        int level = BITS_Read(bits, 8);

        quantizers[i] = audio->quantizers[level < QUANTIZER_COUNT ? level : QUANTIZER_COUNT - 1];
    }
    quantizers[audio->bandCount] = 0.0f;
    quantizer = quantizers[0];
    i = 2;
    while (i < audio->blockSize) {
        int end = i + (BITS_Read(bits, 1) ? runLengths[BITS_Read(bits, 4)] : 1) * 8;
        int width = BITS_Read(bits, 4);

        if (end > audio->blockSize)
            end = audio->blockSize;
        for (; i < end; i++) {
            int level = width ? BITS_Read(bits, width) : 0;

            while (band < audio->bandCount && audio->bandEnds[band] <= i)
                quantizer = quantizers[band++];
            spectrum[i] = level * quantizer;
            if (level && BITS_Read(bits, 1))
                spectrum[i] = -spectrum[i];
        }
    }
}

static void binkaudio_TransformComplex(Complex *values, int count, const Complex *twiddles, int stride)
{
    int i, j, half;

    for (i = 1, j = 0; i < count; i++) {
        int bit = count / 2;

        while (j & bit) {
            j ^= bit;
            bit /= 2;
        }
        j |= bit;
        if (i < j) {
            Complex swapped = values[i];

            values[i] = values[j];
            values[j] = swapped;
        }
    }
    for (half = 1; half < count; half *= 2) {
        int step = count / (half * 2) * stride;

        for (i = 0; i < count; i += half * 2) {
            for (j = 0; j < half; j++) {
                Complex turn = twiddles[j * step];
                Complex *a = &values[i + j];
                Complex *b = &values[i + j + half];
                float re = b->re * turn.re - b->im * turn.im;
                float im = b->re * turn.im + b->im * turn.re;

                b->re = a->re - re;
                b->im = a->im - im;
                a->re += re;
                a->im += im;
            }
        }
    }
}

/* Turns the spectrum into sound. Even and odd samples are the real and imaginary parts of a half-size transform. */
static void binkaudio_Transform(BinkAudio *audio)
{
    int half = audio->blockSize / 2;
    float *block = audio->block;
    Complex *work = audio->work;
    int i;

    work[0].re = 0.5f * (block[0] + block[1]);
    work[0].im = 0.5f * (block[0] - block[1]);
    for (i = 1; i < half; i++) {
        float re = block[i * 2];
        float im = -block[i * 2 + 1];
        float mirrorRe = block[(half - i) * 2];
        float mirrorIm = block[(half - i) * 2 + 1];
        Complex turn = audio->twiddles[i];
        float differenceRe = re - mirrorRe;
        float differenceIm = im - mirrorIm;

        work[i].re = 0.5f * (re + mirrorRe - (differenceRe * turn.im + differenceIm * turn.re));
        work[i].im = 0.5f * (im + mirrorIm + differenceRe * turn.re - differenceIm * turn.im);
    }
    binkaudio_TransformComplex(work, half, audio->twiddles, 2);
    for (i = 0; i < half; i++) {
        block[i * 2] = work[i].re;
        block[i * 2 + 1] = work[i].im;
    }
}

static void binkaudio_Overlap(BinkAudio *audio)
{
    int i;

    if (audio->hasPrevious) {
        for (i = 0; i < audio->overlap; i++)
            audio->block[i] = (audio->previous[i] * (audio->overlap - i) + audio->block[i] * i) / audio->overlap;
    }
    memcpy(audio->previous, &audio->block[audio->blockSize - audio->overlap], audio->overlap * sizeof(float));
    audio->hasPrevious = 1;
}

static int16_t binkaudio_Clip(float value)
{
    value *= 32768.0f;
    return (int16_t)(value < -32768.0f ? -32768.0f : value > 32767.0f ? 32767.0f : lrintf(value));
}

void BINKAUDIO_Decode(BinkAudio *audio, const uint8_t *data, size_t size, int16_t *samples, int count)
{
    BitReader bits;
    int written = 0;
    int i;

    memset(samples, 0, count * sizeof(*samples));
    BITS_Init(&bits, data, size);
    while (written < count && BITS_CountLeft(&bits)) {
        binkaudio_ReadSpectrum(audio, &bits);
        binkaudio_Transform(audio);
        binkaudio_Overlap(audio);
        for (i = 0; i < audio->blockSize - audio->overlap && written < count; i++)
            samples[written++] = binkaudio_Clip(audio->block[i]);
        BITS_Read(&bits, BITS_CountLeft(&bits) % 32);
    }
}
