/* $XFree86:  $ */

#ifndef _SAVAGE_DRIPRIV_H
#define _SAVAGE_DRIPRIV_H

#include "GL/glxint.h"
#include "xf86drm.h"
#include "savage_common.h"

#define SAVAGE_MAX_DRAWABLES 256

extern void GlxSetVisualConfigs(
    int nconfigs,
    __GLXvisualConfig *configs,
    void **configprivs );

typedef struct {
    /* Nothing here yet */
    int dummy;
} SAVAGEConfigPrivRec, *SAVAGEConfigPrivPtr;

typedef struct {
    /* Nothing here yet */
    int dummy;
} SAVAGEDRIContextRec, *SAVAGEDRIContextPtr;

#endif /* _SAVAGE_DRIPRIV_H */
