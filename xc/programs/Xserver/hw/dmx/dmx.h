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
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "scrnintstr.h"

#define GC XlibGC
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#undef GC

typedef enum {
    PosAbsolute = 0,
    PosRightOf,
    PosLeftOf,
    PosAbove,
    PosBelow,
    PosRelative
} PositionType;

typedef struct _DMXScreenInfo {
    char    *name;

    int      index;
    Display *display;

    Window   window;
    int      width;
    int      height;
    int      depth;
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

    /* relative layout information */
    PositionType where;
    int      whereX;
    int      whereY;
    int      whereRefScreen;

    /* Original screen saver timeout */
    int      savedTimeout;

    CloseScreenProcPtr CloseScreen;
} DMXScreenInfo;

typedef enum {
    InputFromDummy = 0,
    InputFromBackEnd,
    InputFromConsole,
    InputFromFrontEnd
} InputSourceType;

typedef enum {
    dmxDebug,
    dmxInfo,
    dmxWarning,
    dmxError,
    dmxFatal
} dmxLogLevel;

extern dmxLogLevel dmxSetLogLevel(dmxLogLevel newLevel);
extern dmxLogLevel dmxGetLogLevel(void);
extern void dmxLog(dmxLogLevel logLevel, const char *format, ...);
extern void dmxLogOutput(DMXScreenInfo *dmxScreen, const char *format, ...);
extern void dmxLogInput(DMXScreenInfo *dmxScreen, const char *format, ...);
extern void dmxLogArgs(dmxLogLevel logLevel, int argc, char **argv);
extern void dmxLogVisual(DMXScreenInfo *dmxScreen, XVisualInfo *vi,
                         int defaultVisual);
void dmxLogAdditional(DMXScreenInfo *dmxScreen, const char *format, ...);

extern int             dmxNumScreens;
extern DMXScreenInfo   *dmxScreens;

extern int             dmxEventMask;
extern int             dmxInputScreen;
extern InputSourceType dmxInputSource;

#define DEFAULT_INPUT_SOURCE InputFromBackEnd

