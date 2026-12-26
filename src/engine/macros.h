#pragma once

#define LENGTH(array) (sizeof(array) / sizeof((array)[0]))
#define CLAMP(x, low, high) ((x) < (low) ? (low) : (high) < (x) ? (high) : (x))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define ROUND(x) ((int)(0.0 < (x) ? (x) + 0.5 : (x) - 0.5))
#define ROUNDF(x) ((int)(0.0f < (x) ? (x) + 0.5f : (x) - 0.5f))
/* The original divides by a constant by multiplying with its rounded inverse */
#define INVERSE(x) ((float)(1.0f / (x)))
