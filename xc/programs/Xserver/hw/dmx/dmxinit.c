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

#include "globals.h"
#include "Xos.h"

#include "dmx.h"
#include "dmxsync.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxscrinit.h"
#include "dmxcursor.h"
#include "dmxfont.h"
#include "config/dmxconfig.h"
#include "dmxcb.h"
#include "dmxprop.h"
#include "dmxstat.h"
#ifdef RENDER
#include "dmxpict.h"
#endif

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

char           *dmxFontPath = NULL;

Bool            dmxOffScreenOpt = TRUE;

Bool            dmxSubdividePrimitives = TRUE;

Bool            dmxLazyWindowCreation = TRUE;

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

static void dmxOpenDisplay(DMXScreenInfo *dmxScreen)
{
    if (!(dmxScreen->display = XOpenDisplay(dmxScreen->name)))
	dmxLog(dmxFatal,
               "dmxOpenDisplay: Unable to open display %s\n",
               dmxScreen->name);
    dmxPropertyDisplay(dmxScreen);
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
        if (patch > 0)    dmxLogOutputCont(dmxScreen, ".%d", patch);
        if (subpatch > 0) dmxLogOutputCont(dmxScreen, ".%d", subpatch);
        dmxLogOutputCont(dmxScreen, ")\n");
    }

    
    dmxLogOutput(dmxScreen, "Dimensions:      %dx%d pixels\n", 
                 attribs.width, attribs.height);
    dmxLogOutput(dmxScreen, "%d depths on screen %d: ", ndepths, scr);
    for (i = 0; i < ndepths; i++)
        dmxLogOutputCont(dmxScreen, "%c%d", i ? ',' : ' ', depths[i]);
    dmxLogOutputCont(dmxScreen, "\n");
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
    XFree(depths);
}

static void dmxGetScreenAttribs(DMXScreenInfo *dmxScreen)
{
    XWindowAttributes attribs;
    Display           *dpy   = dmxScreen->display;

    XGetWindowAttributes(dpy, DefaultRootWindow(dpy), &attribs);

    dmxScreen->displayWidth  = attribs.width;
    dmxScreen->displayHeight = attribs.height;
    
                                /* Fill in missing geometry information */
    if (dmxScreen->xsign < 0) {
        if (dmxScreen->width) {
            dmxScreen->xoff   = (attribs.width - dmxScreen->width
                                 - dmxScreen->xoff);
        } else {
            dmxScreen->width  = attribs.width - dmxScreen->xoff;
            dmxScreen->xoff   = 0;
        }
    }
    if (dmxScreen->ysign < 0) {
        if (dmxScreen->height) {
            dmxScreen->yoff   = (attribs.height - dmxScreen->height
                                 - dmxScreen->yoff);
        } else {
            dmxScreen->height = attribs.height - dmxScreen->yoff;
            dmxScreen->yoff   = 0;
        }
    }
    if (!dmxScreen->width)
        dmxScreen->width  = attribs.width  - dmxScreen->xoff;
    if (!dmxScreen->height)
        dmxScreen->height = attribs.height - dmxScreen->yoff;
    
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
    dmxLogOutput(dmxScreen, "%dx%d+%d+%d on %dx%d at depth=%d, bpp=%d\n",
                 dmxScreen->width, dmxScreen->height,
                 dmxScreen->xoff, dmxScreen->yoff,
                 dmxScreen->displayWidth, dmxScreen->displayHeight,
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

static void dmxDisplayInit(ScreenInfo *pScreenInfo, DMXScreenInfo *dmxScreen)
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
        for (i = 0; i < dmxNumScreens; i++) {
            if (dmxScreens[i].display)
                dmxLog(dmxWarning, "Display \"%s\" still open\n",
                       dmxScreens[i].name);
            dmxStatFree(dmxScreens[i].stat);
            dmxScreens[i].stat = NULL;
        }
        for (i = 0; i < dmxNumInputs; i++) dmxInputFree(&dmxInputs[i]);
        if (dmxScreens) free(dmxScreens);
        if (dmxInputs)  free(dmxInputs);
        dmxScreens    = NULL;
        dmxInputs     = NULL;
        dmxNumScreens = 0;
        dmxNumInputs  = 0;
    }

    /* ddxProcessArgument has been called at this point, but any data
     * from the configuration file has not been applied.  Do so, and be
     * sure we have at least one back-end display. */
    dmxConfigConfigure();
    if (!dmxNumScreens)
        dmxLog(dmxFatal, "InitOutput: no back-end displays found\n");
    if (!dmxNumInputs)
        dmxLog(dmxInfo, "InitOutput: no inputs found\n");
    
    /* Disable lazy window creation optimization if offscreen
     * optimization is disabled */
    if (!dmxOffScreenOpt && dmxLazyWindowCreation) {
        dmxLog(dmxInfo,
	       "InitOutput: Disabling lazy window creation optimization\n");
        dmxLog(dmxInfo,
	       "            since it requires the offscreen optimization\n");
        dmxLog(dmxInfo,
	       "            to function properly.\n");
	dmxLazyWindowCreation = FALSE;
    }

    /* Open each display and gather information about it. */
    for (i = 0; i < dmxNumScreens; i++)
        dmxDisplayInit(pScreenInfo, &dmxScreens[i]);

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

    /* Compute origin information. */
    dmxInitOrigins();

    /* Compute overlap information. */
    dmxInitOverlap();

    /* Make sure there is a global width/height available */
    dmxComputeWidthHeight();

    /* FIXME: The following is temporarily placed here.  When the DMX
     * extension is available, it will be move there.
     */
    dmxInitFonts();

#ifdef RENDER
    /* Initialize the render extension */
    dmxInitRender();
#endif

    /* Initialized things that need timer hooks */
    dmxStatInit();
    dmxSyncInit();              /* Calls RegisterBlockAndWakeupHandlers */

    dmxLog(dmxInfo, "Shadow framebuffer support %s\n",
	   dmxShadowFB ? "enabled" : "disabled");
}

static void dmxSetDefaultFontPath(char *fp)
{
    if (dmxFontPath) {
	int len;

	len = strlen(dmxFontPath);
	dmxFontPath = xrealloc(dmxFontPath, len+strlen(fp)+2);
	dmxFontPath[len] = ',';
	strcpy(&dmxFontPath[len+1], fp);
    } else {
	dmxFontPath = xalloc(strlen(fp)+1);
	strcpy(dmxFontPath, fp);
    }

    defaultFontPath = dmxFontPath;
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
	if (++i < argc) dmxConfigStoreDisplay(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-inputfrom") || !strcmp(argv[i], "-input")) {
	if (++i < argc) dmxConfigStoreInput(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-xinputfrom") || !strcmp(argv[i],"-xinput")) {
        if (++i < argc) dmxConfigStoreXInput(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-noshadowfb")) {
        dmxLog(dmxWarning,
               "-noshadowfb has been deprecated "
	       "since it is now the default\n");
	dmxShadowFB = FALSE;
	return 1;
    } else if (!strcmp(argv[i], "-nomulticursor")) {
        dmxCursorNoMulti();
	return 1;
    } else if (!strcmp(argv[i], "-shadowfb")) {
	dmxShadowFB = TRUE;
	return 1;
    } else if (!strcmp(argv[i], "-configfile")) {
        if (++i < argc) dmxConfigStoreFile(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-config")) {
        if (++i < argc) dmxConfigStoreConfig(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-fontpath")) {
        if (++i < argc) dmxSetDefaultFontPath(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-stat")) {
        if ((i += 2) < argc) dmxStatActivate(argv[i-1], argv[i]);
        return 3;
    } else if (!strcmp(argv[i], "-syncbatch")) {
        if (++i < argc) dmxSyncActivate(argv[i]);
        return 2;
    } else if (!strcmp(argv[i], "-nooffscreenopt")) {
	dmxOffScreenOpt = FALSE;
        return 1;
    } else if (!strcmp(argv[i], "-nosubdivprims")) {
	dmxSubdividePrimitives = FALSE;
        return 1;
    } else if (!strcmp(argv[i], "-nowindowopt")) {
	dmxLazyWindowCreation = FALSE;
        return 1;
    } else if (!strcmp(argv[i], "-param")) {
        if ((i += 2) < argc) {
            if (!strcasecmp(argv[i-1], "xkbrules"))
                dmxConfigSetXkbRules(argv[i]);
            else if (!strcasecmp(argv[i-1], "xkbmodel"))
                dmxConfigSetXkbModel(argv[i]);
            else if (!strcasecmp(argv[i-1], "xkblayout"))
                dmxConfigSetXkbLayout(argv[i]);
            else if (!strcasecmp(argv[i-1], "xkbvariant"))
                dmxConfigSetXkbVariant(argv[i]);
            else if (!strcasecmp(argv[i-1], "xkboptions"))
                dmxConfigSetXkbOptions(argv[i]);
            else
                dmxLog(dmxWarning,
                       "-param requires: XkbRules, XkbModel, XkbLayout,"
                       " XkbVariant, or XkbOptions\n");
        }
        return 3;
    }
    return 0;
}

void ddxUseMsg(void)
{
    ErrorF("\n\nDevice Dependent Usage:\n");
    ErrorF("-display string      Specify the back-end display(s)\n");
    ErrorF("-input string        Specify input source for core device\n");
    ErrorF("-xinput string       Specify input source for XInput device\n");
    ErrorF("-shadowfb            Enable shadow frame buffer\n");
    ErrorF("-configfile file     Read from a configuration file\n");
    ErrorF("-config config       Select a specific configuration\n");
    ErrorF("-nomulticursor       Turn of multiple cursor support\n");
    ErrorF("-fontpath            Sets the default font path\n");
    ErrorF("-stat inter scrns    Print out performance statistics\n");
    ErrorF("-syncbatch inter     Set interval for XSync batching\n");
    ErrorF("-nooffscreenopt      Disable offscreen optimization\n");
    ErrorF("-nosubdivprims       Disable primitive subdivision\n");
    ErrorF("                     optimization\n");
    ErrorF("-nowindowopt         Disable lazy window creation optimization\n");
    ErrorF("-param ...           Specify configuration parameters\n");
    ErrorF("\n");
    ErrorF("    If the -input string matches a -display string, then input\n"
           "    is taken from that backend display.  (XInput cannot be taken\n"
           "    from a backend display.)\n\n");
    ErrorF("    Otherwise, if the -input or -xinput string specifies another\n"
           "    X display, then a console window will be created on that\n"
           "    display.\n\n");
    ErrorF("    -input or -xinput dummy specifies no input.\n");
    ErrorF("    -input or -xinput local specifies the use of a raw keyboard,\n"
           "    mouse, or other (extension) device:\n"
           "        -input local,kbd,ps2 will use a ps2 mouse\n"
           "        -input local,kbd,ms  will use a serial mouse\n"
           "        -input local,usb-kbd,usb-mou will use USB devices \n"
           "        -xinput local,usb-oth will use a non-mouse and\n"
           "                non-keyboard USB device with XInput\n\n");
    ErrorF("    Special Keys:\n");
    ErrorF("        Ctrl-Alt-g    Server grab/ungrab (console only)\n");
    ErrorF("        Ctrl-Alt-f    Fine (1-pixel) mouse mode (console only)\n");
    ErrorF("        Ctrl-Alt-q    Quit (core devices only)\n");
    ErrorF("        Ctrl-Alt-F*   Switch to VC (local only)\n");
}

CARD32 GetTimeInMillis(void)
{
    struct timeval  tp;

    gettimeofday(&tp, 0);
    return tp.tv_sec * 1000 + tp.tv_usec / 1000;
}
