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
 *   David H. Dawes <dawes@xfree86.org>
 *   Kevin E. Martin <kem@redhat.com>
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#define DMX_CONSOLE_DEBUG 0

#include "X.h"
#include "X11/cursorfont.h"

#include "inputstr.h"
#include "input.h"
#include "mipointer.h"
#include "mi.h"

#include "dmxinputinit.h"
#include "dmxevents.h"
#include "dmxconsole.h"
#include "dmxcommon.h"
#include "dmxscrinit.h"

#include "globals.h"

#define CONSOLE_NUM 3
#define CONSOLE_DEN 4
#define DMX_CONSOLE_NAME "DMX Console"
#define CONSOLE_BG_COLOR "gray75"
#define CONSOLE_FG_COLOR "black"
#define CONSOLE_SCREEN_BG_COLOR "white"
#define CONSOLE_SCREEN_FG_COLOR "black"

typedef struct _myPrivate {
    DMX_COMMON_PRIVATE;
    double                  xScale;
    double                  yScale;
    XlibGC                  gc;
    int                     grabbed;
    Cursor                  cursor;
    Cursor                  cursorGrabbed;
    
    CloseScreenProcPtr      CloseScreen;
} myPrivate;

pointer dmxConsoleCreatePrivate(DMXInputInfo *dmxInput)
{
    myPrivate *priv = xalloc(sizeof(*priv));
    memset(priv, 0, sizeof(*priv));
    priv->dmxInput  = dmxInput;
    return priv;
}

void dmxConsoleDestroyPrivate(pointer private)
{
    if (private) xfree(private);
}

static void dmxDrawConsole(myPrivate *priv)
{
    Display       *dsp   = priv->display;
    Window        win    = priv->window;
    XlibGC        gc     = priv->gc;
    double        xScale = priv->xScale;
    double        yScale = priv->yScale;
    int           i;
    unsigned long mask;
    XGCValues     gcvals;
    unsigned long savedPixel;

    XClearWindow(dsp, win);

    /* Draw screen backgrounds. */
    mask = GCForeground | GCBackground;
    XGetGCValues(dsp, gc, mask, &gcvals);
    savedPixel = gcvals.foreground;
    gcvals.foreground = gcvals.background;
    XChangeGC(dsp, gc, GCForeground, &gcvals);
    for (i = 0; i < dmxNumScreens; i++) {
	XFillRectangle(dsp, win, gc,
		       (int)(xScale * dixScreenOrigins[i].x),
		       (int)(yScale * dixScreenOrigins[i].y),
		       (int)(xScale * screenInfo.screens[i]->width),
		       (int)(yScale * screenInfo.screens[i]->height));
    }

    /* Draw screen outlines. */
    gcvals.foreground = savedPixel;
    XChangeGC(dsp, gc, GCForeground, &gcvals);
    for (i = 0; i < dmxNumScreens; i++) {
	XDrawRectangle(dsp, win, gc,
		       (int)(xScale * dixScreenOrigins[i].x),
		       (int)(yScale * dixScreenOrigins[i].y),
		       (int)(xScale * screenInfo.screens[i]->width),
		       (int)(yScale * screenInfo.screens[i]->height));
    }
    XSync(dsp, False);
}

void dmxConsoleCollectEvents(pointer private)
{
    GETPRIVFROMPRIVATE;
    Display              *dsp        = priv->display;
    Window               win         = priv->window;
    int                  width       = priv->width;
    int                  height      = priv->height;
    XEvent               X;
    xEvent               x;
    int                  screen;
    XSetWindowAttributes attribs;

    while (XCheckWindowEvent(dsp, win, priv->eventMask, &X)) {
#if DMX_CONSOLE_DEBUG > 2
	dmxLog(dmxDebug, "Console event type %d\n", X.type);
#endif
	switch(X.type) {
	case Expose:
	    if (X.xexpose.count == 0) dmxDrawConsole(priv);
	    break;
	case ResizeRequest:
	    priv->xScale = (double)X.xresizerequest.width / width;
	    priv->yScale = (double)X.xresizerequest.height / height;
	    attribs.override_redirect = True;
	    XChangeWindowAttributes(dsp, win, CWOverrideRedirect, &attribs);
	    XResizeWindow(dsp, win,
                          X.xresizerequest.width, X.xresizerequest.height);
	    dmxDrawConsole(priv);
	    attribs.override_redirect = False;
	    XChangeWindowAttributes(dsp, win, CWOverrideRedirect, &attribs);
	    break;
	case MotionNotify:
	    /* This checks if the pointer is in a "dead" area. */
	    screen = dmxFindPointerScreen(X.xmotion.x / priv->xScale,
                                          X.xmotion.y / priv->yScale);
	    if (screen == -1) break;
            
	    /*
	     * Find the screen the pointer was on and deliver the pointer
	     * position based on its origin.  If the new position
	     * is beyond it's bounds, the mipointer code will handle changing
	     * to the new screen.
	     */
	    screen                     = miPointerCurrentScreen()->myNum;
	    x.u.keyButtonPointer.time  = GetTimeInMillis();
	    x.u.keyButtonPointer.rootX = (X.xmotion.x / priv->xScale
                                          - dixScreenOrigins[screen].x);
	    x.u.keyButtonPointer.rootY = (X.xmotion.y / priv->yScale
                                          - dixScreenOrigins[screen].y);
            x.u.keyButtonPointer.pad1  = 0; /* absolute motion */
	    x.u.u.type                 = MotionNotify;
            x.u.u.detail               = 0;
#if DMX_CONSOLE_DEBUG > 1
	    dmxLog(dmxDebug, "CollectCursorEvents: cons X, Y is (%4d, %3d), "
		   "FE X, Y is (%4d, %3d)\n",
		   X.xmotion.x, X.xmotion.y,
		   x.u.keyButtonPointer.rootX, x.u.keyButtonPointer.rootY);
#endif
            dmxEnqueueRawEvent(&x);
	    break;

	default:
            dmxEnqueueXEvent(dmxInput, &X);
	    break;
	}
    }
}

static void dmxCloseConsole(myPrivate *priv)
{
    dmxLogInput(priv->dmxInput, "Closing\n");
    if (priv->display) XCloseDisplay(priv->display);
    priv->display = NULL;
}

static Bool dmxCloseConsoleScreen(int index, ScreenPtr pScreen)
{
    myPrivate *priv = pScreen->devPrivates[dmxScreenPrivateIndex].ptr;

    if (priv) dmxCloseConsole(priv);
    else      dmxLog(dmxFatal, "Cannot close screen %d\n", index);
    
    DMX_UNWRAP(CloseScreen, priv, pScreen);
    return pScreen->CloseScreen(index, pScreen);
}


void dmxConsoleInitialize(pointer private)
{
    GETPRIVFROMPRIVATE;
    int                  screen;
    int                  i;
    int                  consWidth, consHeight;
    unsigned long        mask;
    XSetWindowAttributes attribs;
    Display              *dsp;
    Window               win;
    XGCValues            gcvals;
    XColor               color;

    if (!(dsp = priv->display = XOpenDisplay(dmxInput->name))) {
        dmxLog(dmxWarning, "dmxOpenConsole: cannot open console display %s\n",
               dmxInput->name);
        return;
    }

    /* Private initialization using computed values or constants. */
    priv->xScale             = 1.0;
    priv->yScale             = 1.0;
    priv->initPointerX       = priv->xScale * priv->width / 2;
    priv->initPointerY       = priv->yScale * priv->width / 2;
    priv->eventMask          = (EnterWindowMask
                                | LeaveWindowMask
                                | ExposureMask
                                | ResizeRedirectMask);

    /* Set up defaults */
    screen     = DefaultScreen(dsp);
    consWidth  = DisplayWidth(dsp, screen)  * CONSOLE_NUM / CONSOLE_DEN;
    consHeight = DisplayHeight(dsp, screen) * CONSOLE_NUM / CONSOLE_DEN;

    for (i = 0; i < dmxNumScreens; i++) {
	if (dixScreenOrigins[i].x+screenInfo.screens[i]->width > priv->width)
	    priv->width = dixScreenOrigins[i].x+screenInfo.screens[i]->width;
        
	if (dixScreenOrigins[i].y+screenInfo.screens[i]->height > priv->height)
	    priv->height = dixScreenOrigins[i].y+screenInfo.screens[i]->height;
    }

    if ((double)consWidth / priv->width < (double)consHeight / priv->height)
	priv->xScale = priv->yScale = (double)consWidth / priv->width;
    else
	priv->xScale = priv->yScale = (double)consHeight / priv->height;
    
    consWidth  = priv->xScale * priv->width;
    consHeight = priv->yScale * priv->height;

    priv->cursor        = XCreateFontCursor(priv->display, XC_circle);
    priv->cursorGrabbed = XCreateFontCursor(priv->display, XC_spider);
    
    mask = (CWBackPixel | CWEventMask | CWColormap | CWOverrideRedirect
            | CWCursor);
    attribs.colormap = DefaultColormap(dsp, screen);
    if (XParseColor(dsp, attribs.colormap, CONSOLE_BG_COLOR, &color)
        && XAllocColor(dsp, attribs.colormap, &color)) {
	attribs.background_pixel = color.pixel;
    } else 
        attribs.background_pixel = WhitePixel(dsp, screen);

    attribs.event_mask = (ButtonPressMask
                          | ButtonReleaseMask
                          | PointerMotionMask
                          | EnterWindowMask
                          | LeaveWindowMask
                          | KeyPressMask
                          | KeyReleaseMask
                          | FocusChangeMask
                          | ExposureMask
                          | ResizeRedirectMask);
    attribs.override_redirect = FALSE;
    attribs.cursor            = priv->cursor;
    
    win = priv->window = XCreateWindow(dsp,
                                       DefaultRootWindow(dsp),
                                       0, 0, consWidth, consHeight,
                                       0,
                                       DefaultDepth(dsp, screen),
                                       InputOutput,
                                       DefaultVisual(dsp, screen),
                                       mask, &attribs);
    
    XStoreName(dsp, win, DMX_CONSOLE_NAME);

                                /* Map the window. */
    XMapWindow(dsp, win);
    
                                /* Create GC */
    mask = (GCFunction | GCPlaneMask | GCClipMask | GCForeground |
	    GCBackground | GCLineWidth | GCLineStyle | GCCapStyle |
	    GCFillStyle);
    gcvals.function = GXcopy;
    gcvals.plane_mask = AllPlanes;
    gcvals.clip_mask = None;
    if (XParseColor(dsp, attribs.colormap, CONSOLE_SCREEN_FG_COLOR, &color)
        && XAllocColor(dsp, attribs.colormap, &color)) {
	gcvals.foreground = color.pixel;
    } else
	gcvals.foreground = BlackPixel(dsp, screen);
    if (XParseColor(dsp, attribs.colormap, CONSOLE_SCREEN_BG_COLOR, &color)
        && XAllocColor(dsp, attribs.colormap, &color)) {
	gcvals.background = color.pixel;
    } else
	gcvals.background = WhitePixel(dsp, screen);
    gcvals.line_width = 0;
    gcvals.line_style = LineSolid;
    gcvals.cap_style = CapNotLast;
    gcvals.fill_style = FillSolid;
    
    priv->gc = XCreateGC(dsp, win, mask, &gcvals);
    
    dmxDrawConsole(priv);

    DMX_WRAP(CloseScreen, dmxCloseConsoleScreen, priv, screenInfo.screens[0]);
    screenInfo.screens[0]->devPrivates[dmxScreenPrivateIndex].ptr = priv;
}

int dmxConsoleFunctions(pointer private, DMXFunctionType function)
{
    GETONLYPRIVFROMPRIVATE;

    switch (function) {
    case DMX_FUNCTION_GRAB:
        if (priv->grabbed) {
            XUngrabKeyboard(priv->display, CurrentTime);
            XUngrabPointer(priv->display, CurrentTime);
        } else {
            if (XGrabPointer(priv->display, priv->window, True,
                             0, GrabModeAsync, GrabModeAsync,
                             priv->window, priv->cursorGrabbed, CurrentTime)) {
                dmxLog(dmxError, "XGrabPointer failed\n");
                return 0;
            }
            if (XGrabKeyboard(priv->display, priv->window, True,
                              GrabModeAsync, GrabModeAsync, CurrentTime)) {
                dmxLog(dmxError, "XGrabKeyboard failed\n");
                XUngrabPointer(priv->display, CurrentTime);
                return 0;
            }
        }
        priv->grabbed = !priv->grabbed;
        return 1;
    case DMX_FUNCTION_TERMINATE:
        return 1;
    default:
        return 0;
    }
}
