/* $XFree86$ */
/*
 * Copyright 2001 Red Hat Inc., Durham, North Carolina.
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

#include <sys/time.h>
#include <unistd.h>

#include "globals.h"

#include "dmx.h"
#include "dmxinput.h"
#include "dmxscrinit.h"
#include "dmxcursor.h"
#include "dmxconsole.h"

#include "dixstruct.h"
#include "panoramiXsrv.h"

int             dmxNumScreens;
DMXScreenInfo   *dmxScreens;

char            **dmxDisplays      = NULL;
int             dmxNumDisplays     = 0;

Display         *dmxConsoleDisplay = NULL;
InputSourceType dmxInputSource     = DEFAULT_INPUT_SOURCE;
int             dmxInputScreen     = 0;
InputRec        dmxInputRec;

static char     *consoleName       = NULL;
static char     *inputName         = NULL;

extern char     *ConnectionInfo;
extern int      connBlockScreenStart;

static void dmxPrintScreenInfo(DMXScreenInfo *dmxScreen)
{
    XWindowAttributes attribs;
    int               ndepths = 0, *depths = NULL;
    int               i;
    Display           *dpy   = dmxScreen->display;
    Screen            *s     = DefaultScreenOfDisplay(dpy);
    int               scr    = DefaultScreen(dpy);

    XGetWindowAttributes(dpy, DefaultRootWindow(dpy), &attribs);
    if (!(depths = XListDepths(dpy, scr, &ndepths))) ndepths = 0;
    
    dmxLogOutput(dmxScreen, "Name of display: %s\n", DisplayString(dpy));
    dmxLogOutput(dmxScreen, "Version number:  %d.%d\n",
                 ProtocolVersion(dpy), ProtocolRevision(dpy));
    dmxLogOutput(dmxScreen, "Vendor string:   %s\n", ServerVendor(dpy));
    if (!strstr(ServerVendor(dpy), "XFree86")) {
        dmxLogOutput(dmxScreen, "Vendor release:  %d\n", VendorRelease(dpy));
    } else {
                                /* This code based on xdpyinfo.c */
    	int v = VendorRelease(dpy);
        int major = -1, minor = -1, patch = -1, subpatch = -1;

        if (v < 336)
            major = v / 100, minor = (v / 10) % 10, patch = v % 10;
        else if (v < 3900) {
            major = v / 1000;
            minor = (v / 100) % 10;
            if (((v / 10) % 10) || (v % 10)) {
                patch = (v / 10) % 10;
                if (v % 10) subpatch = v % 10;
            }
        } else if (v < 40000000) {
            major = v / 1000;
            minor = (v / 10) % 10;
            if (v % 10) patch = v % 10;
	} else {
            major = v / 10000000;
            minor = (v / 100000) % 100;
            patch = (v / 1000) % 100;
            if (v % 1000) subpatch = v % 1000;
	}
        dmxLogOutput(dmxScreen, "Vendor release:  %d (XFree86 version: %d.%d",
                     v, major, minor);
        if (patch > 0)    dmxLogAdditional(dmxScreen, ".%d", patch);
        if (subpatch > 0) dmxLogAdditional(dmxScreen, ".%d", subpatch);
        dmxLogAdditional(dmxScreen, ")\n");
    }

    
    dmxLogOutput(dmxScreen, "Dimensions:      %dx%d pixels\n", 
                 attribs.width, attribs.height);
    dmxLogOutput(dmxScreen, "%d depths on screen %d: ", ndepths, scr);
    for (i = 0; i < ndepths; i++)
        dmxLogAdditional(dmxScreen, "%c%d", i ? ',' : ' ', depths[i]);
    dmxLogAdditional(dmxScreen, "\n");
    dmxLogOutput(dmxScreen, "Depth of root window:  %d plane%s (%d)\n",
                 attribs.depth, attribs.depth == 1 ? "" : "s",
                 DisplayPlanes(dpy, scr));
    dmxLogOutput(dmxScreen, "Number of colormaps:   %d min, %d max\n",
                 MinCmapsOfScreen(s), MaxCmapsOfScreen(s));
    dmxLogOutput(dmxScreen, "Options: backing-store %s, save-unders %s\n",
                 (DoesBackingStore (s) == NotUseful) ? "no" :
                 ((DoesBackingStore (s) == Always) ? "yes" : "when mapped"),
                 DoesSaveUnders (s) ? "yes" : "no");
}

static void dmxGetScreenAttribs(DMXScreenInfo *dmxScreen)
{
    XWindowAttributes attribs;
    Display           *dpy   = dmxScreen->display;

    XGetWindowAttributes(dpy, DefaultRootWindow(dpy), &attribs);

    dmxScreen->width  = attribs.width;
    dmxScreen->height = attribs.height;
    dmxScreen->depth  = attribs.depth; /* FIXME: verify that this works
                                        * always.  In particular, this will
                                        * work well for depth=16, will fail
                                        * because of colormap issues at
                                        * depth 8.
                                        * More work needs to be done
                                        * here. */
    switch (dmxScreen->depth) {
    case 4:  dmxScreen->bpp = 8;                break; /* FIXME? */
    case 15: dmxScreen->bpp = 16;               break;
    case 24: dmxScreen->bpp = 32;               break;
    default: dmxScreen->bpp = dmxScreen->depth; break;
    }

    dmxPrintScreenInfo(dmxScreen);
    dmxLogOutput(dmxScreen, "Using %dx%d at depth=%d, bpp=%d\n",
                 dmxScreen->width, dmxScreen->height,
                 dmxScreen->depth, dmxScreen->bpp);
    if (dmxScreen->depth != 16)
        dmxLog(dmxWarning, "Support for depth != 16 is not complete\n");
}

static void dmxGetVisualInfo(DMXScreenInfo *dmxScreen)
{
    int i;
    XVisualInfo visinfo;

    visinfo.screen = DefaultScreen(dmxScreen->display);
                                /* FIXME: this structure isn't freed */
    dmxScreen->visuals = XGetVisualInfo(dmxScreen->display,
					VisualScreenMask,
					&visinfo,
					&dmxScreen->numVisuals);

    visinfo.visualid =
	XVisualIDFromVisual(DefaultVisual(dmxScreen->display,
					  DefaultScreen(dmxScreen->display)));
    dmxScreen->defVisualIndex = 0;
    for (i = 0; i < dmxScreen->numVisuals; i++)
	if (visinfo.visualid == dmxScreen->visuals[i].visualid)
	    dmxScreen->defVisualIndex = i;

    for (i = 0; i < dmxScreen->numVisuals; i++)
        dmxLogVisual(dmxScreen, &dmxScreen->visuals[i],
                     (i == dmxScreen->defVisualIndex));

}

static void dmxGetColormaps(DMXScreenInfo *dmxScreen)
{
    int i;

    dmxScreen->numDefColormaps = dmxScreen->numVisuals;
    dmxScreen->defColormaps = xalloc(dmxScreen->numDefColormaps *
				     sizeof(*dmxScreen->defColormaps));

    for (i = 0; i < dmxScreen->numDefColormaps; i++)
	dmxScreen->defColormaps[i] =
	    XCreateColormap(dmxScreen->display,
			    DefaultRootWindow(dmxScreen->display),
			    dmxScreen->visuals[i].visual,
			    AllocNone);

    dmxScreen->blackPixel = BlackPixel(dmxScreen->display,
				       DefaultScreen(dmxScreen->display));
    dmxScreen->whitePixel = WhitePixel(dmxScreen->display,
				       DefaultScreen(dmxScreen->display));
}

static void dmxGetPixmapFormats(DMXScreenInfo *dmxScreen)
{
    dmxScreen->depths =
	XListDepths(dmxScreen->display, DefaultScreen(dmxScreen->display),
		    &dmxScreen->numDepths);

    dmxScreen->pixmapFormats =
	XListPixmapFormats(dmxScreen->display, &dmxScreen->numPixmapFormats);
}

static Bool dmxSetPixmapFormats(ScreenInfo *pScreenInfo,
				DMXScreenInfo *dmxScreen)
{
    PixmapFormatRec *format;
    int              i, j;

    pScreenInfo->imageByteOrder = ImageByteOrder(dmxScreen->display);
    pScreenInfo->bitmapScanlineUnit = BitmapUnit(dmxScreen->display);
    pScreenInfo->bitmapScanlinePad = BitmapPad(dmxScreen->display);
    pScreenInfo->bitmapBitOrder = BitmapBitOrder(dmxScreen->display);

    pScreenInfo->numPixmapFormats = 0;
    for (i = 0; i < dmxScreen->numPixmapFormats; i++) 
	for (j = 0; j < dmxScreen->numDepths; j++)
	    if ((dmxScreen->pixmapFormats[i].depth == 1) ||
		(dmxScreen->pixmapFormats[i].depth == dmxScreen->depths[j])) {
		format = &pScreenInfo->formats[pScreenInfo->numPixmapFormats];

		format->depth =
		    dmxScreen->pixmapFormats[i].depth;
		format->bitsPerPixel =
		    dmxScreen->pixmapFormats[i].bits_per_pixel;
		format->scanlinePad =
		    dmxScreen->pixmapFormats[i].scanline_pad;

		pScreenInfo->numPixmapFormats++;
		break;
	    }

    return TRUE;
}

static void dmxDisplayInit(ScreenInfo *pScreenInfo, DMXScreenInfo *dmxScreen,
		    int argc, char *charv[])
{
    dmxScreen->display = XOpenDisplay(dmxScreen->name);

    if (!dmxScreen->display)
	dmxLog(dmxFatal,
               "Unable to open display \"%s\".\n",
               XDisplayName(dmxScreen->name));

    dmxGetScreenAttribs(dmxScreen);
    dmxGetVisualInfo(dmxScreen);
    dmxGetColormaps(dmxScreen);
    dmxGetPixmapFormats(dmxScreen);
}

static void dmxDisplayClose(DMXScreenInfo *dmxScreen)
{
    if (!dmxScreen->display)
	return;

    XCloseDisplay(dmxScreen->display);
}

static void dmxConnectionBlockCallback(void)
{
    xWindowRoot *root   = (xWindowRoot *)(ConnectionInfo+connBlockScreenStart);
    int         offset  = connBlockScreenStart + sizeof(xWindowRoot);
    int         i;
    
    for (i = 0; i < root->nDepths; i++) {
        xDepth      *depth  = (xDepth *)(ConnectionInfo + offset);
        int         voffset = offset + sizeof(xDepth);
        xVisualType *visual = (xVisualType *)(ConnectionInfo + voffset);
        int         j;
        
        dmxLog(dmxInfo, "%d visuals at depth %d\n",
               depth->nVisuals, depth->depth);
        for (j = 0; j < depth->nVisuals; j++, visual++) {
            XVisualInfo vi;
            
            vi.visual        = NULL;
            vi.visualid      = visual->visualID;
            vi.screen        = 0;
            vi.depth         = depth->depth;
            vi.class         = visual->class;
            vi.red_mask      = visual->redMask;
            vi.green_mask    = visual->greenMask;
            vi.blue_mask     = visual->blueMask;
            vi.colormap_size = visual->colormapEntries;
            vi.bits_per_rgb  = visual->bitsPerRGB;
            dmxLogVisual(NULL, &vi, 0);
        }
        offset = voffset + depth->nVisuals * sizeof(xVisualType);
    }
}


void InitOutput(ScreenInfo *pScreenInfo, int argc, char *argv[])
{
    int i;

    /* Parse config file to determine the screens to which we need to
       connect.  Next, connect to each of them in sequence.  Until then,
       we will simply connect to the default display (of which there is
       only one, of course). */

    /* dmxDisplays and dmxNumDisplays will be initialised if one or more
       -display command line options were specified.  Otherwise, assume
       just one display -- the default display. */
    
    if (dmxNumDisplays == 0) {
	dmxNumDisplays = 1;
	dmxDisplays = malloc(sizeof(char *));
	if (!dmxDisplays) 
            dmxLog(dmxFatal, "InitOutput: malloc failed\n");
	dmxDisplays[0] = NULL;
    }

    dmxNumScreens = dmxNumDisplays;
    dmxScreens = xnfalloc(dmxNumDisplays * sizeof(*dmxScreens));

    for (i = 0; i < dmxNumScreens; i++) {
	dmxScreens[i].index = i;
	dmxScreens[i].name = dmxDisplays[i];
	dmxDisplayInit(pScreenInfo, &dmxScreens[i], argc, argv);
    }

    /* Register a Xinerama callback which will run from within
     * PanoramiXCreateConnection Block.  We can use the callback to
     * determine if Xinerama is loaded and to check the visuals
     * determined by PanoramiXConsolidate. */
    XineramaRegisterConnectionBlockCallback(dmxConnectionBlockCallback);


    /* Since we only have a single screen thus far, we only need to set
       the pixmap formats to match that screen. */
    if (!dmxSetPixmapFormats(pScreenInfo, &dmxScreens[0]))
	return;

    /*
     * XXX Might want to install a signal handler to allow cleaning up after
     * unexpected signals.  The DIX/OS layer already handles SIGINT and
     * SIGTERM, so everything is OK for expected signals.
     */

    for (i = 0; i < dmxNumScreens; i++)
	AddScreen(dmxScreenInit, argc, argv);

    /*
     * Position the screen origins.  Assume for now that they are in a single
     * row with the lowest number screen at the left.
     */
    dmxScreens[0].where = PosAbsolute;
    dmxScreens[0].whereX = 0;
    dmxScreens[0].whereY = 0;
    for (i = 1; i < dmxNumScreens; i++) {
	dmxScreens[i].where = PosRightOf;
	dmxScreens[i].whereRefScreen = i - 1;
    }
    dmxInitOrigins();
    if (consoleName && dmxOpenConsole(consoleName)) {
	/* Default to taking input from the console when it's enabled. */
	dmxInputSource = InputFromConsole;
    }

    /*
     * Override the defaults for the input source if inputName is set.
     */
    if (inputName) {
	Bool match = FALSE;

	if (consoleName &&
	    (!strcmp(inputName, "console") ||
	     !strcmp(inputName, consoleName))) {
	    dmxInputSource = InputFromConsole;
	    match = TRUE;
	} else if (!strcmp(inputName, "dummy")) {
	    dmxInputSource = InputFromDummy;
	    match = TRUE;
	} else {
	    for (i = 0; i < dmxNumScreens; i++) {
		if (!strcmp(inputName, dmxScreens[i].name)) {
		    dmxInputSource = InputFromBackEnd;
		    dmxInputScreen = i;
		    match = TRUE;
		    break;
		}
	    }
	}
	if (!match) {
	    dmxLog(dmxWarning, "Can't find a matching input source \"%s\"\n",
		   inputName);
	}
    }
}

void AbortDDX(void)
{
    int i;

    for (i = 0; i < dmxNumScreens; i++)
	dmxDisplayClose(&dmxScreens[i]);
}

void ddxGiveUp(void)
{
    AbortDDX();
}

void OsVendorInit(void)
{
    return;
}

void OsVendorFatalError(void)
{
    return;
}

/* Process our command line arguments. */
int
ddxProcessArgument(int argc, char *argv[], int i)
{
    /*
     * Note: can't use xalloc/xfree here because OsInit() hasn't been called
     * yet.  Use malloc/free instead.
     */

    if (!strcmp(argv[i], "-display")) {
	if (++i < argc) {
	    dmxNumDisplays++;
	    dmxDisplays = realloc(dmxDisplays, dmxNumDisplays * sizeof(char *));
	    if (!dmxDisplays)
		dmxLog(dmxFatal, "ddxProcessArgument: realloc failed\n");
	    dmxDisplays[dmxNumDisplays - 1] = argv[i];
	    return 2;
	}
    } else if (!strcmp(argv[i], "-console")) {
	if (++i < argc) {
	    consoleName = argv[i];
	    return 2;
	}
    } else if (!strcmp(argv[i], "-inputfrom")) {
	if (++i < argc) {
	    inputName = argv[i];
	    return 2;
	}
    }
    return 0;
}

void ddxUseMsg(void)
{
    ErrorF("\n\nDevice Dependent Usage:\n");
    ErrorF("-display string      specify the back end display(s)\n");
    ErrorF("-console string      specify the console display\n");
    ErrorF("-inputfrom string    specify input source\n");
    ErrorF("\n");
}

CARD32
GetTimeInMillis()
{
    struct timeval  tp;

    gettimeofday(&tp, 0);
    return(tp.tv_sec * 1000) + (tp.tv_usec / 1000);
}
