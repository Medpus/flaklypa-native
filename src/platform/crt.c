#include "platform/crt.h"

#include "platform/thread.h"

#define RANDOM_FACTOR 214013
#define RANDOM_STEP 2531011
#define CASE_BIT 0x20

static _Thread_local uint32_t randomState = 1;

/* The computer players draw random numbers all the time while they think, so this is where they can be stopped. */
int PLATFORM_Random(void)
{
    THREAD_EndIfTerminated();
    randomState = randomState * RANDOM_FACTOR + RANDOM_STEP;
    return randomState >> 16 & RAND_MAX;
}

void PLATFORM_SeedRandom(unsigned int seed)
{
    randomState = seed;
}

/* The game asks Windows for the rules for Russian text, where the Norwegian letters count as letters too. These are the
   pairs of letters that are neither from A to Z nor from 0xc0. The last letter has only one form. */
static const char upperLetters[] = "\x80\x81\x8a\x8c\x8d\x8e\x8f\xa1\xa3\xa5\xa8\xaa\xaf\xb2\xbd\xb5";
static const char lowerLetters[] = "\x90\x83\x9a\x9c\x9d\x9e\x9f\xa2\xbc\xb4\xb8\xba\xbf\xb3\xbe\xb5";
static const char punctuation[] = "\x82\x84\x85\x86\x87\x89\x8b\x91\x92\x93\x94\x95\x96\x97\x9b\xa4\xa6\xa7\xa9\xab"
                                  "\xac\xad\xae\xb0\xb1\xb5\xb6\xb7\xbb";

/* The letter in the same place in the other list, or the letter itself when it is in neither. */
static int crt_ChangeCase(int letter, const char *from, const char *to)
{
    const char *found = letter >= 0x80 && letter < 0xc0 ? strchr(from, letter) : NULL;

    return found ? (unsigned char)to[found - from] : letter;
}

int PLATFORM_IsLetter(int letter)
{
    letter &= 0xff;
    return (letter >= 'A' && letter <= 'Z') || (letter >= 'a' && letter <= 'z') || letter >= 0xc0
        || (letter >= 0x80 && (strchr(upperLetters, letter) || strchr(lowerLetters, letter)));
}

int PLATFORM_IsPunctuation(int letter)
{
    letter &= 0xff;
    if (letter >= 0x80)
        return strchr(punctuation, letter) != NULL;
    return letter > ' ' && letter < 0x7f && !isalnum(letter);
}

int PLATFORM_ToLower(int letter)
{
    if ((letter >= 'A' && letter <= 'Z') || (letter >= 0xc0 && letter <= 0xdf))
        return letter | CASE_BIT;
    return crt_ChangeCase(letter, upperLetters, lowerLetters);
}

int PLATFORM_ToUpper(int letter)
{
    if ((letter >= 'a' && letter <= 'z') || (letter >= 0xe0 && letter <= 0xff))
        return letter & ~CASE_BIT;
    return crt_ChangeCase(letter, lowerLetters, upperLetters);
}

int PLATFORM_CompareNoCaseCount(const char *a, const char *b, size_t count)
{
    for (; count > 0; count--) {
        int first = PLATFORM_ToLower((unsigned char)*a++);
        int second = PLATFORM_ToLower((unsigned char)*b++);

        if (first != second)
            return first - second;
        if (!first)
            break;
    }
    return 0;
}

int PLATFORM_CompareNoCase(const char *a, const char *b)
{
    return PLATFORM_CompareNoCaseCount(a, b, SIZE_MAX);
}

/* The game sometimes copies a text onto itself. */
char *PLATFORM_CopyString(char *to, const char *from)
{
    return memmove(to, from, strlen(from) + 1);
}

char *PLATFORM_Lowercase(char *text)
{
    char *c;

    for (c = text; *c; c++)
        *c = (char)PLATFORM_ToLower((unsigned char)*c);
    return text;
}

char *PLATFORM_Uppercase(char *text)
{
    char *c;

    for (c = text; *c; c++)
        *c = (char)PLATFORM_ToUpper((unsigned char)*c);
    return text;
}

char *PLATFORM_IntToString(int value, char *text, int radix)
{
    sprintf(text, radix == 16 ? "%x" : "%d", value);
    return text;
}

int PLATFORM_FormatList(char *text, size_t size, const char *format, va_list arguments)
{
    int length = vsnprintf(text, size, format, arguments);

    return (size_t)length < size ? length : -1;
}

int PLATFORM_Format(char *text, size_t size, const char *format, ...)
{
    va_list arguments;
    int length;

    va_start(arguments, format);
    length = PLATFORM_FormatList(text, size, format, arguments);
    va_end(arguments);
    return length;
}
