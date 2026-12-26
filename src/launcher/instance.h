#pragma once

/* Keeps two copies from using the same directory. SDL_GetError describes a failed lock. */
int INSTANCE_Lock(const char *directory);
