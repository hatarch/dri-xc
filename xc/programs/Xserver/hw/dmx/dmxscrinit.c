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
 *   David H. Dawes <dawes@xfree86.org>
 *
 */

#include "dmx.h"
#include "dmxsync.h"
#include "dmxshadow.h"
#include "dmxscrinit.h"
#include "dmxcursor.h"
#include "dmxgc.h"
#include "dmxgcops.h"
#include "dmxwindow.h"
#include "dmxpixmap.h"
#include "dmxfont.h"
#include "dmxcmap.h"
#include "dmxprop.h"

#ifdef RENDER
#include "dmxpict.h"
#endif

#include "fb.h"
#include "mipointer.h"
#include "micmap.h"

extern Bool dmxCloseScreen(int index, ScreenPtr pScreen);
static Bool dmxSaveScreen(ScreenPtr pScreen, int what);

static int dmxGeneration;
static int dmxCursorGeneration[MAXSCREENS];

int dmxGCPrivateIndex;
int dmxWinPrivateIndex;
#ifdef PIXPRIV
int dmxPixPrivateIndex;
#endif
int dmxFontPrivateIndex;
int dmxScreenPrivateIndex;
int dmxColormapPrivateIndex;
#ifdef RENDER
int dmxPictPrivateIndex;
int dmxGlyphSetPrivateIndex;
#endif

Bool dmxScreenInit(int index, ScreenPtr pScreen, int argc, char *argv[])
{
    XSetWindowAttributes  attribs;
    XGCValues             gcvals;
    unsigned long         mask;
    int                   i, j;
    DMXScreenInfo        *dmxScreen = &dmxScreens[index];
    int			  interval, preferBlanking, allowExposures;

    if (dmxGeneration != serverGeneration) {
#ifdef RENDER
	/* Allocate picture private index */
	dmxPictPrivateIndex = AllocatePicturePrivateIndex();
	if (dmxPictPrivateIndex == -1)
	    return FALSE;

	/* Allocate glyph set private index */
	dmxGlyphSetPrivateIndex = AllocateGlyphSetPrivateIndex();
	if (dmxGlyphSetPrivateIndex == -1)
	    return FALSE;
#endif

	/* Allocate GC private index */
	dmxGCPrivateIndex = AllocateGCPrivateIndex();
	if (dmxGCPrivateIndex == -1)
	    return FALSE;

	/* Allocate window private index */
	dmxWinPrivateIndex = AllocateWindowPrivateIndex();
	if (dmxWinPrivateIndex == -1)
	    return FALSE;

#ifdef PIXPRIV
	/* Allocate pixmap private index */
	dmxPixPrivateIndex = AllocatePixmapPrivateIndex();
	if (dmxPixPrivateIndex == -1)
	    return FALSE;
#else
#error Must define PIXPRIV to compile DMX X server
#endif

	/* Allocate font private index */
	dmxFontPrivateIndex = AllocateFontPrivateIndex();
	if (dmxFontPrivateIndex == -1)
	    return FALSE;

        /* Allocate screen private index */
        dmxScreenPrivateIndex = AllocateScreenPrivateIndex();
        if (dmxScreenPrivateIndex == -1)
            return FALSE;

	dmxGeneration = serverGeneration;
    }

    if (dmxShadowFB) {
	dmxScreen->shadow = shadowAlloc(dmxScreen->width,
					dmxScreen->height,
					dmxScreen->bpp);
    } else {
	if (!dmxInitGC(pScreen)) return FALSE;
	if (!dmxInitWindow(pScreen)) return FALSE;
	if (!dmxInitPixmap(pScreen)) return FALSE;
    }

    /*
     * Initalise the visual types.  miSetVisualTypesAndMasks() requires
     * that all of the types for each depth be collected together.  It's
     * intended for slightly different usage to what we would like here.
     * Maybe a miAddVisualTypeAndMask() function will be added to make
     * things easier here.
     */
    for (i = 0; i < dmxScreen->numDepths; i++) {
	int    depth;
	int    visuals        = 0;
	int    bitsPerRgb     = 0;
	int    preferredClass = -1;
	Pixel  redMask        = 0;
	Pixel  greenMask      = 0;
	Pixel  blueMask       = 0;

	depth = dmxScreen->depths[i];
	for (j = 0; j < dmxScreen->numVisuals; j++) {
	    XVisualInfo *vi;

	    vi = &dmxScreen->visuals[j];
	    if (vi->depth == depth) {
		/* Assume the masks are all the same. */
		visuals |= (1 << vi->class);
		bitsPerRgb = vi->bits_per_rgb;
		redMask = vi->red_mask;
		greenMask = vi->green_mask;
		blueMask = vi->blue_mask;
		if (j == dmxScreen->defVisualIndex) {
		    preferredClass = vi->class;
		}
	    }
	}
	miSetVisualTypesAndMasks(depth, visuals, bitsPerRgb, preferredClass,
				 redMask, greenMask, blueMask);
    }

    fbScreenInit(pScreen,
		 dmxShadowFB ? dmxScreen->shadow : NULL,
		 dmxScreen->width,
		 dmxScreen->height,
		 75, 75,
		 dmxScreen->width,
		 dmxScreen->bpp);
#ifdef RENDER
    (void)dmxPictureInit(pScreen, 0, 0);
#endif

    if (dmxShadowFB && !shadowInit(pScreen, dmxShadowUpdateProc, NULL))
	return FALSE;

    miInitializeBackingStore(pScreen);

    if (dmxShadowFB) {
	miDCInitialize(pScreen, &dmxPointerCursorFuncs);
    } else {
	if (dmxCursorGeneration[index] != serverGeneration) {
	    if (!(miPointerInitialize(pScreen,
				      &dmxPointerSpriteFuncs,
				      &dmxPointerCursorFuncs,
				      FALSE)))
		return FALSE;

	    dmxCursorGeneration[index] = serverGeneration;
	}
    }

    pScreen->mmWidth = DisplayWidthMM(dmxScreen->display, 
				      DefaultScreen(dmxScreen->display));
    pScreen->mmHeight = DisplayHeightMM(dmxScreen->display, 
					DefaultScreen(dmxScreen->display));

    pScreen->whitePixel = dmxScreen->whitePixel;
    pScreen->blackPixel = dmxScreen->blackPixel;

    DMX_WRAP(CloseScreen, dmxCloseScreen, dmxScreen, pScreen);
    DMX_WRAP(SaveScreen, dmxSaveScreen, dmxScreen, pScreen);

    /* Disable the back end screen saver, and force a screen saver reset. */
    XGetScreenSaver(dmxScreen->display, &dmxScreen->savedTimeout, &interval,
		    &preferBlanking, &allowExposures);
    XSetScreenSaver(dmxScreen->display, 0, interval,
		    preferBlanking, allowExposures);
    XResetScreenSaver(dmxScreen->display);
    dmxSync(dmxScreen, False);

    /* Create root window for screen */
    mask = CWBackPixel | CWEventMask | CWColormap | CWOverrideRedirect;
    attribs.background_pixel = dmxScreen->blackPixel;
    attribs.event_mask = (KeyPressMask
                          | KeyReleaseMask
                          | ButtonPressMask
                          | ButtonReleaseMask
                          | EnterWindowMask
                          | LeaveWindowMask
                          | PointerMotionMask
                          | KeymapStateMask
                          | FocusChangeMask);
    attribs.colormap = dmxScreen->defColormaps[0];
    attribs.override_redirect = TRUE;
    
    dmxScreen->window =
	XCreateWindow(dmxScreen->display, 
		      DefaultRootWindow(dmxScreen->display),
		      dmxScreen->xoff,
		      dmxScreen->yoff,
		      dmxScreen->width,
		      dmxScreen->height,
		      0,
		      pScreen->rootDepth,
		      InputOutput,
		      dmxScreen->visuals[dmxScreen->defVisualIndex].visual,
		      mask,
		      &attribs);
    dmxPropertyWindow(dmxScreen);

    /*
     * This turns off the cursor by defining a cursor with no visible
     * components.
     */
    {
	char noCursorData[] = {0, 0, 0, 0,
			       0, 0, 0, 0};
	Pixmap pixmap;
	XColor color, tmp;

	pixmap = XCreateBitmapFromData(dmxScreen->display, dmxScreen->window,
				       noCursorData, 8, 8);
	XAllocNamedColor(dmxScreen->display, dmxScreen->defColormaps[0],
			 "black", &color, &tmp);
	dmxScreen->noCursor = XCreatePixmapCursor(dmxScreen->display,
						  pixmap, pixmap,
						  &color, &color, 0, 0);
	XDefineCursor(dmxScreen->display, dmxScreen->window,
		      dmxScreen->noCursor);

	XFreePixmap(dmxScreen->display, pixmap);
    }

    XMapWindow(dmxScreen->display, dmxScreen->window);

    mask = (GCFunction
	    | GCPlaneMask
	    | GCClipMask);
    gcvals.function = GXcopy;
    gcvals.plane_mask = AllPlanes;
    gcvals.clip_mask = None;

    dmxScreen->gc = XCreateGC(dmxScreen->display,
			      dmxScreen->window,
			      mask, &gcvals);

    if (dmxShadowFB) {
	dmxScreen->image =
	    XCreateImage(dmxScreen->display,
			 dmxScreen->visuals[dmxScreen->defVisualIndex].visual,
			 dmxScreen->depth,
			 ZPixmap,
			 0,
			 (char *)dmxScreen->shadow,
			 dmxScreen->width, dmxScreen->height,
			 dmxScreen->bpp,
			 PixmapBytePad(dmxScreen->width, dmxScreen->bpp));
    } else {
	/* Wrap GC functions */
	DMX_WRAP(CreateGC, dmxCreateGC, dmxScreen, pScreen);

	/* Wrap Window functions */
	DMX_WRAP(CreateWindow, dmxCreateWindow, dmxScreen, pScreen);
	DMX_WRAP(DestroyWindow, dmxDestroyWindow, dmxScreen, pScreen);
	DMX_WRAP(PositionWindow, dmxPositionWindow, dmxScreen, pScreen);
	DMX_WRAP(ChangeWindowAttributes, dmxChangeWindowAttributes, dmxScreen,
		 pScreen);
	DMX_WRAP(RealizeWindow, dmxRealizeWindow, dmxScreen, pScreen);
	DMX_WRAP(UnrealizeWindow, dmxUnrealizeWindow, dmxScreen, pScreen);
	DMX_WRAP(RestackWindow, dmxRestackWindow, dmxScreen, pScreen);
	DMX_WRAP(WindowExposures, dmxWindowExposures, dmxScreen, pScreen);
	DMX_WRAP(PaintWindowBackground, dmxPaintWindowBackground, dmxScreen,
		 pScreen);
	DMX_WRAP(PaintWindowBorder, dmxPaintWindowBorder, dmxScreen, pScreen);
	DMX_WRAP(CopyWindow, dmxCopyWindow, dmxScreen, pScreen);

	DMX_WRAP(ResizeWindow, dmxResizeWindow, dmxScreen, pScreen);
	DMX_WRAP(ReparentWindow, dmxReparentWindow, dmxScreen, pScreen);

	DMX_WRAP(ChangeBorderWidth, dmxChangeBorderWidth, dmxScreen, pScreen);

	/* Wrap Image functions */
	DMX_WRAP(GetImage, dmxGetImage, dmxScreen, pScreen);
	DMX_WRAP(GetSpans, dmxGetSpans, dmxScreen, pScreen);

	/* Wrap Pixmap functions */
	DMX_WRAP(CreatePixmap, dmxCreatePixmap, dmxScreen, pScreen);
	DMX_WRAP(DestroyPixmap, dmxDestroyPixmap, dmxScreen, pScreen);
	DMX_WRAP(BitmapToRegion, dmxBitmapToRegion, dmxScreen, pScreen);

	/* Wrap Font functions */
	DMX_WRAP(RealizeFont, dmxRealizeFont, dmxScreen, pScreen);
	DMX_WRAP(UnrealizeFont, dmxUnrealizeFont, dmxScreen, pScreen);

	/* Wrap Colormap functions */
	DMX_WRAP(CreateColormap, dmxCreateColormap, dmxScreen, pScreen);
	DMX_WRAP(DestroyColormap, dmxDestroyColormap, dmxScreen, pScreen);
	DMX_WRAP(InstallColormap, dmxInstallColormap, dmxScreen, pScreen);
	DMX_WRAP(StoreColors, dmxStoreColors, dmxScreen, pScreen);

#ifdef SHAPE
	/* Wrap Shape functions */
	DMX_WRAP(SetShape, dmxSetShape, dmxScreen, pScreen);
#endif

	/* Create default drawables (used during GC creation) */
	for (i = 0; i < dmxScreen->numPixmapFormats; i++) 
	    for (j = 0; j < dmxScreen->numDepths; j++)
		if ((dmxScreen->pixmapFormats[i].depth == 1) ||
		    (dmxScreen->pixmapFormats[i].depth ==
		     dmxScreen->depths[j])) {
		    dmxScreen->defDrawables[i] = (Drawable)
			XCreatePixmap(dmxScreen->display, dmxScreen->window,
				      1, 1, dmxScreen->pixmapFormats[i].depth);
		    break;
		}
    }

    if (!dmxCreateDefColormap(pScreen))
	return FALSE;

    return TRUE;
}

Bool dmxCloseScreen(int index, ScreenPtr pScreen)
{
    DMXScreenInfo *dmxScreen = &dmxScreens[index];
    int            timeout, interval, preferBlanking, allowExposures;
    int            i;

    /* Reset the proc vectors */
    if (index == 0) {
#ifdef RENDER
	dmxResetRender();
#endif
	dmxResetFonts();
    }

    /* Restore the back end screen saver state. */
    XGetScreenSaver(dmxScreen->display, &timeout, &interval,
		    &preferBlanking, &allowExposures);
    XSetScreenSaver(dmxScreen->display, dmxScreen->savedTimeout, interval,
		    preferBlanking, allowExposures);
    dmxSync(dmxScreen, False);

    /* Free the screen resources */
    XUnmapWindow(dmxScreen->display, dmxScreen->window);
    XDestroyWindow(dmxScreen->display, dmxScreen->window);
    XFreeCursor(dmxScreen->display, dmxScreen->noCursor);
    XFreeGC(dmxScreen->display, dmxScreen->gc);

    if (dmxShadowFB) {
	/* Free the shadow framebuffer */
	xfree(dmxScreen->shadow);
	XFree(dmxScreen->image);
    } else {
	/* Free the default drawables */
	for (i = 0; i < dmxScreen->numPixmapFormats; i++)
	    XFreePixmap(dmxScreen->display, dmxScreen->defDrawables[i]);

#ifdef SHAPE
	/* Unwrap Shape functions */
	DMX_UNWRAP(SetShape, dmxScreen, pScreen);
#endif

	/* Unwrap the pScreen functions */
	DMX_UNWRAP(CreateGC, dmxScreen, pScreen);

	DMX_UNWRAP(CreateWindow, dmxScreen, pScreen);
	DMX_UNWRAP(DestroyWindow, dmxScreen, pScreen);
	DMX_UNWRAP(PositionWindow, dmxScreen, pScreen);
	DMX_UNWRAP(ChangeWindowAttributes, dmxScreen, pScreen);
	DMX_UNWRAP(RealizeWindow, dmxScreen, pScreen);
	DMX_UNWRAP(UnrealizeWindow, dmxScreen, pScreen);
	DMX_UNWRAP(RestackWindow, dmxScreen, pScreen);
	DMX_UNWRAP(WindowExposures, dmxScreen, pScreen);
	DMX_UNWRAP(PaintWindowBackground, dmxScreen, pScreen);
	DMX_UNWRAP(PaintWindowBorder, dmxScreen, pScreen);
	DMX_UNWRAP(CopyWindow, dmxScreen, pScreen);

	DMX_UNWRAP(ResizeWindow, dmxScreen, pScreen);
	DMX_UNWRAP(ReparentWindow, dmxScreen, pScreen);

	DMX_UNWRAP(ChangeBorderWidth, dmxScreen, pScreen);

	DMX_UNWRAP(GetImage, dmxScreen, pScreen);
	DMX_UNWRAP(GetSpans, dmxScreen, pScreen);

	DMX_UNWRAP(CreatePixmap, dmxScreen, pScreen);
	DMX_UNWRAP(DestroyPixmap, dmxScreen, pScreen);
	DMX_UNWRAP(BitmapToRegion, dmxScreen, pScreen);

	DMX_UNWRAP(RealizeFont, dmxScreen, pScreen);
	DMX_UNWRAP(UnrealizeFont, dmxScreen, pScreen);

	DMX_UNWRAP(CreateColormap, dmxScreen, pScreen);
	DMX_UNWRAP(DestroyColormap, dmxScreen, pScreen);
	DMX_UNWRAP(InstallColormap, dmxScreen, pScreen);
	DMX_UNWRAP(StoreColors, dmxScreen, pScreen);
    }

    DMX_UNWRAP(SaveScreen, dmxScreen, pScreen);

    /* Free resources allocated during initialization (in dmxinit.c) */
    for (i = 0; i < dmxScreen->numDefColormaps; i++)
	XFreeColormap(dmxScreen->display, dmxScreen->defColormaps[i]);
    xfree(dmxScreen->defColormaps);

    XFree(dmxScreen->visuals);
    XFree(dmxScreen->depths);
    XFree(dmxScreen->pixmapFormats);

    dmxSync(dmxScreen, False);

    if (dmxScreen->display) {
	XCloseDisplay(dmxScreen->display);
	dmxScreen->display = NULL;
    }

    DMX_UNWRAP(CloseScreen, dmxScreen, pScreen);
    return pScreen->CloseScreen(index, pScreen);
}

static Bool
dmxSaveScreen(ScreenPtr pScreen, int what)
{
    DMXScreenInfo *dmxScreen = &dmxScreens[pScreen->myNum];

    switch (what) {
    case SCREEN_SAVER_OFF:
    case SCREEN_SAVER_FORCER:
	XResetScreenSaver(dmxScreen->display);
	dmxSync(dmxScreen, False);
	break;
    case SCREEN_SAVER_ON:
    case SCREEN_SAVER_CYCLE:
	XActivateScreenSaver(dmxScreen->display);
	dmxSync(dmxScreen, False);
	break;
    }
    return TRUE;
}

