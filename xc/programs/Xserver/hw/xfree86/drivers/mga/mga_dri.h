/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/mga/mga_dri.h,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#ifndef _MGA_DRI_
#define _MGA_DRI_

#include <xf86drm.h>
#include "mga_drm_public.h"

typedef struct _mga_dri_server_private {
   int reserved_map_agpstart;
   int reserved_map_idx;
   int buffer_map_idx;
   int sarea_priv_offset;
   int primary_size;
   int warp_mc_size;
   int type;
   int sgram;
   unsigned long agpMode;
   unsigned long agpHandle;
   drmHandle agp_private;
   drmSize agpSizep;
   drmAddress agpBase;
   int irq;
   drmHandle regs;
   drmSize regsSize;
   drmAddress regsMap;
   mgaWarpIndex WarpIndex[MGA_MAX_WARP_PIPES];
   drmBufMapPtr drmBufs;
   CARD8 *agp_map;
} MGADRIServerPrivate, *MGADRIServerPrivatePtr;

typedef struct {
  int deviceID;
  int width;
  int height;
  int mem;
  int cpp;
  int stride;
  int fbOffset;
  int backOffset;
  int depthOffset;
  int textureOffset;
  int textureSize;
  drmHandle agp;
  drmSize agpSize;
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

   /* Keep the 2D context seperate from the active 3D state. ??
    * Hide the 2d context altogether (the austin optimization)
    *
   CARD32 ServerState[MGA_X_SETUP_SIZE];
    */

   /* Outstanding 3D state will be pushed into primary DMA by the
    * kernel module whenever we fire a TT_VERTEX buffer. 
    */
   CARD32 ContextState[MGA_SETUP_SIZE];
   CARD32 Tex0State[MGA_TEX_SETUP_SIZE];
   CARD32 Tex1State[MGA_TEX_SETUP_SIZE];
   CARD32 WarpPipe;   

   CARD32 BufferState[MGA_SETUP_SIZE];

   CARD32 dirty;		/* bitmap */

   /* Pass upto 256 cliprects in a single ioctl.
    */
   int nbox;
   XF86DRIClipRectRec boxes[256];


} MGASAREAPriv;
#endif
