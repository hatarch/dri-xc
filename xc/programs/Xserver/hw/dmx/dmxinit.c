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

#include <sys/time.h>
#include <unistd.h>

#include "globals.h"

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxscrinit.h"
#include "dmxcursor.h"
#include "dmxconfigfile.h"
#include "dmxcb.h"

#include "dixstruct.h"
#include "panoramiXsrv.h"

/* Global variables available to all Xserver/hw/dmx routines. */
int             dmxNumScreens;
DMXScreenInfo  *dmxScreens;

int             dmxNumInputs;
DMXInputInfo   *dmxInputs;

int             dmxShadowFB = FALSE;

XErrorEvent     dmxLastErrorEvent;
Bool            dmxErrorOccurred = FALSE;

/* dmxErrorHandler catches errors that occur when calling one of the
 * back-end servers. */
static int dmxErrorHandler(Display *dpy, XErrorEvent *ev)
{
#define DMX_ERROR_BUF_SIZE 256
    char  buf[DMX_ERROR_BUF_SIZE];

    dmxErrorOccurred  = TRUE;
    dmxLastErrorEvent = *ev;

    XGetErrorText(dpy, ev->error_code, buf, DMX_ERROR_BUF_SIZE);
    dmxLog(dmxWarning, "dmxErrorHandler: %s\n", buf);

    return 0;
}

/* dmxAddInputName adds a display name to the dmxScreens
 * structure. Note: can't use xalloc/xfree here because OsInit() hasn't
 * been called yet.  Use malloc/free instead.  See also
 * dmxConfigCopyFromDisplay and dmxConfigCopyFromWall which also add
 * displays. */

static void dmxAddDisplayName(const char *name)
{
    DMXScreenInfo *dmxScreen;
    
    if (!(dmxScreens = realloc(dmxScreens,
                               (dmxNumScreens+1) * sizeof(*dmxScreens))))
        dmxLog(dmxFatal,
               "dmxAddDisplayName: realloc failed for screen %d (%s)\n",
               dmxNumScreens, name);
    
    dmxScreen = &dmxScreens[dmxNumScreens];
    memset(dmxScreen, 0, sizeof(*dmxScreen));
    dmxScreen->name  = name;
    dmxScreen->index = dmxNumScreens;
    dmxScreen->where = PosNone;
    ++dmxNumScreens;
}

/* dmxAddInputName adds a display name to the dmxInputs structure. Note:
 * can't use xalloc/xfree here because OsInit() hasn't been called yet.
 * Use malloc/free instead. Note also that some names are special:
 * "dummy", "console". */

static void dmxAddInputName(const char *name)
{
    DMXInputInfo *dmxInput;

    if (!(dmxInputs = realloc(dmxInputs,
                              (dmxNumInputs+1) * sizeof(*dmxInputs))))
        dmxLog(dmxFatal,
               "dmxAddInputName: realloc failed for input %d (%s)\n",
               dmxNumInputs, name);

    dmxInput = &dmxInputs[dmxNumInputs];
    memset(dmxInput, 0, sizeof(*dmxInput));
    dmxInput->name  = name;
    dmxInput->index = dmxNumInputs;
    ++dmxNumInputs;
}

static void dmxOpenDisplay(DMXScreenInfo *dmxScreen)
{
    if (!(dmxScreen->display = XOpenDisplay(dmxScreen->name)))
	dmxLog(dmxFatal,
               "dmxOpenDisplay: Unable to open display %s\n",
               dmxScreen->name);
}

static void dmxSetErrorHandler(DMXScreenInfo *dmxScreen)
{
    XSetErrorHandler(dmxErrorHandler);
}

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
    dmxLogOutput(dmxScreen, "Window Manager running: %s\n",
		 (dmxScreen->WMRunningOnBE) ? "yes" : "no");

    if (dmxScreen->WMRunningOnBE) {
	dmxLogOutputWarning(dmxScreen,
			    "Window manager running "
			    "-- colormaps not supported\n");
    }
}

static void dmxGetScreenAttribs(DMXScreenInfo *dmxScreen)
{
    XWindowAttributes attribs;
    Display           *dpy   = dmxScreen->display;

    XGetWindowAttributes(dpy, DefaultRootWindow(dpy), &attribs);

    if ((dmxScreen->width && dmxScreen->width != attribs.width)
        || (dmxScreen->height && dmxScreen->height != attribs.height)) {
        dmxLogOutputWarning(dmxScreen,
                            "Mismatched dimensions:"
                            " config file = %d %d; actual = %d %d\n",
                            dmxScreen->width, dmxScreen->height,
                            attribs.width, attribs.height);
    }

    dmxScreen->width  = attribs.width;
    dmxScreen->height = attribs.height;
    dmxScreen->depth  = attribs.depth; /* FIXME: verify that this works
                                        * always.  In particular, this will
                                        * work well for depth=16, will fail
                                        * because of colormap issues at
                                        * depth 8.
                                        * More work needs to be done
                                        * here. */

    if (dmxScreen->depth <= 8)       dmxScreen->bpp = 8;
    else if (dmxScreen->depth <= 16) dmxScreen->bpp = 16;
    else                             dmxScreen->bpp = 32;

    dmxPrintScreenInfo(dmxScreen);
    dmxLogOutput(dmxScreen, "Using %dx%d at depth=%d, bpp=%d\n",
                 dmxScreen->width, dmxScreen->height,
                 dmxScreen->depth, dmxScreen->bpp);
    if (dmxScreen->depth != 16)
        dmxLogOutputWarning(dmxScreen,
                            "Support for depth != 16 is not complete\n");
}

static void dmxGetVisualInfo(DMXScreenInfo *dmxScreen)
{
    int i;
    XVisualInfo visinfo;

    visinfo.screen = DefaultScreen(dmxScreen->display);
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

static void dmxCheckForWM(DMXScreenInfo *dmxScreen)
{
    Status status;
    XWindowAttributes xwa;

    status = XGetWindowAttributes(dmxScreen->display,
				  DefaultRootWindow(dmxScreen->display),
				  &xwa);
    dmxScreen->WMRunningOnBE =
	(status &&
	 ((xwa.all_event_masks & SubstructureRedirectMask) ||
	  (xwa.all_event_masks & SubstructureNotifyMask)));
}

static void dmxDisplayInit(ScreenInfo *pScreenInfo, DMXScreenInfo *dmxScreen,
		    int argc, char *charv[])
{
    dmxOpenDisplay(dmxScreen);
    dmxSetErrorHandler(dmxScreen);
    dmxCheckForWM(dmxScreen);
    dmxGetScreenAttribs(dmxScreen);
    dmxGetVisualInfo(dmxScreen);
    dmxGetColormaps(dmxScreen);
    dmxGetPixmapFormats(dmxScreen);
}

void InitOutput(ScreenInfo *pScreenInfo, int argc, char *argv[])
{
    int                  i;
    static unsigned long dmxGeneration = 0;

    if (dmxGeneration != serverGeneration) {
        dmxGeneration = serverGeneration;
        dmxLog(dmxInfo, "Generation %lu\n", dmxGeneration);
    }

    /* ddxProcessArgument has been called at this point, but any data
     * from the configuration file has not been applied.  Do so, and be
     * sure we have at least one back-end display. */
    dmxConfigConfigure();
    if (!dmxNumScreens)
        dmxLog(dmxFatal, "InitOutput: no back-end displays found\n");
    
    /* Open each display and gather information about it. */
    for (i = 0; i < dmxNumScreens; i++)
	dmxDisplayInit(pScreenInfo, &dmxScreens[i], argc, argv);

    /* Register a Xinerama callback which will run from within
     * PanoramiXCreateConnectionBlock.  We can use the callback to
     * determine if Xinerama is loaded and to check the visuals
     * determined by PanoramiXConsolidate. */
    XineramaRegisterConnectionBlockCallback(dmxConnectionBlockCallback);

    /* Since we only have a single screen thus far, we only need to set
       the pixmap formats to match that screen.  FIXME: this isn't true.*/
    if (!dmxSetPixmapFormats(pScreenInfo, &dmxScreens[0])) return;

    /* FIXME: Might want to install a signal handler to allow cleaning
     * up after unexpected signals.  The DIX/OS layer already handles
     * SIGINT and SIGTERM, so everything is OK for expected signals.
     */

    /* Tell dix layer about the backend displays */
    for (i = 0; i < dmxNumScreens; i++) AddScreen(dmxScreenInit, argc, argv);

    /* Compute origin and edge information. */
    dmxInitOrigins();

    /* If no input, use first backend display or dummy. */
    if (!dmxNumInputs) {
        if (dmxNumScreens) dmxAddInputName(dmxScreens[0].name);
        else               dmxAddInputName("dummy");
    }

    dmxLog(dmxInfo, "Shadow framebuffer support %s\n",
	   dmxShadowFB ? "enabled" : "disabled");

}

void AbortDDX(void)
{
    int i;

    for (i=0; i < dmxNumScreens; i++) {
        DMXScreenInfo *dmxScreen = &dmxScreens[i];
        
        if (dmxScreen->display) XCloseDisplay(dmxScreen->display);
        dmxScreen->display = NULL;
    }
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
int ddxProcessArgument(int argc, char *argv[], int i)
{
    if (!strcmp(argv[i], "-display")) {
	if (++i < argc) dmxAddDisplayName(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-inputfrom")) {
	if (++i < argc) dmxAddInputName(argv[i]);
        return 2;
#if 0
    } else if (!strcmp(argv[i], "-console")) {
        dmxLog(dmxFatal,
               "-console has been deprecated, use -inputfrom instead\n");
        ++i;
        return 2;
#endif
    } else if (!strcmp(argv[i], "-noshadowfb")) {
        dmxLog(dmxWarning,
               "-noshadowfb has been deprecated "
	       "since it is now the default\n");
	dmxShadowFB = FALSE;
	return 1;
    } else if (!strcmp(argv[i], "-shadowfb")) {
	dmxShadowFB = TRUE;
	return 1;
    } else if (!strcmp(argv[i], "-configfile")) {
        if (++i < argc) dmxConfigReadFile(argv[i], 0);
        return 2;
    } else if (!strcmp(argv[i], "-config")) {
        if (++i < argc) dmxConfigSelect(argv[i]);
        return 2;
    }
    return 0;
}

void ddxUseMsg(void)
{
    ErrorF("\n\nDevice Dependent Usage:\n");
    ErrorF("-display string      Specify the back-end display(s)\n");
    ErrorF("-inputfrom string    Specify input source\n");
    ErrorF("-shadowfb            Enable shadow frame buffer\n");
    ErrorF("-configfile file     Read from a configuration file\n");
    ErrorF("-config config       Select a specific configuration\n");
    ErrorF("\n");
    ErrorF("    If the -inputfrom string matches a -display string, then\n"
           "    input is taken from that backend display.\n\n");
    ErrorF("    Otherwise, if the -inputfrom string specifies another X\n"
           "    display, then a console window will be created on that\n"
           "    display.\n\n");
    ErrorF("    -inputfrom dummy specifies no input.\n");
    ErrorF("    -inputfrom local specifies the use of a raw keyboard and\n"
           "    mouse:\n"
           "        -inputfrom local,kbd,ps2 will use a ps2 mouse\n"
           "        -inputfrom local,kbd,ms  will use a serial mouse\n\n");
    ErrorF("    Special Keys:\n");
    ErrorF("        Ctrl-Alt-g    Server grab/ungrab (console only)\n");
    ErrorF("        Ctrl-Alt-f    Fine (1-pixel) mouse mode (console only)\n");
    ErrorF("        Ctrl-Alt-q    Quit\n");
    ErrorF("        Ctrl-Alt-F*   Switch to VC (local only)\n");
}

CARD32 GetTimeInMillis(void)
{
    struct timeval  tp;

    gettimeofday(&tp, 0);
    return tp.tv_sec * 1000 + tp.tv_usec / 1000;
}
