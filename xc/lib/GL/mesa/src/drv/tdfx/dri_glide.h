/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __DRI_GLIDE_H__
#define __DRI_GLIDE_H__

#ifdef GLX_DIRECT_RENDERING

#include <glide.h>
#include "dri_mesaint.h"

/*
 * This is the private interface between Glide and the DRI.
 */
extern void grDRIOpen( char *pFB, char *pRegs, int deviceID,
		       int width, int height,
		       int mem, int cpp, int stride,
		       int fifoOffset, int fifoSize,
		       int fbOffset, int backOffset, int depthOffset,
		       int textureOffset, int textureSize,
		       volatile int *fifoPtr, volatile int *fifoRead );
extern void grDRIPosition( int x, int y, int w, int h,
			   int numClip, XF86DRIClipRectPtr pClip );
extern void grDRILostContext( void );
extern void grDRIImportFifo( int fifoPtr, int fifoRead );
extern void grDRIInvalidateAll( void );
extern void grDRIResetSAREA( void );
extern void grDRIBufferSwap( FxU32 swapInterval );
extern void grDRISwapClipRects( FxU32 swapInterval,
				int numClip,
				const XF86DRIClipRectPtr pClip );

#endif
#endif
