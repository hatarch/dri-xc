/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/mga/mga_dri.h,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#ifndef _MGA_DRI_
#define _MGA_DRI_

#include <xf86drm.h>

typedef struct {
  drmHandle regs;
  drmSize regsSize;
  drmAddress regsMap;
  drmSize iloadSize;
  drmAddress iloadMap;
  drmHandle iload;
  int deviceID;
  int width;
  int height;
  int mem;
  int cpp;
  int stride;
  int priv1;
  int priv2;
  int fbOffset;
  int backOffset;
  int depthOffset;
  int textureOffset;
  int textureSize;
  drmHandle agp;
  unsigned long agpMode;
  unsigned long agpSize;
  unsigned long agpBase;
  unsigned long agpHandle;
  drmBufMapPtr drmBufs;
  int irq;
} MGADRIRec, *MGADRIPtr;

typedef struct {
   int CtxOwner;
   int TexOwner;
} MGASAREAPriv;
#endif
