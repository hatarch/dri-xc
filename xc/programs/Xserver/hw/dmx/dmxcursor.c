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
 *   David H. Dawes <dawes@xfree86.org>
 *   Kevin E. Martin <kem@redhat.com>
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "dmx.h"
#include "dmxcursor.h"
#include "dmxlog.h"

#include "mipointer.h"
#include "globals.h"
#include "cursorstr.h"

/*
 * This code is based very closely on the XFree86 equivalent
 * (xfree86/common/xf86Cursor.c)
 */

typedef struct _EdgeRec *EdgePtr;
typedef struct _EdgeRec {
    int screen;
    int start;
    int end;
    DDXPointRec offset;
    EdgePtr next;
} EdgeRec;

typedef struct {
    EdgePtr left;
    EdgePtr right;
    EdgePtr up;
    EdgePtr down;
} ScreenLayoutRec, *ScreenLayoutPtr;

static ScreenLayoutRec dmxScreenLayout[MAXSCREENS];

static EdgePtr FindEdge(EdgePtr edge, int val)
{
    while (edge && (edge->end <= val))
	edge = edge->next;

    if (edge && (edge->start <= val))
	return edge;

    return NULL;
}

static Bool dmxCursorOffScreen(ScreenPtr *ppScreen, int *x, int *y)
{
    EdgePtr edge;
    int tmp;

    /* Never off screen when there's only one screen. */
    if (screenInfo.numScreens == 1)
	return FALSE;

    if (*x < 0) {
	tmp = *y;
	if (tmp < 0)
	    tmp = 0;
	if (tmp >= (*ppScreen)->height)
	    tmp = (*ppScreen)->height - 1;

	if ((edge = dmxScreenLayout[(*ppScreen)->myNum].left))
	    edge = FindEdge(edge, tmp);

	if (!edge)
	    *x = 0;
	else {
	    *x += edge->offset.x;
	    *y += edge->offset.y;
	    *ppScreen = screenInfo.screens[edge->screen];
	}
    }

    if (*x >= (*ppScreen)->width) {
	tmp = *y;
	if (tmp < 0)
	    tmp = 0;
	if (tmp >= (*ppScreen)->height)
	    tmp = (*ppScreen)->height - 1;

	if ((edge = dmxScreenLayout[(*ppScreen)->myNum].right))
	    edge = FindEdge(edge, tmp);

	if (!edge)
	    *x = (*ppScreen)->width - 1;
	else {
	    *x += edge->offset.x;
	    *y += edge->offset.y;
	    *ppScreen = screenInfo.screens[edge->screen];
	}
    }

    if (*y < 0) {
	tmp = *x;
	if (tmp < 0)
	    tmp = 0;
	if (tmp >= (*ppScreen)->width)
	    tmp = (*ppScreen)->width - 1;

	if ((edge = dmxScreenLayout[(*ppScreen)->myNum].up))
	    edge = FindEdge(edge, tmp);

	if (!edge)
	    *y = 0;
	else {
	    *x += edge->offset.x;
	    *y += edge->offset.y;
	    *ppScreen = screenInfo.screens[edge->screen];
	}
    }

    if (*y >= (*ppScreen)->height) {
	tmp = *x;
	if (tmp < 0)
	    tmp = 0;
	if (tmp >= (*ppScreen)->width)
	    tmp = (*ppScreen)->width - 1;

	if ((edge = dmxScreenLayout[(*ppScreen)->myNum].down))
	    edge = FindEdge(edge, tmp);

	if (!edge)
	    *y = (*ppScreen)->height - 1;
	else {
	    *x += edge->offset.x;
	    *y += edge->offset.y;
	    *ppScreen = screenInfo.screens[edge->screen];
	}
    }

#if 0
    /* A problem for overlapping screens when HardEdges is used. */
    if ((*x < 0) || (*x >= (*ppScreen->width) ||
	(*y < 0) || (*y >= (*ppScreen->height)) {
	/* May have crossed more than one screen. */
	dmxCursorOffScreen(ppScreen, x, y);
    }
#endif

    return TRUE;
}

Bool dmxCursorCanMoveOffScreen(int screen, int x, int y)
{
    ScreenPtr pScreen   = screenInfo.screens[screen];
    ScreenPtr tmpScreen = pScreen;
    int       tmpX      = x;
    int       tmpY      = y;

    dmxCursorOffScreen(&tmpScreen, &tmpX, &tmpY);
    return tmpScreen != pScreen ? TRUE : FALSE;
}

static void dmxCrossScreen(ScreenPtr pScreen, Bool entering)
{
}

static void dmxWarpCursor(ScreenPtr pScreen, int x, int y)
{
    miPointerWarpCursor(pScreen, x, y);
}

miPointerScreenFuncRec dmxPointerCursorFuncs =
{
    dmxCursorOffScreen,
    dmxCrossScreen,
    dmxWarpCursor,
};


static EdgePtr AddEdge(EdgePtr edge, int min, int max,
                       int dx, int dy, int screen)
{
    EdgePtr pEdge = edge, pPrev = NULL, pNew;

    while (1) {
	while (pEdge && (min >= pEdge->end)) {
	    pPrev = pEdge;
	    pEdge = pEdge->next;
	}

	if (!pEdge) {
	    pNew = xnfalloc(sizeof(EdgeRec));
	    pNew->screen = screen;
	    pNew->start = min;
	    pNew->end = max;
	    pNew->offset.x = dx;
	    pNew->offset.y = dy;
	    pNew->next = NULL;

	    if (pPrev)
		pPrev->next = pNew;
	    else
		edge= pNew;

	    break;
	} else if (min < pEdge->start) {
	    pNew = xnfalloc(sizeof(EdgeRec));
	    pNew->screen = screen;
	    pNew->start = min;
	    pNew->offset.x = dx;
	    pNew->offset.y = dy;
	    pNew->next = pEdge;

	    if (pPrev)
		pPrev->next = pNew;
	    else
		edge= pNew;

	    if (max <= pEdge->start) {
		pNew->end = max;
		break;
	    } else {
		pNew->end = pEdge->start;
		min = pEdge->end;
	    }
	} else {
	    min = pEdge->end;
	}

	pPrev = pEdge;
	pEdge = pEdge->next;

	if (max <= min)
	    break;

    }
    return edge;
}

static void FillOutEdge(EdgePtr pEdge, int limit)
{
    EdgePtr pNext;
    int diff;

    if (pEdge->start > 0)
	pEdge->start = 0;

    while ((pNext = pEdge->next)) {
	diff = pNext->start = pEdge->end;
	if (diff > 0) {
	    pEdge->end += diff / 2;
	    pNext->start -= diff - (diff / 2);
	}
	pEdge = pNext;
    }

    if (pEdge->end < limit)
	pEdge->end = limit;
}

/* Create a list of screens that we'll manipulate. */
static int *dmxSLCreate(void)
{
    int *list = malloc(dmxNumScreens * sizeof(*list));
    int i;
    
    for (i = 0; i < dmxNumScreens; i++) list[i] = 1;
    return list;
}

static void dmxSLFree(int *list)
{
    free(list);
}

static int dmxSLFindNext(int *list)
{
    int i;
    for (i = 0; i < dmxNumScreens; i++) if (list[i]) return i;
    return -1;
}

/* Make one pass over all the screens and return the number updated. */
static int dmxTryComputeScreenOrigins(int *screensLeft)
{
    ScreenPtr       pScreen;
    DMXScreenInfo   *screen;
    int             i, ref;
    int             changed = 0;

    for (i = 0; i < dmxNumScreens; i++) {
        if (!screensLeft[i]) continue;
        screen  = &dmxScreens[i];
        switch (screen->where) {
        case PosAbsolute:
            dixScreenOrigins[i].x = screen->whereX;
            dixScreenOrigins[i].y = screen->whereY;
            ++changed, screensLeft[i] = 0;
            break;
        case PosRelative:
            ref = screen->whereRefScreen;
            if (screensLeft[ref]) break;
            dixScreenOrigins[i].x = dixScreenOrigins[ref].x + screen->whereX;
            dixScreenOrigins[i].y = dixScreenOrigins[ref].y + screen->whereY;
            ++changed, screensLeft[i] = 0;
            break;
        case PosRightOf:
            ref = screen->whereRefScreen;
            if (screensLeft[ref]) break;
            pScreen = screenInfo.screens[ref];
            dixScreenOrigins[i].x = dixScreenOrigins[ref].x + pScreen->width;
            dixScreenOrigins[i].y = dixScreenOrigins[ref].y;
            ++changed, screensLeft[i] = 0;
            break;
        case PosLeftOf:
            ref = screen->whereRefScreen;
            if (screensLeft[ref]) break;
            pScreen = screenInfo.screens[i];
            dixScreenOrigins[i].x = dixScreenOrigins[ref].x - pScreen->width;
            dixScreenOrigins[i].y = dixScreenOrigins[ref].y;
            ++changed, screensLeft[i] = 0;
            break;
        case PosBelow:
            ref = screen->whereRefScreen;
            if (screensLeft[ref]) break;
            pScreen = screenInfo.screens[ref];
            dixScreenOrigins[i].x = dixScreenOrigins[ref].x;
            dixScreenOrigins[i].y = dixScreenOrigins[ref].y + pScreen->height;
            ++changed, screensLeft[i] = 0;
            break;
        case PosAbove:
            ref = screen->whereRefScreen;
            if (screensLeft[ref]) break;
            pScreen = screenInfo.screens[i];
            dixScreenOrigins[i].x = dixScreenOrigins[ref].x;
            dixScreenOrigins[i].y = dixScreenOrigins[ref].y - pScreen->height;
            ++changed, screensLeft[i] = 0;
            break;
        case PosNone:
            dmxLog(dmxFatal, "No position information for screen %d\n", i);
        }
    }
    return changed;
}

static void dmxComputeScreenOrigins(void)
{
    int             *screensLeft;
    int             i, ref;
    int             minX, minY;

                                /* Compute origins based on
                                 * configuration information. */
    screensLeft = dmxSLCreate();
    while ((i = dmxSLFindNext(screensLeft)) >= 0) {
        while (dmxTryComputeScreenOrigins(screensLeft));
        if ((i = dmxSLFindNext(screensLeft)) >= 0) {
	    /* All of the remaining screens are referencing each other.
	     * Assign a value to one of them and go through again.  This
	     * guarantees that we will eventually terminate.
	     */
	    ref                     = dmxScreens[i].whereRefScreen;
	    dixScreenOrigins[ref].x = dixScreenOrigins[ref].y = 0;
            screensLeft[i]          = 0;
	}
    }
    dmxSLFree(screensLeft);


                                /* Justify the topmost and leftmost to
                                 * (0,0). */
    minX = dixScreenOrigins[0].x;
    minY = dixScreenOrigins[0].y;
    for (i = 1; i < dmxNumScreens; i++) { /* Compute minX, minY */
	if (dixScreenOrigins[i].x < minX) minX = dixScreenOrigins[i].x;
	if (dixScreenOrigins[i].y < minY) minY = dixScreenOrigins[i].y;
    }
    if (minX || minY) {
	for (i = 0; i < dmxNumScreens; i++) {
	    dixScreenOrigins[i].x -= minX;
	    dixScreenOrigins[i].y -= minY;
	}
    }
}


static void dmxCreateEdgeList(void)
{
    ScreenPtr       pScreen;
    DMXScreenInfo   *screen;
    int             x1, x2, y1, y2, left, right, top, bottom;
    int             i, j, min, max;
    ScreenLayoutPtr pLayout;

    for (i = 0; i < dmxNumScreens; i++) {
	pLayout = &dmxScreenLayout[i];
	screen  = &dmxScreens[i];
	pScreen = screenInfo.screens[i];

	left    = dixScreenOrigins[i].x;
	right   = left + pScreen->width;
	top     = dixScreenOrigins[i].y;
	bottom  = top + pScreen->height;

	for (j = 0; j < dmxNumScreens; j++) {
	    if (i == j) continue;

	    x1 = dixScreenOrigins[j].x;
	    x2 = x1 + screenInfo.screens[j]->width;
	    y1 = dixScreenOrigins[j].y;
	    y2 = y1 + screenInfo.screens[j]->height;

	    if ((bottom > y1) && (top < y2)) {
		min = y1 - top;
		if (min < 0) min = 0;
                
		max = pScreen->height - (bottom - y2);
		if (max > pScreen->height) max = pScreen->height;

		if (((left - 1) >= x1) && ((left - 1) < x2)) {
		    pLayout->left = AddEdge(pLayout->left, min, max,
                                            dixScreenOrigins[i].x
                                            - dixScreenOrigins[j].x,
                                            dixScreenOrigins[i].y
                                            - dixScreenOrigins[j].y, j);
		}
		if ((right >= x1) && (right < x2)) {
		    pLayout->right = AddEdge(pLayout->right, min, max,
                                             dixScreenOrigins[i].x
                                             - dixScreenOrigins[j].x,
                                             dixScreenOrigins[i].y
                                             - dixScreenOrigins[j].y, j);
		}
	    }

	    if ((left < x2) && (right > x1)) {
		min = x1 - left;
		if (min < 0) min = 0;
                
		max = pScreen->width - (right - x2);
		if (max > pScreen->width) max = pScreen->width;

		if (((top - 1) >= y1) && ((top - 1) < y2)) {
		    pLayout->up = AddEdge(pLayout->up, min, max,
                                          dixScreenOrigins[i].x
                                          - dixScreenOrigins[j].x,
                                          dixScreenOrigins[i].y
                                          - dixScreenOrigins[j].y, j);
		}

		if ((bottom >= y1) && (bottom < y2)) {
		    pLayout->down = AddEdge(pLayout->down, min, max,
                                            dixScreenOrigins[i].x
                                            - dixScreenOrigins[j].x,
                                            dixScreenOrigins[i].y
                                            - dixScreenOrigins[j].y, j);
		}
	    }
	}
    }

    for (i = 0; i < dmxNumScreens; i++) {
	pLayout = &dmxScreenLayout[i];
	pScreen = screenInfo.screens[i];

	if (pLayout->left)  FillOutEdge(pLayout->left,  pScreen->height);
	if (pLayout->right) FillOutEdge(pLayout->right, pScreen->height);
	if (pLayout->up)    FillOutEdge(pLayout->up,    pScreen->width);
	if (pLayout->down)  FillOutEdge(pLayout->down,  pScreen->width);
    }
}

void dmxInitOrigins(void)
{
    int        i;
    int        max;
    const char *spaces = "                                           ";

    if (dmxNumScreens > MAXSCREENS)
        dmxLog(dmxFatal, "dmxNumScreens = %d > MAXSCREENS = %d\n",
               dmxNumScreens, MAXSCREENS);

    bzero(dmxScreenLayout, MAXSCREENS * sizeof(ScreenLayoutRec));
    dmxComputeScreenOrigins();
    dmxCreateEdgeList();
    
    for (i = 0, max = 0; i < dmxNumScreens; i++) {
        int len = strlen(dmxScreens[i].name);
        if (len > max) max = len;
    }
    if (max >= strlen(spaces)) max = strlen(spaces) - 1;

    for (i = 0; i < dmxNumScreens; i++) {
        DMXScreenInfo    *dmxScreen  = &dmxScreens[i];
        dmxLogOutput(dmxScreen,
                     "%dx%d+%d+%d @%dx%d (physical=%dx%d, depth=%d, bpp=%d)\n",
                     dmxScreen->width, dmxScreen->height,
                     dmxScreen->xoff, dmxScreen->yoff,
                     dixScreenOrigins[i].x, dixScreenOrigins[i].y,
                     dmxScreen->displayWidth, dmxScreen->displayHeight,
                     dmxScreen->depth, dmxScreen->bpp);
    }
    for (i = 0; i < dmxNumScreens; i++) {
        DMXScreenInfo    *screen  = &dmxScreens[i];
        ScreenLayoutPtr  lo       = &dmxScreenLayout[i];
        int              n        = max - strlen(screen->name);
        dmxLogOutput(screen, "%*.*sEdges for screen %02d: ", n, n, spaces, i);
        if (lo->left)  dmxLogAdditional(screen, "L%02d ", lo->left->screen);
        else           dmxLogAdditional(screen, "L   ");
        if (lo->right) dmxLogAdditional(screen, "R%02d ", lo->right->screen);
        else           dmxLogAdditional(screen, "R   ");
        if (lo->up)    dmxLogAdditional(screen, "U%02d ", lo->up->screen);
        else           dmxLogAdditional(screen, "U   ");
        if (lo->down)  dmxLogAdditional(screen, "D%02d", lo->down->screen);
        else           dmxLogAdditional(screen, "D");
        dmxLogAdditional(screen, "\n");
    }
}
	
static Bool dmxRealizeCursor(ScreenPtr pScreen, CursorPtr pCursor)
{
    DMXScreenInfo    *dmxScreen = &dmxScreens[pScreen->myNum];
    CursorBitsPtr     pBits = pCursor->bits;
    dmxCursorPrivPtr  pCursorPriv;
    Pixmap            src, msk;
    XColor            fg, bg;
    XImage           *img;
    XlibGC            gc = NULL;
    XGCValues         v;
    unsigned long     m;
    int               i;

    pCursor->devPriv[pScreen->myNum] = xalloc(sizeof(*pCursorPriv));
    if (!pCursor->devPriv[pScreen->myNum])
	return FALSE;

    m = GCFunction | GCPlaneMask | GCForeground | GCBackground | GCClipMask;
    v.function = GXcopy;
    v.plane_mask = AllPlanes;
    v.foreground = 1L;
    v.background = 0L;
    v.clip_mask = None;

    for (i = 0; i < dmxScreen->numPixmapFormats; i++) {
	if (dmxScreen->pixmapFormats[i].depth == 1) {
	    /* Create GC in the back-end servers */
	    gc = XCreateGC(dmxScreen->display, dmxScreen->defDrawables[i],
			   m, &v);
	    break;
	}
    }
    if (!gc)
        dmxLog(dmxFatal, "dmxRealizeCursor: gc not initialized\n");

    src = XCreatePixmap(dmxScreen->display, dmxScreen->window,
			pBits->width, pBits->height, 1);
    msk = XCreatePixmap(dmxScreen->display, dmxScreen->window,
			pBits->width, pBits->height, 1);

    img = XCreateImage(dmxScreen->display,
		       dmxScreen->visuals[dmxScreen->defVisualIndex].visual,
		       1, XYBitmap, 0, (char *)pBits->source,
		       pBits->width, pBits->height,
		       BitmapPad(dmxScreen->display), 0);

    XPutImage(dmxScreen->display, src, gc, img, 0, 0, 0, 0,
	      pBits->width, pBits->height);

    XFree(img);
  
    img = XCreateImage(dmxScreen->display,
		       dmxScreen->visuals[dmxScreen->defVisualIndex].visual,
		       1, XYBitmap, 0, (char *)pBits->mask,
		       pBits->width, pBits->height,
		       BitmapPad(dmxScreen->display), 0);

    XPutImage(dmxScreen->display, msk, gc, img, 0, 0, 0, 0,
	      pBits->width, pBits->height);

    XFree(img);

    fg.red   = pCursor->foreRed;
    fg.green = pCursor->foreGreen;
    fg.blue  = pCursor->foreBlue;

    bg.red   = pCursor->backRed;
    bg.green = pCursor->backGreen;
    bg.blue  = pCursor->backBlue;

    pCursorPriv = DMX_GET_CURSOR_PRIV(pCursor, pScreen);
    pCursorPriv->cursor = XCreatePixmapCursor(dmxScreen->display,
					      src, msk,
					      &fg, &bg,
					      pBits->xhot, pBits->yhot);

    XFreePixmap(dmxScreen->display, src);
    XFreePixmap(dmxScreen->display, msk);
    XFreeGC(dmxScreen->display, gc);

    XSync(dmxScreen->display, False);
    return TRUE;
}

static Bool dmxUnrealizeCursor(ScreenPtr pScreen, CursorPtr pCursor)
{
    DMXScreenInfo    *dmxScreen = &dmxScreens[pScreen->myNum];
    dmxCursorPrivPtr  pCursorPriv = DMX_GET_CURSOR_PRIV(pCursor, pScreen);

    XFreeCursor(dmxScreen->display, pCursorPriv->cursor);
    xfree(pCursor->devPriv[pScreen->myNum]);
    pCursor->devPriv[pScreen->myNum] = NULL;

    return TRUE;
}

static void dmxMoveCursor(ScreenPtr pScreen, int x, int y)
{
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];

    XWarpPointer(dmxScreen->display, dmxScreen->window, dmxScreen->window,
		 0, 0, 0, 0, x, y);
    XSync(dmxScreen->display, False);
}

static void dmxSetCursor(ScreenPtr pScreen, CursorPtr pCursor, int x, int y)
{
    DMXScreenInfo    *dmxScreen = &dmxScreens[pScreen->myNum];

    if (pCursor) {
	dmxCursorPrivPtr  pCursorPriv = DMX_GET_CURSOR_PRIV(pCursor, pScreen);
	if (dmxScreen->curCursor != pCursorPriv->cursor) {
	    XDefineCursor(dmxScreen->display, dmxScreen->window,
			  pCursorPriv->cursor);
	    dmxScreen->curCursor = pCursorPriv->cursor;
	}
	dmxMoveCursor(pScreen, x, y);
    } else {
	XDefineCursor(dmxScreen->display, dmxScreen->window,
		      dmxScreen->noCursor);
	dmxScreen->curCursor = (Cursor)0;
    }
    XSync(dmxScreen->display, False);
}

miPointerSpriteFuncRec dmxPointerSpriteFuncs =
{
    dmxRealizeCursor,
    dmxUnrealizeCursor,
    dmxSetCursor,
    dmxMoveCursor,
};
