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
#include "dmxwindow.h"

#include "windowstr.h"

Bool dmxInitWindow(ScreenPtr pScreen)
{
    if (!AllocateWindowPrivate(pScreen, dmxWinPrivateIndex,
			       sizeof(dmxWinPrivRec)))
	return FALSE;

    return TRUE;
}


Bool dmxCreateWindow(WindowPtr pWindow)
{
    ScreenPtr             pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo        *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr         pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;
    Bool                  ret = TRUE;
    Window                parent;
    Visual               *visual;
    unsigned long         mask;
    XSetWindowAttributes  attribs;

    DMX_UNWRAP(CreateWindow, dmxScreen, pScreen);
    if (pScreen->CreateWindow)
	ret = pScreen->CreateWindow(pWindow);

    /* Create window on back-end server */
    if (pWindow->parent) {
	dmxWinPrivPtr  pParentPriv =
	    (dmxWinPrivPtr)pWindow->parent->devPrivates[dmxWinPrivateIndex].ptr;
	parent = pParentPriv->window;
	visual = CopyFromParent; /* FIXME */
	mask = 0L;

	/* KEM: Handle window attributes and optional rec */
    } else {
	/* Root window */
	parent = dmxScreen->window; /* This is our root window */
	visual = dmxScreen->visuals[dmxScreen->defVisualIndex].visual;
	mask = 0L;

	/* KEM: Handle window attributes */
    }
    pWinPriv->window = XCreateWindow(dmxScreen->display,
				     parent,
				     pWindow->origin.x - wBorderWidth(pWindow),
				     pWindow->origin.y - wBorderWidth(pWindow),
				     pWindow->drawable.width,
				     pWindow->drawable.height,
				     pWindow->borderWidth,
				     pWindow->drawable.depth,
				     pWindow->drawable.class,
				     visual,
				     mask,
				     &attribs);
    XSync(dmxScreen->display, False);

    DMX_WRAP(CreateWindow, dmxCreateWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxDestroyWindow(WindowPtr pWindow)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool           ret = TRUE;
    dmxWinPrivPtr  pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;

    DMX_UNWRAP(DestroyWindow, dmxScreen, pScreen);

    /* Destroy window on back-end server */
    XDestroyWindow(dmxScreen->display, pWinPriv->window);
    XSync(dmxScreen->display, False);

    if (pScreen->DestroyWindow)
	ret = pScreen->DestroyWindow(pWindow);
    DMX_WRAP(DestroyWindow, dmxDestroyWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxPositionWindow(WindowPtr pWindow, int x, int y)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool           ret = TRUE;
    dmxWinPrivPtr  pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;

    DMX_UNWRAP(PositionWindow, dmxScreen, pScreen);
    if (pScreen->PositionWindow)
	ret = pScreen->PositionWindow(pWindow, x, y);

    /* Position window on back-end server */
    XMoveWindow(dmxScreen->display, pWinPriv->window,
		pWindow->origin.x - wBorderWidth(pWindow),
		pWindow->origin.y - wBorderWidth(pWindow));
    XSync(dmxScreen->display, False);

    DMX_WRAP(PositionWindow, dmxPositionWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxChangeWindowAttributes(WindowPtr pWindow, unsigned long mask)
{
    ScreenPtr             pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo        *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool                  ret = TRUE;
    dmxWinPrivPtr         pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;
    XSetWindowAttributes  attribs;

    DMX_UNWRAP(ChangeWindowAttributes, dmxScreen, pScreen);
    if (pScreen->ChangeWindowAttributes)
	ret = pScreen->ChangeWindowAttributes(pWindow, mask);

    /* Change window attribs on back-end server */
    if (mask & CWBackPixmap)
	mask &= ~CWBackPixmap; /* FIXME */

    if (mask & CWBackPixel)
	attribs.background_pixel = pWindow->background.pixel;

    if (mask & CWBorderPixmap)
	mask &= ~CWBorderPixmap; /* FIXME */

    if (mask & CWBorderPixel)
	attribs.border_pixel = pWindow->border.pixel;

    if (mask & CWBitGravity)
	mask &= ~CWBitGravity; /* FIXME */

    if (mask & CWWinGravity)
	mask &= ~CWWinGravity; /* FIXME */

    if (mask & CWBackingStore)
	mask &= ~CWBackingStore; /* FIXME */

    if (mask & CWBackingPlanes)
	mask &= ~CWBackingPlanes; /* FIXME */

    if (mask & CWBackingPixel)
	mask &= ~CWBackingPixel; /* FIXME */

    if (mask & CWOverrideRedirect)
	attribs.override_redirect = pWindow->overrideRedirect;

    if (mask & CWSaveUnder)
	mask &= ~CWSaveUnder; /* FIXME */

    if (mask & CWEventMask)
	mask &= ~CWEventMask; /* FIXME */

    if (mask & CWDontPropagate)
	mask &= ~CWDontPropagate; /* FIXME */

    if (mask & CWColormap)
	mask &= ~CWColormap; /* FIXME */

    if (mask & CWCursor)
	mask &= ~CWCursor; /* FIXME */

    if (mask) {
	XChangeWindowAttributes(dmxScreen->display, pWinPriv->window,
				mask, &attribs);
	XSync(dmxScreen->display, False);
    }

    DMX_WRAP(ChangeWindowAttributes, dmxChangeWindowAttributes, dmxScreen,
	     pScreen);

    return ret;
}

Bool dmxRealizeWindow(WindowPtr pWindow)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool           ret = TRUE;
    dmxWinPrivPtr  pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;

    DMX_UNWRAP(RealizeWindow, dmxScreen, pScreen);
    if (pScreen->RealizeWindow)
	ret = pScreen->RealizeWindow(pWindow);

    /* Realize window on back-end server */
    XMapWindow(dmxScreen->display, pWinPriv->window);
    XSync(dmxScreen->display, False);

    DMX_WRAP(RealizeWindow, dmxRealizeWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxUnrealizeWindow(WindowPtr pWindow)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool           ret = TRUE;
    dmxWinPrivPtr  pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;

    DMX_UNWRAP(UnrealizeWindow, dmxScreen, pScreen);
    if (pScreen->UnrealizeWindow)
	ret = pScreen->UnrealizeWindow(pWindow);

    /* Unrealize window on back-end server */
    XUnmapWindow(dmxScreen->display, pWinPriv->window);
    XSync(dmxScreen->display, False);

    DMX_WRAP(UnrealizeWindow, dmxUnrealizeWindow, dmxScreen, pScreen);

    return ret;
}

void dmxRestackWindow(WindowPtr pWindow, WindowPtr pOldNextSib)
{
    ScreenPtr       pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr   pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;
    dmxWinPrivPtr   pNextSibPriv;
    WindowPtr       pNextSib = pWindow->nextSib;
    unsigned int    m;
    XWindowChanges  c;
    

    DMX_UNWRAP(RestackWindow, dmxScreen, pScreen);
    if (pScreen->RestackWindow)
	pScreen->RestackWindow(pWindow, pOldNextSib);

    if (pOldNextSib != pNextSib) {
	/* Restack window on back-end server */

	if (pNextSib == NullWindow) {
	    /* Window is at the bottom of the stack */
	    m = CWStackMode;
	    c.stack_mode = BottomIf;
	    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
	} else {
	    /* Window is at the top or in the middle of the stack */
	    pNextSibPriv =
		(dmxWinPrivPtr)pNextSib->devPrivates[dmxWinPrivateIndex].ptr;
	    m = CWStackMode | CWSibling;
	    c.sibling = pNextSibPriv->window;
	    c.stack_mode = Above;
	    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
	}

	XSync(dmxScreen->display, False);
    }

    DMX_WRAP(RestackWindow, dmxRestackWindow, dmxScreen, pScreen);
}

void dmxWindowExposures(WindowPtr pWindow, RegionPtr prgn, RegionPtr other_exposed)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];

    DMX_UNWRAP(WindowExposures, dmxScreen, pScreen);
    if (pScreen->WindowExposures)
	pScreen->WindowExposures(pWindow, prgn, other_exposed);
    /* KEM: Handle window exposures from back-end server */
    DMX_WRAP(WindowExposures, dmxWindowExposures, dmxScreen, pScreen);
}

void dmxPaintWindowBackground(WindowPtr pWindow, RegionPtr pRegion, int what)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr  pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;
    BoxPtr         pBox;
    int            nBox;

    DMX_UNWRAP(PaintWindowBackground, dmxScreen, pScreen);
#if 0
    if (pScreen->PaintWindowBackground)
	pScreen->PaintWindowBackground(pWindow, pRegion, what);
#endif

    /* Paint window background on back-end server */
    pBox = REGION_RECTS(pRegion);
    nBox = REGION_NUM_RECTS(pRegion);
    while (nBox--) {
	XClearArea(dmxScreen->display, pWinPriv->window,
		   pBox->x1 - pWindow->drawable.x,
		   pBox->y1 - pWindow->drawable.y,
		   pBox->x2 - pBox->x1,
		   pBox->y2 - pBox->y1,
		   False);
	pBox++;
    }
    XSync(dmxScreen->display, False);

    DMX_WRAP(PaintWindowBackground, dmxPaintWindowBackground, dmxScreen, pScreen);
}

void dmxPaintWindowBorder(WindowPtr pWindow, RegionPtr pRegion, int what)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];

    DMX_UNWRAP(PaintWindowBorder, dmxScreen, pScreen);
#if 0
    if (pScreen->PaintWindowBorder)
	pScreen->PaintWindowBorder(pWindow, pRegion, what);
#endif
    /* KEM: Paint window border on back-end server */
    /* KEM: Is this handled by the back-end server via the window config??? */
    DMX_WRAP(PaintWindowBorder, dmxPaintWindowBorder, dmxScreen, pScreen);
}

void dmxCopyWindow(WindowPtr pWindow, DDXPointRec ptOldOrg, RegionPtr prgnSrc)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];

    DMX_UNWRAP(CopyWindow, dmxScreen, pScreen);
    if (pScreen->CopyWindow)
	pScreen->CopyWindow(pWindow, ptOldOrg, prgnSrc);
    /* KEM: Copy window on back-end server */
    DMX_WRAP(CopyWindow, dmxCopyWindow, dmxScreen, pScreen);
}

void dmxResizeWindow(WindowPtr pWindow, int x, int y,
		     unsigned int w, unsigned int h, WindowPtr pSib)
{
    ScreenPtr       pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr   pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;
    dmxWinPrivPtr   pSibPriv;
    unsigned int    m;
    XWindowChanges  c;

    if (pSib)
	pSibPriv = (dmxWinPrivPtr)pSib->devPrivates[dmxWinPrivateIndex].ptr;

    DMX_UNWRAP(ResizeWindow, dmxScreen, pScreen);
    if (pScreen->ResizeWindow)
	pScreen->ResizeWindow(pWindow, x, y, w, h, pSib);

    /* Handle resizing on back-end server */
    m = CWX | CWY | CWWidth | CWHeight;
    c.x = pWindow->origin.x - wBorderWidth(pWindow);
    c.y = pWindow->origin.y - wBorderWidth(pWindow);
    c.width = pWindow->drawable.width;
    c.height = pWindow->drawable.height;

    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
    XSync(dmxScreen->display, False);

    DMX_WRAP(ResizeWindow, dmxResizeWindow, dmxScreen, pScreen);
}

void dmxReparentWindow(WindowPtr pWindow, WindowPtr pPriorParent)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr  pWinPriv =
	(dmxWinPrivPtr)pWindow->devPrivates[dmxWinPrivateIndex].ptr;
    dmxWinPrivPtr  pParentPriv =
	(dmxWinPrivPtr)pWindow->parent->devPrivates[dmxWinPrivateIndex].ptr;

    DMX_UNWRAP(ReparentWindow, dmxScreen, pScreen);
    if (pScreen->ReparentWindow)
	pScreen->ReparentWindow(pWindow, pPriorParent);

    /* Handle reparenting on back-end server */
    XReparentWindow(dmxScreen->display, pWinPriv->window,
		    pParentPriv->window,
		    pWindow->origin.x - wBorderWidth(pWindow),
		    pWindow->origin.x - wBorderWidth(pWindow));
    XSync(dmxScreen->display, False);

    DMX_WRAP(ReparentWindow, dmxReparentWindow, dmxScreen, pScreen);
}
