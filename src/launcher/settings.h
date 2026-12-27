#pragma once

typedef struct {
    int fixes;
} LauncherSettings;

void SETTINGS_Load(const char *path, LauncherSettings *settings);
int SETTINGS_Save(const char *path, const LauncherSettings *settings);
