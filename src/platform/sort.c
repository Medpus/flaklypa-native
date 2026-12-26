#include "platform/crt.h"

#define SMALL_COUNT 8

typedef int (*Compare)(const void *, const void *);

static void sort_Swap(char *a, char *b, size_t size)
{
    size_t i;

    for (i = 0; i < size; i++) {
        char byte = a[i];

        a[i] = b[i];
        b[i] = byte;
    }
}

static void sort_SortSmall(char *first, char *end, size_t size, Compare compare)
{
    while (end > first) {
        char *largest = first;
        char *element;

        end -= size;
        for (element = first + size; element <= end; element += size) {
            if (compare(element, largest) > 0)
                largest = element;
        }
        sort_Swap(largest, end, size);
    }
}

void PLATFORM_Sort(void *elements, size_t count, size_t size, Compare compare)
{
    char *first = elements;
    char *end = first + count * size;
    char *low = first;
    char *high = end;

    if (count <= SMALL_COUNT) {
        sort_SortSmall(first, end, size, compare);
        return;
    }
    sort_Swap(first, first + count / 2 * size, size);
    for (;;) {
        do
            low += size;
        while (low < end && compare(low, first) <= 0);
        do
            high -= size;
        while (high > first && compare(high, first) >= 0);
        if (high < low)
            break;
        sort_Swap(low, high, size);
    }
    sort_Swap(first, high, size);
    PLATFORM_Sort(first, (high - first) / size, size, compare);
    PLATFORM_Sort(low, (end - low) / size, size, compare);
}
