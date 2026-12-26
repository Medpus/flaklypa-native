#include "engine/random.h"

#include <stdlib.h>
#include <string.h>

static void random_Remove(int *array, int count, int index)
{
    int after = count - index - 1;

    if (after > 0)
        memmove(&array[index], &array[index + 1], after * sizeof(array[0]));
}

void RANDOM_Shuffle(int *dest, int *source, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        int left = count - i;
        int index = rand() % left;

        dest[i] = source[index];
        random_Remove(source, left, index);
    }
}
