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

#include "dmx.h"
#include "dmxgc.h"
#include "dmxgcops.h"

#include "gcstruct.h"
#include "pixmapstr.h"

static GCFuncs dmxGCFuncs = {
    dmxValidateGC,
    dmxChangeGC,
    dmxCopyGC,
    dmxDestroyGC,
    dmxChangeClip,
    dmxDestroyClip,
    dmxCopyClip,
};

static GCOps dmxGCOps = {
    dmxFillSpans,
    dmxSetSpans,
    dmxPutImage,
    dmxCopyArea,
    dmxCopyPlane,
    dmxPolyPoint,
    dmxPolylines,
    dmxPolySegment,
    dmxPolyRectangle,
    dmxPolyArc,
    dmxFillPolygon,
    dmxPolyFillRect,
    dmxPolyFillArc,
    dmxPolyText8,
    dmxPolyText16,
    dmxImageText8,
    dmxImageText16,
    dmxImageGlyphBlt,
    dmxPolyGlyphBlt,
    dmxPushPixels
};

Bool dmxInitGC(ScreenPtr pScreen)
{
    if (!AllocateGCPrivate(pScreen, dmxGCPrivateIndex, sizeof(dmxGCPrivRec)))
	return FALSE;

    return TRUE;
}

Bool dmxCreateGC(GCPtr pGC)
{
    ScreenPtr      pScreen = pGC->pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxGCPrivPtr   pGCPriv =
	(dmxGCPrivPtr)pGC->devPrivates[dmxGCPrivateIndex].ptr;
    Bool           ret;

    DMX_UNWRAP(CreateGC, dmxScreen, pScreen);
    if ((ret = pScreen->CreateGC(pGC))) {
	/* Save the old funcs */
	pGCPriv->funcs = pGC->funcs;
	pGCPriv->ops   = NULL;

	pGC->funcs = &dmxGCFuncs;

	/* Create GC(s) in the back-end servers */
	pGCPriv->gc = XCreateGC(dmxScreen->display, dmxScreen->window,
				0L, NULL);
    }
    DMX_WRAP(CreateGC, dmxCreateGC, dmxScreen, pScreen);

    return ret;
}

void dmxValidateGC(GCPtr pGC, unsigned long changes, DrawablePtr pDrawable)
{
    dmxGCPrivPtr pGCPriv =
	(dmxGCPrivPtr)pGC->devPrivates[dmxGCPrivateIndex].ptr;

    DMX_GC_FUNC_PROLOGUE(pGC);

    pGC->funcs->ValidateGC(pGC, changes, pDrawable);

    if (pDrawable->type == DRAWABLE_WINDOW) {
	/* Save the old ops, since we're about to change the ops in the
	 * epilogue.
	 */
	pGCPriv->ops = pGC->ops;
    } else {
	pGCPriv->ops = NULL;
    }

    DMX_GC_FUNC_EPILOGUE(pGC);
}

void dmxChangeGC(GCPtr pGC, unsigned long mask)
{
    ScreenPtr      pScreen = pGC->pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxGCPrivPtr   pGCPriv =
	(dmxGCPrivPtr)pGC->devPrivates[dmxGCPrivateIndex].ptr;
    XGCValues      v;

    DMX_GC_FUNC_PROLOGUE(pGC);
    pGC->funcs->ChangeGC(pGC, mask);

    /* XChangeGC -- update back-end server's gc */
    if (mask & GCFunction)          v.function = pGC->alu;
    if (mask & GCPlaneMask)         v.plane_mask = pGC->planemask;
    if (mask & GCForeground)        v.foreground = pGC->fgPixel;
    if (mask & GCBackground)        v.background = pGC->bgPixel;
    if (mask & GCLineWidth)         v.line_width = pGC->lineWidth;
    if (mask & GCLineStyle)         v.line_style = pGC->lineStyle;
    if (mask & GCCapStyle)          v.cap_style = pGC->capStyle;
    if (mask & GCJoinStyle)         v.join_style = pGC->joinStyle;
    if (mask & GCFillStyle)         v.fill_style = pGC->fillStyle;
    if (mask & GCFillRule)          v.fill_rule = pGC->fillRule;
#if 1
    if (mask & GCTile)              mask &= ~GCTile;
    if (mask & GCStipple)           mask &= ~GCStipple;
#else
    if (mask & GCTile)              v.tile = pGC-> /* KEM */
    if (mask & GCStipple)           v.stipple = pGC-> /* KEM */
#endif
    if (mask & GCTileStipXOrigin)   v.ts_x_origin = pGC->patOrg.x; 
    if (mask & GCTileStipYOrigin)   v.ts_y_origin = pGC->patOrg.y;
#if 1
    if (mask & GCFont)              mask &= ~GCFont;
#else
    if (mask & GCFont)              v.font = pGC-> /* KEM */
#endif
    if (mask & GCSubwindowMode)     v.subwindow_mode = pGC->subWindowMode;
    if (mask & GCGraphicsExposures) v.graphics_exposures = pGC->graphicsExposures;
    if (mask & GCClipXOrigin)       v.clip_x_origin = pGC->clipOrg.x;
    if (mask & GCClipYOrigin)       v.clip_y_origin = pGC->clipOrg.y;
    if (mask & GCClipMask)          mask &= ~GCClipMask; /* Handled in ChangeClip */
    if (mask & GCDashOffset)        v.dash_offset = pGC->dashOffset;
#if 1
    if (mask & GCDashList)          mask &= ~GCDashList;
#else
    if (mask & GCDashList)          v. = pGC-> /* KEM */
#endif
    if (mask & GCArcMode)           v.arc_mode = pGC->arcMode;

    if (mask) {
	XChangeGC(dmxScreen->display, pGCPriv->gc, mask, &v);
    }

    DMX_GC_FUNC_EPILOGUE(pGC);
}

void dmxCopyGC(GCPtr pGCSrc, unsigned long changes, GCPtr pGCDst)
{
    ScreenPtr      pScreen = pGCSrc->pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxGCPrivPtr   pGCSrcPriv =
	(dmxGCPrivPtr)pGCSrc->devPrivates[dmxGCPrivateIndex].ptr;
    dmxGCPrivPtr   pGCDstPriv =
	(dmxGCPrivPtr)pGCDst->devPrivates[dmxGCPrivateIndex].ptr;

    DMX_GC_FUNC_PROLOGUE(pGCDst);
    pGCDst->funcs->CopyGC(pGCSrc, changes, pGCDst);

    /* XCopyGC -- do the copy */
    XCopyGC(dmxScreen->display, pGCSrcPriv->gc, changes, pGCDstPriv->gc);

    DMX_GC_FUNC_EPILOGUE(pGCDst);
}

void dmxDestroyGC(GCPtr pGC)
{
    ScreenPtr      pScreen = pGC->pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxGCPrivPtr   pGCPriv =
	(dmxGCPrivPtr)pGC->devPrivates[dmxGCPrivateIndex].ptr;

    DMX_GC_FUNC_PROLOGUE(pGC);
    pGC->funcs->DestroyGC(pGC);

    /* XFreeGC -- free the gc */
    XFreeGC(dmxScreen->display, pGCPriv->gc);

    DMX_GC_FUNC_EPILOGUE(pGC);
}

void dmxChangeClip(GCPtr pGC, int type, pointer pvalue, int nrects)
{
    DMX_GC_FUNC_PROLOGUE(pGC);
    pGC->funcs->ChangeClip(pGC, type, pvalue, nrects);
    /* KEM: XSetClipMask and XSetClipRectangles */
    DMX_GC_FUNC_EPILOGUE(pGC);
}

void dmxDestroyClip(GCPtr pGC)
{
    DMX_GC_FUNC_PROLOGUE(pGC);
    pGC->funcs->DestroyClip(pGC);
    /* KEM: XSetClipMask */
    DMX_GC_FUNC_EPILOGUE(pGC);
}

void dmxCopyClip(GCPtr pGCDst, GCPtr pGCSrc)
{
    DMX_GC_FUNC_PROLOGUE(pGCDst);
    pGCDst->funcs->CopyClip(pGCDst, pGCSrc);
    /* KEM: call dmxChangeClip or dmxDestroyClip depending on clientClipType */
    DMX_GC_FUNC_EPILOGUE(pGCDst);
}
