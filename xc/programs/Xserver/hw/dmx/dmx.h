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
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "scrnintstr.h"

#define GC XlibGC
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#undef GC

#define DMX_MAX_SIGIO_FDS 4

typedef enum {
    PosAbsolute = 0,
    PosRightOf,
    PosLeftOf,
    PosAbove,
    PosBelow,
    PosRelative
} PositionType;

typedef struct _DMXScreenInfo {
    const char   *name;           /* Name from command line or config file */
    int           index;          /* Index into dmxScreens global          */
    
    Display      *display;

    Window        window;
    int           width;
    int           height;
    int           depth;
    int           bpp;

    void         *shadow;

    XlibGC        gc;
    XImage       *image;

    int           numDepths;
    int          *depths;

    int           numPixmapFormats;
    XPixmapFormatValues *pixmapFormats;

    int           numVisuals;
    XVisualInfo  *visuals;
    int           defVisualIndex;

    int           numDefColormaps;
    Colormap     *defColormaps;

    Pixel         blackPixel;
    Pixel         whitePixel;

    /* relative layout information */
    PositionType  where;
    int           whereX;
    int           whereY;
    int           whereRefScreen;

    /* Original screen saver timeout */
    int           savedTimeout;

    CloseScreenProcPtr             CloseScreen;
    SaveScreenProcPtr              SaveScreen;

    CreateGCProcPtr                CreateGC;

    CreateWindowProcPtr            CreateWindow;
    DestroyWindowProcPtr           DestroyWindow;
    PositionWindowProcPtr          PositionWindow;
    ChangeWindowAttributesProcPtr  ChangeWindowAttributes;
    RealizeWindowProcPtr           RealizeWindow;
    UnrealizeWindowProcPtr         UnrealizeWindow;
    PostValidateTreeProcPtr        PostValidateTree;
    WindowExposuresProcPtr         WindowExposures;
    PaintWindowBackgroundProcPtr   PaintWindowBackground;
    PaintWindowBorderProcPtr       PaintWindowBorder;
    CopyWindowProcPtr              CopyWindow;

    ResizeWindowProcPtr            ResizeWindow;
    ReparentWindowProcPtr          ReparentWindow;

    RestackWindowProcPtr           RestackWindow;
} DMXScreenInfo;

struct _DMXInputInfo;

typedef struct _DMXConsoleInfo {
    const char           *name; /* Name from command line or config file */
    int                  index; /* Index into dmxConsoles global         */

    Display              *display;
    Window               window;
    XlibGC               gc;
    long                 eventMask;

    int                  width;
    int                  height;
    double               xScale;
    double               yScale;
    int                  lastScreen;
    
    struct _DMXInputInfo *dmxInput;
    
    CloseScreenProcPtr   CloseScreen;
} DMXConsoleInfo;

typedef void (*ProcessInputEventsProc)(struct _DMXInputInfo *);

typedef struct _DMXLocalInputInfo *DMXLocalInputInfoPtr;

typedef enum {
    DMX_NOSIGIO = 0,
    DMX_USESIGIO,
    DMX_ACTIVESIGIO
} dmxSigioState;

typedef struct _DMXInputInfo {
    const char             *name;  /* Name from command line or config file */
    int                     index; /* Index into dmxScreens global          */


                                /* Backend input information */
    Display                *display;
    Window                  window;
    int                     width;
    int                     height;
    long                   *pEventMask;
    long                    eventMask;
    ProcessInputEventsProc  processInputEvents;
    DMXScreenInfo          *dmxScreen;
    DMXConsoleInfo         *dmxConsole;
    DeviceIntPtr            pKeyboard, pPointer;

    int                     initPointerX;
    int                     initPointerY;
    int                     lastX;
    int                     lastY;

                                /* Local input information */
    dmxSigioState           sigioState;
    int                     sigioFdCount;
    int                     sigioFd[DMX_MAX_SIGIO_FDS];
    Bool                    sigioAdded[DMX_MAX_SIGIO_FDS];
    int                     vt_switch_pending;
    int                     vt_switched;
    DMXLocalInputInfoPtr    kbd, mou;
} DMXInputInfo;

/* Global variables available to all Xserver/hw/dmx routines. */
extern int              dmxNumScreens;
extern DMXScreenInfo   *dmxScreens;
extern int              dmxNumInputs;
extern DMXInputInfo    *dmxInputs;
extern int              dmxNumConsoles;
extern DMXConsoleInfo  *dmxConsoles;
extern int              dmxShadowFB;

#define DMX_WRAP(_entry, _newfunc, _saved, _actual)			\
do {									\
    (_saved)->_entry  = (_actual)->_entry;				\
    (_actual)->_entry = (_newfunc);					\
} while (0)

#define DMX_UNWRAP(_entry, _saved, _actual)				\
do {									\
    (_actual)->_entry = (_saved)->_entry;				\
} while (0)
