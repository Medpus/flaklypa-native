#pragma once

#include <stddef.h>
#include <stdint.h>

/* The game writes all its text in Windows-1252, and SDL uses UTF-8. The results are cut to fit and always terminated.
 */
void TEXT_ToUtf8(const char *text, char *result, size_t size);
void TEXT_FromUtf8(const char *text, char *result, size_t size);

uint32_t TEXT_ToUnicode(uint8_t letter);
