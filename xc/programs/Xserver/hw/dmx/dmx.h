/* $XFree86$ */

#include "scrnintstr.h"

#define GC XlibGC
#include "X11/Xlib.h"
#include "X11/Xutil.h"
#undef GC

typedef struct _DMXScreenInfo {
    char    *name;

    int      index;
    Display *display;

    Window   window;
    int      width;
    int      height;
    int      bpp;

    void    *shadow;

    XlibGC   gc;
    XImage  *image;

    int      numDepths;
    int     *depths;

    int      numPixmapFormats;
    XPixmapFormatValues *pixmapFormats;

    int      numVisuals;
    XVisualInfo *visuals;
    int      defVisualIndex;

    int      numDefColormaps;
    Colormap *defColormaps;

    Pixel    blackPixel;
    Pixel    whitePixel;

    Bool     (*CloseScreen)(int, ScreenPtr);
} DMXScreenInfo;

extern int            dmxNumScreens;
extern DMXScreenInfo *dmxScreens;
