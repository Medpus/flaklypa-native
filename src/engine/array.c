#include "engine/array.h"

#include <string.h>

#include "engine/macros.h"

int ARRAY_Insert(void *array, int count, int size, int index, const void *item)
{
    int bytes = (count - index) * size;
    char *slot = (char *)array + index * size;

    memmove(slot + size, slot, bytes < 0 ? 0 : bytes);
    memcpy(slot, item, size);
    return count + 1;
}

int ARRAY_Remove(void *array, int count, int size, int index)
{
    char *slot = (char *)array + index * size;

    memmove(slot, slot + size, (count - index - 1) * size);
    return count - 1;
}

int ARRAY_Find(void *array, int count, int size, const void *item)
{
    int i;

    for (i = 0; i < count; i++) {
        if (!memcmp(array, item, size))
            return i;
        array = (char *)array + size;
    }
    return -1;
}

int ARRAY_Divide(int64_t dividend, int divisor)
{
    return (int)(dividend / divisor);
}
