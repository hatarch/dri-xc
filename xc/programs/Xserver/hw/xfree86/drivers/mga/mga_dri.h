/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/mga/mga_dri.h,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#ifndef _MGA_DRI_
#define _MGA_DRI_

#include <xf86drm.h>

#define MGA_WARP_TGZ		0
#define MGA_WARP_TGZA		1
#define MGA_WARP_TGZAF		2
#define MGA_WARP_TGZF		3
#define MGA_WARP_TGZS		4
#define MGA_WARP_TGZSA		5
#define MGA_WARP_TGZSAF 	6
#define MGA_WARP_TGZSF		7
#define MGA_WARP_T2GZ		8
#define MGA_WARP_T2GZA		9
#define MGA_WARP_T2GZAF		10
#define MGA_WARP_T2GZF		11
#define MGA_WARP_T2GZS		12
#define MGA_WARP_T2GZSA		13
#define MGA_WARP_T2GZSAF	14
#define MGA_WARP_T2GZSF		15

#define MGA_MAX_WARP_PIPES	16

typedef struct _mga_warp_index {
   int installed;
   CARD32 phys_addr;
   int size;
} mgaWarpIndex;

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
  mgaWarpIndex WarpIndex[MGA_MAX_WARP_PIPES];
  CARD8 *AGP;
  unsigned int microcodeSize;
} MGADRIRec, *MGADRIPtr;

/* Not useful?
 */
#define MGASAREA_NEW_CONTEXT    0x1
#define MGASAREA_NEW_TEX0       0x2
#define MGASAREA_NEW_TEX1       0x4
#define MGASAREA_NEW_PIPE       0x8
#define MGASAREA_NEW_2D_CONTEXT 0x10 /* does it ever happen? */


typedef struct {
   int CtxOwner;
   int TexOwner;

#if NOT_DONE
   /* Keep the 2D context seperate from the active 3D state. ??
    *
   CARD32 ServerState[MGA_X_SETUP_SIZE];
    */

   /* 
    */
   CARD32 ContextState[MGA_SETUP_SIZE];
   CARD32 Tex0State[MGA_TEX_SETUP_SIZE];
   CARD32 Tex1State[MGA_TEX_SETUP_SIZE];
   CARD32 WarpPipe;   
   CARD32 NewState;

   /* Pass upto 256 cliprects in a single ioctl.
    */
   int nbox;
   XF86DRIClipRectRec boxes[256];
#endif


} MGASAREAPriv;
#endif
