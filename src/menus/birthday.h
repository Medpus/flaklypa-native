#pragma once

#include <time.h>

#include "engine/scene.h"

extern Scene BIRTHDAY_scene;

int BIRTHDAY_IsBirthday(int month, int day, struct tm *date);
