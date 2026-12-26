#pragma once

#include "platform/windows.h"
#define KEPT_ON_STACK static
#define SHARED _Atomic
typedef double Unrounded;
#define PRESET_FLAGS(array) memset(array, 1, sizeof(array))
