#pragma once

#include "engine/types.h"

int ARRAY_Insert(void *array, int count, int size, int index, const void *item);
int ARRAY_Remove(void *array, int count, int size, int index);
int ARRAY_Find(void *array, int count, int size, const void *item);
int ARRAY_Divide(int64_t dividend, int divisor);
