/* $XFree86$ */

#include "dmx.h"
#include "dmxshadow.h"
#include "dmxscrinit.h"

#include "fb.h"
#include "mipointer.h"
#include "micmap.h"

extern Bool dmxCloseScreen(int index, ScreenPtr pScreen);
static Bool dmxSaveScreen(ScreenPtr pScreen, int what);

static Bool dmxCursorOffScreen(ScreenPtr *ppScreen, int *x, int *y)
{
    return FALSE;
}

static void dmxCrossScreen(ScreenPtr pScreen, Bool entering)
{
}

static miPointerScreenFuncRec dmxPointerCursorFuncs =
{
    dmxCursorOffScreen,
    dmxCrossScreen,
    miPointerWarpCursor
};

Bool dmxScreenInit(int index, ScreenPtr pScreen, int argc, char *argv[])
{
    XSetWindowAttributes attribs;
    XGCValues gcvals;
    unsigned long mask;
    int i, j;
    DMXScreenInfo *dmxScreen = &dmxScreens[index];

    dmxScreen->shadow = shadowAlloc(dmxScreen->width,
				    dmxScreen->height,
				    dmxScreen->bpp);

    /*
     * Initalise the visual types.  miSetVisualTypesAndMasks() requires
     * that all of the types for each depth be collected together.  It's
     * intended for slightly different usage to what we would like here.
     * Maybe a miAddVisualTypeAndMask() function will be added to make
     * things easier here.
     */
    for (i = 0; i < dmxScreen->numDepths; i++) {
	int depth;
	int visuals = 0;
	int bitsPerRgb = 0;
	int preferredClass = -1;
	Pixel redMask = 0, greenMask = 0, blueMask = 0;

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
		 dmxScreen->shadow,
		 dmxScreen->width,
		 dmxScreen->height,
		 75, 75,
		 dmxScreen->width,
		 dmxScreen->bpp);
    fbPictureInit(pScreen, 0, 0);

    if (!shadowInit(pScreen, dmxShadowUpdateProc, NULL))
	return FALSE;

    miInitializeBackingStore(pScreen);

    miDCInitialize(pScreen, &dmxPointerCursorFuncs);

    pScreen->mmWidth = DisplayWidthMM(dmxScreen->display, 
				      DefaultScreen(dmxScreen->display));
    pScreen->mmHeight = DisplayHeightMM(dmxScreen->display, 
					DefaultScreen(dmxScreen->display));

    pScreen->whitePixel = dmxScreen->whitePixel;
    pScreen->blackPixel = dmxScreen->blackPixel;

    dmxScreen->CloseScreen = pScreen->CloseScreen;
    pScreen->CloseScreen = dmxCloseScreen;

    pScreen->SaveScreen = dmxSaveScreen;

    /* FIXME */
    mask = CWBackPixel | CWEventMask | CWColormap | CWOverrideRedirect;
    attribs.background_pixel = dmxScreen->whitePixel;
    attribs.event_mask = (ButtonPressMask |
			  ButtonReleaseMask |
			  PointerMotionMask |
			  EnterWindowMask |
			  LeaveWindowMask |
			  KeyPressMask |
			  KeyReleaseMask |
			  FocusChangeMask |
			  KeymapStateMask);
    attribs.colormap = dmxScreen->defColormaps[0];
    attribs.override_redirect = TRUE;
    
    dmxScreen->window =
	XCreateWindow(dmxScreen->display, 
		      DefaultRootWindow(dmxScreen->display),
		      0,
		      0,
		      dmxScreen->width,
		      dmxScreen->height,
		      0,
		      pScreen->rootDepth,
		      InputOutput,
		      dmxScreen->visuals[dmxScreen->defVisualIndex].visual,
		      mask,
		      &attribs);

    XMapWindow(dmxScreen->display, dmxScreen->window);

    mask = (GCFunction |
	    GCPlaneMask |
	    GCClipMask);
    gcvals.function = GXcopy;
    gcvals.plane_mask = AllPlanes;
    gcvals.clip_mask = None;

    dmxScreen->gc = XCreateGC(dmxScreen->display,
			      dmxScreen->window,
			      mask, &gcvals);

    dmxScreen->image =
	XCreateImage(dmxScreen->display,
		     dmxScreen->visuals[dmxScreen->defVisualIndex].visual,
		     dmxScreen->bpp, /* FIXME: this should be depth */
		     ZPixmap,
		     0,
		     (char *)dmxScreen->shadow,
		     dmxScreen->width, dmxScreen->height,
		     dmxScreen->bpp,
		     PixmapBytePad(dmxScreen->width, dmxScreen->bpp));

    if (!fbCreateDefColormap(pScreen))
	return FALSE;

    return TRUE;
}

Bool dmxCloseScreen(int index, ScreenPtr pScreen)
{
    /*
      If xnestDoFullGeneration all x resources will be destroyed upon closing
      the display connection.  There is no need to generate extra protocol.
    */

    return TRUE;
}

static Bool
dmxSaveScreen(ScreenPtr pScreen, int what)
{
    /* Returning FALSE results in a higher level fallback being used. */
    return FALSE;
}

