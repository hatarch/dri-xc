/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_SCREEN_H__
#define __TDFX_SCREEN_H__

#ifdef GLX_DIRECT_RENDERING

#include "dri_mesaint.h"

typedef struct {
   drmHandle handle;
   drmSize size;
   drmAddress map;
} tdfxRegion, *tdfxRegionPtr;

typedef struct {
   tdfxRegion regs;

   int deviceID;
   int width;
   int height;
   int mem;
   int cpp;
   int stride;

   int fifoOffset;
   int fifoSize;

   int fbOffset;
   int backOffset;
   int depthOffset;
   int textureOffset;
   int textureSize;

   __DRIscreenPrivate *driScrnPriv;
} tdfxScreenPrivate;


extern GLboolean tdfxCreateScreen( __DRIscreenPrivate *driScrnPriv );
extern void tdfxDestroyScreen( __DRIscreenPrivate *driScrnPriv );

#endif
#endif
