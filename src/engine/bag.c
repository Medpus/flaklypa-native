#include "engine/bag.h"

#include "engine/event.h"

static int bag_CountRemaining(int mask, int count);
static int bag_FindRemaining(int mask, int index, int count);

int BAG_Draw(int *drawn, int *mask, int count)
{
    int item;

    if (*mask == (1 << count) - 1)
        *mask = 0;
    if (count <= *drawn) {
        int index = EVENT_Random(bag_CountRemaining(*mask, count));

        item = bag_FindRemaining(*mask, index, count);
    } else {
        item = *drawn;
    }
    *mask = *mask | (1 << item);
    ++*drawn;
    return item;
}

static int bag_CountRemaining(int mask, int count)
{
    int remaining = 0;
    int i;

    for (i = 0; i < count; i++) {
        if ((mask >> i & 1) != 1)
            remaining++;
    }
    return remaining;
}

static int bag_FindRemaining(int mask, int index, int count)
{
    int i;

    for (i = 0; i < count; i++) {
        if ((mask >> i & 1) != 1) {
            if (index <= 0)
                return i;
            index--;
        }
    }
    return mask;
}
