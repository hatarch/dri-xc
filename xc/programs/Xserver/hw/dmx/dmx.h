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

#ifndef DMX_H
#define DMX_H

#include "scrnintstr.h"

#ifdef RENDER
#include "picturestr.h"
#endif

#define GC XlibGC
#include <X11/Xlib.h>
#include <X11/Xutil.h>
#ifdef SHAPE
#include <X11/extensions/shape.h>
#endif
#ifdef RENDER
#include <X11/extensions/Xrender.h>
#undef PictFormatType
#endif
#undef GC

#define DMX_MAX_SIGIO_FDS 4

typedef enum {
    PosNone = -1,
    PosAbsolute = 0,
    PosRightOf,
    PosLeftOf,
    PosAbove,
    PosBelow,
    PosRelative
} PositionType;

/* Forward typedef DMXInputInfo for log routines. */
typedef struct _DMXInputInfo DMXInputInfo;
/* Forward typedef DMXStatInfo */
typedef struct _DMXStatInfo DMXStatInfo;

typedef struct _DMXScreenInfo {
    const char   *name;           /* Name from command line or config file */
    int           index;          /* Index into dmxScreens global          */
    
    Display      *display;

    Window        window;
    int           shared;         /* Non-zero if another Xdmx is running */
    struct _DMXScreenInfo *next; /* List of windows on same display */
    struct _DMXScreenInfo *over; /* List of windows that overlap */
    
                                  /* Geometry and information about window */
    int           width, height, xoff, yoff, xsign, ysign;
    int           depth;
    int           bpp;
                                  /* Dimensions of physical display */
    int           displayWidth, displayHeight;

    void         *shadow;

    Bool          WMRunningOnBE;

    XlibGC        gc;
    XImage       *image;

    int           numDepths;
    int          *depths;

    int           numPixmapFormats;
    XPixmapFormatValues *pixmapFormats;

    Drawable      defDrawables[MAXFORMATS];

    int           numVisuals;
    XVisualInfo  *visuals;
    int           defVisualIndex;

    int           numDefColormaps;
    Colormap     *defColormaps;

    Pixel         blackPixel;
    Pixel         whitePixel;

    Cursor        noCursor;
    Cursor        curCursor;
                                /* Support for cursors on overlapped
                                 * backend displays. */
    CursorPtr     cursor;
    int           cursorVisible;
    int           cursorNotShared; /* for overlapping screens on a backend */

    /* Relative layout information */
    PositionType  where;
    int           whereX;
    int           whereY;
    int           whereRefScreen;

    /* Absolute layout information -- from dixScreenOrigins */
    int           originX;
    int           originY;

    /* Original screen saver timeout */
    int           savedTimeout;

    /* XSync and statistics */
    DMXStatInfo   *stat;
    Bool          needsSync;

    CloseScreenProcPtr             CloseScreen;
    SaveScreenProcPtr              SaveScreen;

    CreateGCProcPtr                CreateGC;

    CreateWindowProcPtr            CreateWindow;
    DestroyWindowProcPtr           DestroyWindow;
    PositionWindowProcPtr          PositionWindow;
    ChangeWindowAttributesProcPtr  ChangeWindowAttributes;
    RealizeWindowProcPtr           RealizeWindow;
    UnrealizeWindowProcPtr         UnrealizeWindow;
    RestackWindowProcPtr           RestackWindow;
    WindowExposuresProcPtr         WindowExposures;
    PaintWindowBackgroundProcPtr   PaintWindowBackground;
    PaintWindowBorderProcPtr       PaintWindowBorder;
    CopyWindowProcPtr              CopyWindow;

    ResizeWindowProcPtr            ResizeWindow;
    ReparentWindowProcPtr          ReparentWindow;

    ChangeBorderWidthProcPtr       ChangeBorderWidth;

    GetImageProcPtr                GetImage;
    GetSpansProcPtr                GetSpans;

    CreatePixmapProcPtr            CreatePixmap;
    DestroyPixmapProcPtr           DestroyPixmap;
    BitmapToRegionProcPtr          BitmapToRegion;

    RealizeFontProcPtr             RealizeFont;
    UnrealizeFontProcPtr           UnrealizeFont;

    CreateColormapProcPtr          CreateColormap;
    DestroyColormapProcPtr         DestroyColormap;
    InstallColormapProcPtr         InstallColormap;
    StoreColorsProcPtr             StoreColors;

#ifdef SHAPE
    SetShapeProcPtr                SetShape;
#endif

#ifdef RENDER
    CreatePictureProcPtr           CreatePicture;
    DestroyPictureProcPtr          DestroyPicture;
    ChangePictureClipProcPtr       ChangePictureClip;
    DestroyPictureClipProcPtr      DestroyPictureClip;
    
    ChangePictureProcPtr           ChangePicture;
    ValidatePictureProcPtr         ValidatePicture;

    CompositeProcPtr               Composite;
    GlyphsProcPtr                  Glyphs;
    CompositeRectsProcPtr          CompositeRects;

    InitIndexedProcPtr             InitIndexed;
    CloseIndexedProcPtr            CloseIndexed;
    UpdateIndexedProcPtr           UpdateIndexed;
#endif
} DMXScreenInfo;

/* Global variables available to all Xserver/hw/dmx routines. */
extern int              dmxNumScreens;
extern DMXScreenInfo   *dmxScreens;
extern int              dmxShadowFB;
extern XErrorEvent      dmxLastErrorEvent;
extern Bool             dmxErrorOccurred;
extern Bool             dmxOffScreenOpt;
extern Bool             dmxSubdividePrimitives;
extern Bool             dmxLazyWindowCreation;

#define DMX_WRAP(_entry, _newfunc, _saved, _actual)			\
do {									\
    (_saved)->_entry  = (_actual)->_entry;				\
    (_actual)->_entry = (_newfunc);					\
} while (0)

#define DMX_UNWRAP(_entry, _saved, _actual)				\
do {									\
    (_actual)->_entry = (_saved)->_entry;				\
} while (0)

#endif /* DMX_H */
