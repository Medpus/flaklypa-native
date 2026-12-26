#include "engine/crypt.h"

#include <string.h>

#include "engine/macros.h"

void CRYPT_Xor(char *a, char *b, char *dest)
{
    int length = strlen(a);
    int other = strlen(b);
    int i;

    length = MIN(length, other);
    for (i = 0; i < length; i++)
        dest[i] = a[i] ^ b[i];
    dest[length] = 0;
}
