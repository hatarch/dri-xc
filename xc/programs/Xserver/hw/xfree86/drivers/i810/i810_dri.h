/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/i810/i810_dri.h,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#ifndef _I810_DRI_
#define _I810_DRI_

#include <xf86drm.h>

typedef struct {
  drmHandle regs;
  drmSize regsSize;
  drmAddress regsMap;
  int deviceID;
  int width;
  int height;
  int mem;
  int cpp;
  int fbOffset;
  int fbStride;
  int backOffset;
  int backStride;
  int depthOffset;
  int depthStride;
  int textureOffset;
  int textureSize;
} I810DRIRec, *I810DRIPtr;

#endif
