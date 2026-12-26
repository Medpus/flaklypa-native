#pragma once

/* The settings the game reads from the registry. They only live as long as the program. */
void REGISTRY_SetNumber(const char *name, int value);
void REGISTRY_SetText(const char *name, const char *value);
