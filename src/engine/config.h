#pragma once

int CONFIG_GetInt(char *name, int *value);
int CONFIG_GetString(char *name, char *value, int size);
int CONFIG_GetUserHex(char *key);
int CONFIG_SetUserString(char *key, char *value);
int CONFIG_DeleteUserKey(char *key);
