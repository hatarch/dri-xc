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
#include "dmxsync.h"
#include "dmxwindow.h"
#include "dmxpixmap.h"
#include "dmxcmap.h"
#include "dmxvisual.h"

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
    dmxWinPrivPtr         pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    Bool                  ret = TRUE;
    Window                parent;
    Visual               *visual;
    unsigned long         mask;
    XSetWindowAttributes  attribs;
    ColormapPtr           pCmap;
    dmxColormapPrivPtr    pCmapPriv;

    DMX_UNWRAP(CreateWindow, dmxScreen, pScreen);
#if 0
    if (pScreen->CreateWindow)
	ret = pScreen->CreateWindow(pWindow);
#endif

    /* Create window on back-end server */
    if (pWindow->drawable.class == InputOnly) {
	dmxWinPrivPtr  pParentPriv = DMX_GET_WINDOW_PRIV(pWindow->parent);
	parent = pParentPriv->window;
	visual = CopyFromParent;
	mask = 0L;
    } else {
	mask = CWEventMask | CWBackingStore;
	attribs.event_mask = ExposureMask;
	attribs.backing_store = NotUseful;

	if (pWindow->parent) {
	    /* Non-root windows */
	    dmxWinPrivPtr  pParentPriv = DMX_GET_WINDOW_PRIV(pWindow->parent);

	    parent = pParentPriv->window;

	    if (pWindow->optional &&
		pWindow->optional->visual != wVisual(pWindow->parent)) {

		/* Find the matching visual */
		visual = dmxLookupVisualFromID(pScreen, wVisual(pWindow));

		/* Handle optional colormaps */
		mask |= CWColormap;

		if (pWindow->optional->colormap) {
		    pCmap = (ColormapPtr)LookupIDByType(wColormap(pWindow),
							RT_COLORMAP);
		    pCmapPriv = DMX_GET_COLORMAP_PRIV(pCmap);
		    attribs.colormap = pCmapPriv->cmap;
		} else {
		    attribs.colormap = dmxColormapFromDefaultVisual(pScreen,
								    visual);
		}
	    } else {
		visual = CopyFromParent;
	    }
	} else {
	    /* Root window */
	    parent = dmxScreen->window; /* This is our root window */
	    visual = dmxScreen->visuals[dmxScreen->defVisualIndex].visual;

	    mask |= CWColormap;
	    pCmap = (ColormapPtr)LookupIDByType(wColormap(pWindow),
						RT_COLORMAP);
	    pCmapPriv = DMX_GET_COLORMAP_PRIV(pCmap);
	    attribs.colormap = pCmapPriv->cmap;
	}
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
    pWinPriv->offscreen = TRUE;
    dmxSync(dmxScreen, False);

    DMX_WRAP(CreateWindow, dmxCreateWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxDestroyWindow(WindowPtr pWindow)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool           ret = TRUE;
    dmxWinPrivPtr  pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);

    DMX_UNWRAP(DestroyWindow, dmxScreen, pScreen);

    /* Destroy window on back-end server */
    XDestroyWindow(dmxScreen->display, pWinPriv->window);
    dmxSync(dmxScreen, False);

#if 0
    if (pScreen->DestroyWindow)
	ret = pScreen->DestroyWindow(pWindow);
#endif
    DMX_WRAP(DestroyWindow, dmxDestroyWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxPositionWindow(WindowPtr pWindow, int x, int y)
{
    ScreenPtr       pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool            ret = TRUE;
    dmxWinPrivPtr   pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    unsigned int    m;
    XWindowChanges  c;

    DMX_UNWRAP(PositionWindow, dmxScreen, pScreen);
#if 0
    if (pScreen->PositionWindow)
	ret = pScreen->PositionWindow(pWindow, x, y);
#endif

    /* Position window on back-end server */
    m = CWX | CWY | CWWidth | CWHeight;
    c.x = pWindow->origin.x - wBorderWidth(pWindow);
    c.y = pWindow->origin.y - wBorderWidth(pWindow);
    c.width = pWindow->drawable.width;
    c.height = pWindow->drawable.height;
    if (pWindow->drawable.class != InputOnly) {
	m |= CWBorderWidth;
	c.border_width = pWindow->borderWidth;
    }

    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
    dmxSync(dmxScreen, False);

    /* Determine if the window is completely off the visible portion of
       the screen */
    pWinPriv->offscreen = DMX_WINDOW_OFFSCREEN(pWindow);

    DMX_WRAP(PositionWindow, dmxPositionWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxChangeWindowAttributes(WindowPtr pWindow, unsigned long mask)
{
    ScreenPtr             pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo        *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool                  ret = TRUE;
    dmxWinPrivPtr         pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    dmxPixPrivPtr         pPixPriv;
    XSetWindowAttributes  attribs;

    DMX_UNWRAP(ChangeWindowAttributes, dmxScreen, pScreen);
#if 0
    if (pScreen->ChangeWindowAttributes)
	ret = pScreen->ChangeWindowAttributes(pWindow, mask);
#endif

    /* Change window attribs on back-end server */
    if (mask & CWBackPixmap) {
	switch (pWindow->backgroundState) {
	case None:
	    attribs.background_pixmap = None;
	    break;

	case ParentRelative:
	    attribs.background_pixmap = ParentRelative;
	    break;

	case BackgroundPixmap:
	    pPixPriv = DMX_GET_PIXMAP_PRIV(pWindow->background.pixmap);
	    attribs.background_pixmap = pPixPriv->pixmap;
	    break;

	case BackgroundPixel:
	    mask &= ~CWBackPixmap;
	    break;
	}
    }

    if (mask & CWBackPixel) {
	if (pWindow->backgroundState == BackgroundPixel)
	    attribs.background_pixel = pWindow->background.pixel;
	else
	    mask &= ~CWBackPixel;
    }

    if (mask & CWBorderPixmap) {
	if (pWindow->borderIsPixel)
	    mask &= ~CWBorderPixmap;
	else {
	    pPixPriv = DMX_GET_PIXMAP_PRIV(pWindow->border.pixmap);
	    attribs.border_pixmap = pPixPriv->pixmap;
	}
    }

    if (mask & CWBorderPixel) {
	if (pWindow->borderIsPixel)
	    attribs.border_pixel = pWindow->border.pixel;
	else
	    mask &= ~CWBorderPixel;
    }

    if (mask & CWBitGravity)
	attribs.bit_gravity = pWindow->bitGravity;

    if (mask & CWWinGravity)
	mask &= ~CWWinGravity; /* Handled by dix */

    if (mask & CWBackingStore)
	mask &= ~CWBackingStore; /* Backing store not supported */

    if (mask & CWBackingPlanes)
	mask &= ~CWBackingPlanes; /* Backing store not supported */

    if (mask & CWBackingPixel)
	mask &= ~CWBackingPixel; /* Backing store not supported */

    if (mask & CWOverrideRedirect)
	attribs.override_redirect = pWindow->overrideRedirect;

    if (mask & CWSaveUnder)
	mask &= ~CWSaveUnder; /* Save unders not supported */

    if (mask & CWEventMask)
	mask &= ~CWEventMask; /* Events are handled by dix */

    if (mask & CWDontPropagate)
	mask &= ~CWDontPropagate; /* Events are handled by dix */

    if (mask & CWColormap) {
	ColormapPtr         pCmap;
	dmxColormapPrivPtr  pCmapPriv;

	pCmap = (ColormapPtr)LookupIDByType(wColormap(pWindow), RT_COLORMAP);
	pCmapPriv = DMX_GET_COLORMAP_PRIV(pCmap);
	attribs.colormap = pCmapPriv->cmap;
    }

    if (mask & CWCursor)
	mask &= ~CWCursor; /* Handled by the cursor code */

    if (mask) {
	XChangeWindowAttributes(dmxScreen->display, pWinPriv->window,
				mask, &attribs);
	dmxSync(dmxScreen, False);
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
    dmxWinPrivPtr  pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);

    DMX_UNWRAP(RealizeWindow, dmxScreen, pScreen);
#if 0
    if (pScreen->RealizeWindow)
	ret = pScreen->RealizeWindow(pWindow);
#endif

    /* Realize window on back-end server */
    XMapWindow(dmxScreen->display, pWinPriv->window);
    dmxSync(dmxScreen, False);

    /* Determine if the window is completely off the visible portion of
       the screen */
    pWinPriv->offscreen = DMX_WINDOW_OFFSCREEN(pWindow);

    DMX_WRAP(RealizeWindow, dmxRealizeWindow, dmxScreen, pScreen);

    return ret;
}

Bool dmxUnrealizeWindow(WindowPtr pWindow)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    Bool           ret = TRUE;
    dmxWinPrivPtr  pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);

    DMX_UNWRAP(UnrealizeWindow, dmxScreen, pScreen);
#if 0
    if (pScreen->UnrealizeWindow)
	ret = pScreen->UnrealizeWindow(pWindow);
#endif

    /* Unrealize window on back-end server */
    XUnmapWindow(dmxScreen->display, pWinPriv->window);
    dmxSync(dmxScreen, False);

    /* When unrealized, the window is always considered off of the
       visible portion of the screen */
    pWinPriv->offscreen = TRUE;

    DMX_WRAP(UnrealizeWindow, dmxUnrealizeWindow, dmxScreen, pScreen);

    return ret;
}

void dmxRestackWindow(WindowPtr pWindow, WindowPtr pOldNextSib)
{
    ScreenPtr       pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr   pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    dmxWinPrivPtr   pNextSibPriv;
    WindowPtr       pNextSib = pWindow->nextSib;
    unsigned int    m;
    XWindowChanges  c;
    

    DMX_UNWRAP(RestackWindow, dmxScreen, pScreen);
#if 0
    if (pScreen->RestackWindow)
	pScreen->RestackWindow(pWindow, pOldNextSib);
#endif

    if (pOldNextSib != pNextSib) {
	/* Restack window on back-end server */

	if (pNextSib == NullWindow) {
	    /* Window is at the bottom of the stack */
	    m = CWStackMode;
	    c.stack_mode = BottomIf;
	    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
	} else {
	    /* Window is at the top or in the middle of the stack */
	    pNextSibPriv = DMX_GET_WINDOW_PRIV(pNextSib);
	    m = CWStackMode | CWSibling;
	    c.sibling = pNextSibPriv->window;
	    c.stack_mode = Above;
	    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
	}

	dmxSync(dmxScreen, False);
    }

    DMX_WRAP(RestackWindow, dmxRestackWindow, dmxScreen, pScreen);
}

static Bool dmxWindowExposurePredicate(Display *dpy, XEvent *ev, XPointer ptr)
{
    return (ev->type == Expose && ev->xexpose.window == *(Window *)ptr);
}

void dmxWindowExposures(WindowPtr pWindow, RegionPtr prgn,
			RegionPtr other_exposed)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr  pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    XEvent         ev;

    DMX_UNWRAP(WindowExposures, dmxScreen, pScreen);

    dmxSync(dmxScreen, False);

    while (XCheckIfEvent(dmxScreen->display, &ev, dmxWindowExposurePredicate,
			 (char *)&pWinPriv->window)) {
	/* Handle expose events -- this should not be necessary since
           the base window in which the root window was created is
           guaranteed to be on top (override_redirect), so we should
           just swallow these events.  If for some reason the window is
           not on top, then we'd need to collect these events and send
           them to the client later (e.g., during the block handler as
           Xnest does). */
    }

#if 1
    if (pScreen->WindowExposures)
	pScreen->WindowExposures(pWindow, prgn, other_exposed);
#endif
    DMX_WRAP(WindowExposures, dmxWindowExposures, dmxScreen, pScreen);
}

void dmxPaintWindowBackground(WindowPtr pWindow, RegionPtr pRegion, int what)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr  pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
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
    dmxSync(dmxScreen, False);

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

    /* Paint window border on back-end server */

    DMX_WRAP(PaintWindowBorder, dmxPaintWindowBorder, dmxScreen, pScreen);
}

void dmxCopyWindow(WindowPtr pWindow, DDXPointRec ptOldOrg, RegionPtr prgnSrc)
{
    ScreenPtr       pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr   pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    unsigned int    m;
    XWindowChanges  c;

    DMX_UNWRAP(CopyWindow, dmxScreen, pScreen);
#if 0
    if (pScreen->CopyWindow)
	pScreen->CopyWindow(pWindow, ptOldOrg, prgnSrc);
#endif

    /* Move window on back-end server */
    m = CWX | CWY | CWWidth | CWHeight;
    c.x = pWindow->origin.x - wBorderWidth(pWindow);
    c.y = pWindow->origin.y - wBorderWidth(pWindow);
    c.width = pWindow->drawable.width;
    c.height = pWindow->drawable.height;

    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
    dmxSync(dmxScreen, False);

    /* Determine if the window is completely off the visible portion of
       the screen */
    pWinPriv->offscreen = DMX_WINDOW_OFFSCREEN(pWindow);

    DMX_WRAP(CopyWindow, dmxCopyWindow, dmxScreen, pScreen);
}

void dmxResizeWindow(WindowPtr pWindow, int x, int y,
		     unsigned int w, unsigned int h, WindowPtr pSib)
{
    ScreenPtr       pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr   pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    dmxWinPrivPtr   pSibPriv;
    unsigned int    m;
    XWindowChanges  c;

    if (pSib)
	pSibPriv = DMX_GET_WINDOW_PRIV(pSib);

    DMX_UNWRAP(ResizeWindow, dmxScreen, pScreen);
#if 1
    if (pScreen->ResizeWindow)
	pScreen->ResizeWindow(pWindow, x, y, w, h, pSib);
#endif

    /* Handle resizing on back-end server */
    m = CWX | CWY | CWWidth | CWHeight;
    c.x = pWindow->origin.x - wBorderWidth(pWindow);
    c.y = pWindow->origin.y - wBorderWidth(pWindow);
    c.width = pWindow->drawable.width;
    c.height = pWindow->drawable.height;

    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
    dmxSync(dmxScreen, False);

    /* Determine if the window is completely off the visible portion of
       the screen */
    pWinPriv->offscreen = DMX_WINDOW_OFFSCREEN(pWindow);

    DMX_WRAP(ResizeWindow, dmxResizeWindow, dmxScreen, pScreen);
}

void dmxReparentWindow(WindowPtr pWindow, WindowPtr pPriorParent)
{
    ScreenPtr      pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr  pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    dmxWinPrivPtr  pParentPriv = DMX_GET_WINDOW_PRIV(pWindow->parent);

    DMX_UNWRAP(ReparentWindow, dmxScreen, pScreen);
#if 0
    if (pScreen->ReparentWindow)
	pScreen->ReparentWindow(pWindow, pPriorParent);
#endif

    /* Handle reparenting on back-end server */
    XReparentWindow(dmxScreen->display, pWinPriv->window,
		    pParentPriv->window,
		    pWindow->origin.x - wBorderWidth(pWindow),
		    pWindow->origin.x - wBorderWidth(pWindow));
    dmxSync(dmxScreen, False);

    DMX_WRAP(ReparentWindow, dmxReparentWindow, dmxScreen, pScreen);
}

void dmxChangeBorderWidth(WindowPtr pWindow, unsigned int width)
{
    ScreenPtr       pScreen = pWindow->drawable.pScreen;
    DMXScreenInfo  *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxWinPrivPtr   pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);
    unsigned int    m;
    XWindowChanges  c;

    DMX_UNWRAP(ChangeBorderWidth, dmxScreen, pScreen);
#if 1
    if (pScreen->ChangeBorderWidth)
	pScreen->ChangeBorderWidth(pWindow, width);
#endif

    /* Handle border width change on back-end server */
    m = CWBorderWidth;
    c.border_width = width;

    XConfigureWindow(dmxScreen->display, pWinPriv->window, m, &c);
    dmxSync(dmxScreen, False);

    DMX_WRAP(ChangeBorderWidth, dmxChangeBorderWidth, dmxScreen, pScreen);
}

Bool dmxGetWindowInformation(WindowPtr pWindow, CARD32 *screen, CARD32 *window,
                             xRectangle *pos, xRectangle *vis)
{
    dmxWinPrivPtr pWinPriv = DMX_GET_WINDOW_PRIV(pWindow);

    *screen         = pWindow->drawable.pScreen->myNum;
    *window         = pWinPriv->window;
    
    pos->x          = pWindow->drawable.x;
    pos->y          = pWindow->drawable.y;
    pos->width      = pWindow->drawable.width;
    pos->height     = pWindow->drawable.height;

    if (pWinPriv->offscreen == TRUE) {
        vis->x      = 0;
        vis->y      = 0;
        vis->height = 0;
        vis->width  = 0;
        return False;
    }

                                /* Compute display-relative coordinates */
    vis->x          = pWindow->drawable.x;
    vis->y          = pWindow->drawable.y;
    vis->width      = pWindow->drawable.width;
    vis->height     = pWindow->drawable.height;

    if (pos->x < 0) {
        vis->x      = -pos->x;
        vis->width  = pos->width - vis->x;
    }
    if (pos->x + pos->width > pWindow->drawable.pScreen->width) {
        vis->width  = pWindow->drawable.pScreen->width - pos->x;
    }
    if (pos->y < 0) {
        vis->y      = -pos->y;
        vis->height = pos->height - vis->y;
    }
    if (pos->y + pos->height > pWindow->drawable.pScreen->height) {
        vis->height = pWindow->drawable.pScreen->height - pos->y;
    }

                                /* Convert to window-relative coordinates */
    vis->x -= pos->x;
    vis->y -= pos->y;
    
    return True;
}
