/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/i810/i810_dri.h,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#ifndef _I810_DRI_
#define _I810_DRI_

#include <xf86drm.h>

#define I810_MAX_DRAWABLES 256


typedef struct {
   drmHandle regs;
   drmSize regsSize;
   drmAddress regsMap;
   int deviceID;
   int width;
   int height;
   int mem;
   int cpp;
   int bitsPerPixel;
   int fbOffset;
   int fbStride;

   int backOffset;
   int depthOffset;

   int auxPitch;
   int auxPitchBits;

   int textureOffset;
   int textureSize;

   /* For non-dma direct rendering.
    */
   int ringOffset;
   int ringSize;

   drmHandle agp;
   unsigned long agpMode;
   unsigned long agpSize;
   unsigned long agpBase;
   unsigned long agpHandle;
   drmBufMapPtr drmBufs;
   int irq;

} I810DRIRec, *I810DRIPtr;




typedef struct {
   volatile int ctxOwner;
   volatile int texOwner;	/* trigger texture uploads if necessary */
   volatile int ringOwner;	/* either X server or no-one (kernel does an 
				 * inreg always?)  Is this secure if 
				 * clients can write to the sarea?
				 */
} I810SAREAPriv;


typedef struct {
  /* Nothing here yet */
  int dummy;
} I810ConfigPrivRec, *I810ConfigPrivPtr;

typedef struct {
  /* Nothing here yet */
  int dummy;
} I810DRIContextRec, *I810DRIContextPtr;


#endif
