/* $XFree86$ */

#include "misc.h"

#ifdef DPMSExtension
void DPMSSet(CARD16 level)
{
}

int DPMSGet(CARD16 *level)
{
    return -1;
}

Bool DPMSSupported(void)
{
    return FALSE;
}
#endif
