/* $XFree86$ */
/*
 * Copyright 2001,2002 Red Hat Inc., Durham, North Carolina.
 *
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation on the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the
 * next paragraph) shall be included in all copies or substantial
 * portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NON-INFRINGEMENT.  IN NO EVENT SHALL RED HAT AND/OR THEIR SUPPLIERS
 * BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
 * ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */

/*
 * Authors:
 *   Kevin E. Martin <kem@redhat.com>
 *
 */

#include "windowstr.h"

typedef struct _dmxWinPriv {
    Window   window;
} dmxWinPrivRec, *dmxWinPrivPtr;


Bool dmxInitWindow(ScreenPtr pScreen);

Bool dmxCreateWindow(WindowPtr pWindow);
Bool dmxDestroyWindow(WindowPtr pWindow);
Bool dmxPositionWindow(WindowPtr pWindow, int x, int y);
Bool dmxChangeWindowAttributes(WindowPtr pWindow, unsigned long mask);
Bool dmxRealizeWindow(WindowPtr pWindow);
Bool dmxUnrealizeWindow(WindowPtr pWindow);
void dmxRestackWindow(WindowPtr pWindow, WindowPtr pOldNextSib);
/* ValidateTree ??? */
/* PostValidateTree ??? */
void dmxWindowExposures(WindowPtr pWindow, RegionPtr prgn,
			RegionPtr other_exposed);
void dmxPaintWindowBackground(WindowPtr pWindow, RegionPtr pRegion, int what);
void dmxPaintWindowBorder(WindowPtr pWindow, RegionPtr pRegion, int what);
void dmxCopyWindow(WindowPtr pWindow, DDXPointRec ptOldOrg, RegionPtr prgnSrc);
/* ClearToBackground ??? */
/* ClipNotify ??? */

void dmxResizeWindow(WindowPtr pWindow, int x, int y,
		     unsigned int w, unsigned int h, WindowPtr pSib);
void dmxReparentWindow(WindowPtr pWindow, WindowPtr pPriorParent);



extern int dmxWinPrivateIndex;


#define DMX_WINDOW_FUNC_PROLOGUE(_pGC)					\
do {									\
    dmxGCPrivPtr pGCPriv =						\
	(dmxGCPrivPtr)(_pGC)->devPrivates[dmxGCPrivateIndex].ptr;	\
    DMX_UNWRAP(funcs, pGCPriv, (_pGC));					\
    if (pGCPriv->ops)							\
	DMX_UNWRAP(ops, pGCPriv, (_pGC));				\
} while (0)

#define DMX_WINDOW_FUNC_EPILOGUE(_pGC)					\
do {									\
    dmxGCPrivPtr pGCPriv =						\
	(dmxGCPrivPtr)(_pGC)->devPrivates[dmxGCPrivateIndex].ptr;	\
    DMX_WRAP(funcs, &dmxGCFuncs, pGCPriv, (_pGC));			\
    if (pGCPriv->ops)							\
	DMX_WRAP(ops, &dmxGCOps, pGCPriv, (_pGC));			\
} while (0)
