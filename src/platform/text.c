#include "platform/text.h"

#include <SDL3/SDL.h>

#define FIRST_SPECIAL 0x80
#define UNKNOWN '?'

/* The letters that differ from Unicode, from 0x80 to 0x9f. */
static const uint16_t specials[] = {0x20ac, 0x81, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160,
    0x2039, 0x152, 0x8d, 0x17d, 0x8f, 0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122,
    0x161, 0x203a, 0x153, 0x9d, 0x17e, 0x178};

uint32_t TEXT_ToUnicode(uint8_t letter)
{
    int special = letter - FIRST_SPECIAL;

    return special >= 0 && special < (int)SDL_arraysize(specials) ? specials[special] : letter;
}

static char text_FromUnicode(uint32_t letter)
{
    int i;

    for (i = 0; i < (int)SDL_arraysize(specials); i++) {
        if (specials[i] == letter)
            return (char)(FIRST_SPECIAL + i);
    }
    return letter <= 0xff ? (char)letter : UNKNOWN;
}

void TEXT_ToUtf8(const char *text, char *result, size_t size)
{
    char *next = result;

    while (*text) {
        char letter[4];
        size_t length = SDL_UCS4ToUTF8(TEXT_ToUnicode((uint8_t)*text++), letter) - letter;

        if (next + length >= result + size)
            break;
        SDL_memcpy(next, letter, length);
        next += length;
    }
    *next = '\0';
}

void TEXT_FromUtf8(const char *text, char *result, size_t size)
{
    size_t length = 0;
    uint32_t letter;

    while (length + 1 < size && (letter = SDL_StepUTF8(&text, NULL)) != 0)
        result[length++] = text_FromUnicode(letter);
    result[length] = '\0';
}
