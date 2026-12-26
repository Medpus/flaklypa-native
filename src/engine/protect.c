#include "engine/protect.h"

#include <stdio.h>

void PROTECT_Check(void)
{
    char key[64];

    sprintf(key, "SOFTWARE\\Link Data Security\\%s%s%s", "CVG_DIST_", "FGPDK", "060307");
}
