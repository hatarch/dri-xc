/* $XFree86$ */

#include <sys/time.h>
#include <unistd.h>

#include "dmx.h"
#include "dmxscrinit.h"

int            dmxNumScreens;
DMXScreenInfo *dmxScreens;


void dmxGetScreenAttribs(DMXScreenInfo *dmxScreen)
{
    XWindowAttributes attribs;

    XGetWindowAttributes(dmxScreen->display,
			 DefaultRootWindow(dmxScreen->display),
			 &attribs);
    dmxScreen->width = attribs.width;
    dmxScreen->height = attribs.height;
    dmxScreen->bpp = 16; /* FIXME */
}

void dmxGetVisualInfo(DMXScreenInfo *dmxScreen)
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
}

void dmxGetColormaps(DMXScreenInfo *dmxScreen)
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

void dmxGetPixmapFormats(DMXScreenInfo *dmxScreen)
{
    dmxScreen->depths =
	XListDepths(dmxScreen->display, DefaultScreen(dmxScreen->display),
		    &dmxScreen->numDepths);

    dmxScreen->pixmapFormats =
	XListPixmapFormats(dmxScreen->display, &dmxScreen->numPixmapFormats);
}

Bool dmxSetPixmapFormats(ScreenInfo *pScreenInfo, DMXScreenInfo *dmxScreen)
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

void dmxDisplayInit(ScreenInfo *pScreenInfo, DMXScreenInfo *dmxScreen,
		    int argc, char *charv[])
{
    dmxScreen->display = XOpenDisplay(dmxScreen->name);

    if (!dmxScreen->display)
	FatalError("Unable to open display \"%s\".\n",
		   XDisplayName(dmxScreen->name));

    dmxGetScreenAttribs(dmxScreen);
    dmxGetVisualInfo(dmxScreen);
    dmxGetColormaps(dmxScreen);
    dmxGetPixmapFormats(dmxScreen);
}

void dmxDisplayClose(DMXScreenInfo *dmxScreen)
{
    if (!dmxScreen->display)
	return;

    XCloseDisplay(dmxScreen->display);
}

void InitOutput(ScreenInfo *pScreenInfo, int argc, char *argv[])
{
    int i;

    /* Parse config file to determine the screens to which we need to
       connect.  Next, connect to each of them in sequence.  Until then,
       we will simply connect to the default display (of which there is
       only one, of course). */
    dmxNumScreens = 1;
    dmxScreens = xalloc(dmxNumScreens * sizeof(*dmxScreens));
    dmxScreens[0].index = 0;
    dmxScreens[0].name = NULL;

    for (i = 0; i < dmxNumScreens; i++)
	dmxDisplayInit(pScreenInfo, &dmxScreens[i], argc, argv);

    /* Since we only have a single screen thus far, we only need to set
       the pixmap formats to match that screen. */
    if (!dmxSetPixmapFormats(pScreenInfo, &dmxScreens[0]))
	return;

    for (i = 0; i < dmxNumScreens; i++)
	AddScreen(dmxScreenInit, argc, argv);
}

#if 0
/* See dmxinput.c */
void InitInput(int argc, char *argv[])
{
    DeviceIntPtr ptr, kbd;

    /* Temporary */
    ptr = AddInputDevice(xnestPointerProc, TRUE);
    kbd = AddInputDevice(xnestKeyboardProc, TRUE);

    RegisterPointerDevice(ptr);
    RegisterKeyboardDevice(kbd);

    mieqInit((DevicePtr)kbd, (DevicePtr)ptr);

    /* Use first display for now */
    AddEnabledDevice(XConnectionNumber(dmxScreens[0].display));

    RegisterBlockAndWakeupHandlers(xnestBlockHandler,
				   xnestWakeupHandler,
				   NULL);
}
#endif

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

void ddxUseMsg(void)
{
}

int ddxProcessArgument(int argc, char *argv[], int i)
{
    return 0;
}

CARD32
GetTimeInMillis()
{
    struct timeval  tp;

    gettimeofday(&tp, 0);
    return(tp.tv_sec * 1000) + (tp.tv_usec / 1000);
}
