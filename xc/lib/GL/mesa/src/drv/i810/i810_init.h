/**************************************************************************

Copyright 1998-1999 Precision Insight, Inc., Cedar Park, Texas.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Keith Whitwell <keithw@precisioninsight.com>
 *   Daryll Strauss <daryll@precisioninsight.com> (Origninal tdfx driver).
 *
 * $PI: $
 */

#ifndef _I810_INIT_H_
#define _I810_INIT_H_

#ifdef GLX_DIRECT_RENDERING

#include <sys/time.h>
#include "dri_tmm.h"
#include "dri_mesaint.h"
#include "dri_mesa.h"
#include "types.h"
#include "xmesaP.h"

typedef struct {
  drmHandle handle;
  drmSize size;
  drmAddress map;
} i810Region, *i810RegionPtr;

typedef struct {
   i810Region regs;

   int deviceID;
   int width;
   int height;
   int mem;

   int cpp;			/* for front and back buffers */

   int fbFormat;

   int fbOffset;
   int fbStride;
   int backOffset;
   int backStride;

   int depthOffset;
   int depthStride;
   int depthCpp;

   int textureOffset;
   int textureSize;

   __DRIscreenPrivate *driScrnPriv;

} i810ScreenPrivate;

typedef struct {
  volatile int ctxOwner;
  volatile int texOwner;
} I810SAREAPriv;




#include "i810context.h"

extern GLboolean i810MapAllRegions(__DRIscreenPrivate *driScrnPriv);
extern void i810UnmapAllRegions(__DRIscreenPrivate *driScrnPriv);
extern GLboolean i810InitHW(XMesaContext c);

extern void i810XMesaUpdateState(XMesaContext c, int windowMoved);
extern void i810XMesaSetSAREA(XMesaContext c);

extern XMesaContext gCC;	
extern i810ContextPtr i810Ctx;

/* 
You can turn this on to find locking conflicts.
#define DEBUG_LOCKING 
*/

#ifdef DEBUG_LOCKING
extern char *prevLockFile;
extern int prevLockLine;
#define DEBUG_LOCK() \
  do { \
    prevLockFile=(__FILE__); \
    prevLockLine=(__LINE__); \
  } while (0)
#define DEBUG_RESET() \
  do { \
    prevLockFile=0; \
    prevLockLine=0; \
  } while (0)
#define DEBUG_CHECK_LOCK() \
  do { \
    if (prevLockFile) { \
      fprintf(stderr, "LOCK SET!\n\tPrevious %s:%d\n\tCurrent: %s:%d\n", \
	prevLockFile, prevLockLine, __FILE__, __LINE__); \
      exit(1); \
    } \
  } while (0)
#else
#define DEBUG_LOCK()
#define DEBUG_RESET()
#define DEBUG_CHECK_LOCK()    
#endif


#define DRM_LIGHT_LOCK_RETURN(fd,lock,context,__ret)                   \
	do {                                                           \
		DRM_CAS(lock,context,DRM_LOCK_HELD|context,__ret);     \
                if (__ret) drmGetLock(fd,context,0);                   \
        } while(0)

/* Lock the hardware using the global current context */
#define LOCK_HARDWARE()							\
  do {									\
    int stamp;								\
    char __ret=0;							\
    __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;	\
    __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;			\
    DEBUG_CHECK_LOCK();							\
    DRM_LIGHT_LOCK_RETURN(sPriv->fd, &sPriv->pSAREA->lock,		\
		   dPriv->driContextPriv->hHWContext, __ret);		\
    if (__ret) __ret=1;							\
    stamp=dPriv->lastStamp;						\
    XMESA_VALIDATE_DRAWABLE_INFO(gCC->display, sPriv, dPriv);		\
    if (*(dPriv->pStamp)!=stamp) __ret=2;				\
    if (__ret) i810XMesaUpdateState(gCC, __ret==2);			\
    DEBUG_LOCK();							\
  } while (0)

/* Unlock the hardware using the global current context */
#define UNLOCK_HARDWARE()						\
  do {									\
    __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;	\
    __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;			\
    i810XMesaSetSAREA(gCC);						\
    DRM_UNLOCK(sPriv->fd, &sPriv->pSAREA->lock,				\
	       dPriv->driContextPriv->hHWContext);			\
    DEBUG_RESET();							\
  } while (0)

#define BEGIN_BOARD_LOCK() LOCK_HARDWARE()
#define END_BOARD_LOCK() UNLOCK_HARDWARE()

extern void i810EmitScissorValues( GLcontext *ctx );

/*
  This pair of macros makes a loop over the drawing operations
  so it is not self contained and doesn't have the nice single 
  statement semantics of most macros
*/
#define BEGIN_CLIP_LOOP()	\
  do {				\
    __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv; \
    int _nc = dPriv->numClipRects; \
    /*  LOCK_HARDWARE(); */ \
    while (_nc--) { \
      if (i810Ctx->needClip) { \
        i810Ctx->clipMinX=dPriv->pClipRects[_nc].x1; \
        i810Ctx->clipMaxX=dPriv->pClipRects[_nc].x2; \
        i810Ctx->clipMinY=dPriv->pClipRects[_nc].y1; \
        i810Ctx->clipMaxY=dPriv->pClipRects[_nc].y2; \
        i810EmitScissorValues(i810Ctx->glCtx); \
      }

#define END_CLIP_LOOP() \
    } \
    /*  UNLOCK_HARDWARE(); */ \
  } while (0)

#endif
#endif
