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
#define DMX_RES_NAME     "Xdmx" /* FIXME -- use argv[0] */
#define DMX_RES_CLASS    "XDmx"
#define CONSOLE_BG_COLOR "gray75"
#define CONSOLE_FG_COLOR "black"
#define CONSOLE_SCREEN_BG_COLOR "white"
#define CONSOLE_SCREEN_FG_COLOR "black"
#define CONSOLE_SCREEN_CUR_COLOR "red"

typedef struct _myPrivate {
    DMX_COMMON_PRIVATE;
    int                     lastX;
    int                     lastY;
    int                     globalX;
    int                     globalY;
    int                     curX;
    int                     curY;
    double                  xScale;
    double                  yScale;
    XlibGC                  gc, gcRev, gcCur;
    int                     grabbed, fine, entered;
    Cursor                  cursorNormal, cursorGrabbed, cursorEmpty;
    KeybdCtrl               conkctrl, oldkctrl;
    int                     conkctrlset;
    
    CloseScreenProcPtr      CloseScreen;
    struct _myPrivate       *next; /* for closing multiple consoles */
    int                     initialized;
    DevicePtr               mou, kbd;
} myPrivate;

static int scalex(myPrivate *priv, int x)
{
    return (int)((x * priv->xScale) + .5);
}

static int scaley(myPrivate *priv, int y)
{
    return (int)((y * priv->yScale) + .5);
}

static int unscalex(myPrivate *priv, int x)
{
    return (int)((x / priv->xScale) + .5);
}

static int unscaley(myPrivate *priv, int y)
{
    return (int)((y / priv->yScale) + .5);
}

pointer dmxConsoleCreatePrivate(DeviceIntPtr pDevice)
{
    GETDMXLOCALFROMPDEVICE;
    myPrivate *priv = xalloc(sizeof(*priv));
    memset(priv, 0, sizeof(*priv));
    priv->dmxInput  = dmxLocal->dmxInput;
    priv->dmxLocal  = dmxLocal;
    return priv;
}

void dmxConsoleDestroyPrivate(pointer private)
{
    if (private) xfree(private);
}

void dmxConsoleKbdSetCtrl(pointer private, KeybdCtrl *ctrl)
{
    GETONLYPRIVFROMPRIVATE;
     
    if (!priv->entered) return;
    dmxCommonKbdSetCtrl(priv->display,
                        priv->conkctrlset ? &priv->conkctrl : NULL,
                        ctrl);
    priv->conkctrl    = *ctrl;
    priv->conkctrlset = 1;
}

static void dmxConsoleEnter(myPrivate *priv)
{
    XKeyboardState   ks;
    int              i;

    ++priv->entered;
    XGetKeyboardControl(priv->display, &ks);
    priv->oldkctrl.click              = ks.key_click_percent;
    priv->oldkctrl.bell               = ks.bell_percent;
    priv->oldkctrl.bell_pitch         = ks.bell_pitch;
    priv->oldkctrl.bell_duration      = ks.bell_duration;
    priv->oldkctrl.leds               = ks.led_mask;
    priv->oldkctrl.autoRepeat         = ks.global_auto_repeat;
    for (i = 0; i < 32; i++)
        priv->oldkctrl.autoRepeats[i] = ks.auto_repeats[i];

    dmxConsoleKbdSetCtrl(priv, &priv->dmxLocal->kctrl);
}

static void dmxConsoleLeave(myPrivate *priv)
{
    if (!priv->entered) return;
    dmxCommonKbdSetCtrl(priv->display,
                        priv->conkctrlset ? &priv->conkctrl : NULL,
                        &priv->oldkctrl);
    priv->conkctrl    = priv->oldkctrl;
    priv->conkctrlset = 1;
    priv->entered     = 0;
}

static void dmxConsoleDrawFineCursor(myPrivate *priv)
{
    int size  = 6;
    XDrawLine(priv->display, priv->window, priv->gcCur,
              scalex(priv, priv->globalX) - size,
              scaley(priv, priv->globalY),
              scalex(priv, priv->globalX) + size,
              scaley(priv, priv->globalY));
    XDrawLine(priv->display, priv->window, priv->gcCur,
              scalex(priv, priv->globalX),
              scaley(priv, priv->globalY) - size,
              scalex(priv, priv->globalX),
              scaley(priv, priv->globalY) + size);
    if (priv->grabbed) {
        XDrawLine(priv->display, priv->window, priv->gcCur,
                  scalex(priv, priv->globalX) - (int)(size / 1.4),
                  scaley(priv, priv->globalY) - (int)(size / 1.4),
                  scalex(priv, priv->globalX) + (int)(size / 1.4),
                  scaley(priv, priv->globalY) + (int)(size / 1.4));
        XDrawLine(priv->display, priv->window, priv->gcCur,
                  scalex(priv, priv->globalX) - (int)(size / 1.4),
                  scaley(priv, priv->globalY) + (int)(size / 1.4),
                  scalex(priv, priv->globalX) + (int)(size / 1.4),
                  scaley(priv, priv->globalY) - (int)(size / 1.4));
    }
}

static void dmxConsoleDraw(myPrivate *priv, int updateCursor)
{
    Display       *dsp   = priv->display;
    Window        win    = priv->window;
    int           i;

    XFillRectangle(dsp, win, priv->gc, 0, 0,
                   scalex(priv, priv->width), scaley(priv, priv->height));

    for (i = 0; i < dmxNumScreens; i++) {
	XFillRectangle(dsp, win, priv->gcRev,
                       scalex(priv, dixScreenOrigins[i].x),
                       scaley(priv, dixScreenOrigins[i].y),
                       scalex(priv, screenInfo.screens[i]->width),
                       scaley(priv, screenInfo.screens[i]->height));
    }
    for (i = 0; i < dmxNumScreens; i++) {
	XDrawRectangle(dsp, win, priv->gc,
                       scalex(priv, dixScreenOrigins[i].x),
                       scaley(priv, dixScreenOrigins[i].y),
                       scalex(priv, screenInfo.screens[i]->width),
                       scaley(priv, screenInfo.screens[i]->height));
    }
    if (priv->fine && updateCursor) dmxConsoleDrawFineCursor(priv);
    XSync(dsp, False);          /* Not a backend display */
}

static void dmxConsoleClearCursor(myPrivate *priv, int x, int y)
{
    int        cw = 14, ch = 14;    /* Clear width and height */
    XRectangle rects[1];
    
    rects[0].x      = scalex(priv, x) - cw/2;
    rects[0].y      = scaley(priv, y) - ch/2;
    rects[0].width  = cw;
    rects[0].height = ch;
    XSetClipRectangles(priv->display, priv->gc, 0, 0, rects, 1, Unsorted);
    XSetClipRectangles(priv->display, priv->gcRev, 0, 0, rects, 1, Unsorted);
    dmxConsoleDraw(priv, 0);
    XSetClipMask(priv->display, priv->gc, None);
    XSetClipMask(priv->display, priv->gcRev, None);
}


static void dmxConsoleUpdateFineCursor(myPrivate *priv)
{
    int leave = 0;

    dmxConsoleClearCursor(priv, priv->globalX, priv->globalY);
    if (priv->dmxLocal->core) {
        dmxGetGlobalPosition(&priv->globalX, &priv->globalY);
    } else {
        priv->globalX = priv->dmxLocal->lastX;
        priv->globalY = priv->dmxLocal->lastY;
    }
    
    priv->lastX   = scalex(priv, priv->width / 2);
    priv->lastY   = scaley(priv, priv->height / 2);

                                /* Compute new warp position, which may be
                                   outside the window */
    if (priv->globalX < 1 || priv->globalX >= priv->width) {
        if (priv->globalX < 1) priv->lastX = 0;
        else                   priv->lastX = scalex(priv, priv->width);
        priv->lastY = scaley(priv, priv->globalY);
        ++leave;
    }
    if (priv->globalY < 1 || priv->globalY >= priv->height) {
        if (priv->globalY < 1) priv->lastY = 0;
        else                   priv->lastY = scaley(priv, priv->height);
        priv->lastX = scalex(priv, priv->globalX);
        ++leave;
    }

                                /* Draw pseudo cursor in window */
    dmxConsoleDrawFineCursor(priv);
    
    XWarpPointer(priv->display, priv->window, priv->window,
                 0, 0, 0, 0, priv->lastX, priv->lastY);
    XSync(priv->display, False); /* Not a backend display */

    if (leave) {
        XEvent X;
        while (XCheckMaskEvent(priv->display, PointerMotionMask, &X)) {
            if (X.type == MotionNotify) {
                if (X.xmotion.x != priv->lastX
                    || X.xmotion.y != priv->lastY) {
                    dmxLog(dmxInfo,
                           "Ignoring motion to %d %d after leave from %d %d\n",
                           X.xmotion.x, X.xmotion.y, priv->lastX, priv->lastY);
                }
            } else {
                dmxLog(dmxInfo, "Ignoring event (%d): %s ****************\n",
                       X.type, dmxEventName(X.type));
            }
        }
    }
#if DMX_CONSOLE_DEBUG
    dmxLog(dmxDebug,
           "dmxConsoleUpdateFineCursor: Warp %d %d on %d %d [%d %d]\n",
           priv->lastX, priv->lastY,
           scalex(priv, priv->width),
           scaley(priv, priv->height),
           priv->globalX, priv->globalY);
#endif
}

static void dmxConsoleMoveAbsolute(myPrivate *priv, int x, int y,
                                   DevicePtr pDev, dmxMotionProcPtr motion)
{
    int tmpX, tmpY, v[2];

    tmpX = unscalex(priv, x);
    tmpY = unscalex(priv, y);
#if DMX_CONSOLE_DEBUG
    dmxLog(dmxDebug, "dmxConsoleMoveAbsolute(,%d,%d) %d %d =? %d %d\n",
           x, y, tmpX, tmpY, priv->curX, priv->curY);
#endif
    if (tmpX == priv->curX && tmpY == priv->curY) return;
    v[0] = unscalex(priv, x);
    v[1] = unscaley(priv, y);
    motion(pDev, 2, v, DMX_ABSOLUTE_CONFINED);
    /* dmxConsoleUpdatePosition gets called here by dmxAbsoluteMotion */
}

static void dmxConsoleMoveRelative(myPrivate *priv, int x, int y,
                                   DevicePtr pDev, dmxMotionProcPtr motion)
{
    int v[2];
    /* Ignore the event generated from * warping back to middle */
    if (x == priv->lastX && y == priv->lastY) return;
    v[0] = priv->lastX - x;
    v[1] = priv->lastY - y;
    motion(pDev, 2, v, DMX_RELATIVE);
    /* dmxConsoleUpdatePosition gets called here by dmxAbsoluteMotion */
}

/* This routine gets called from dmxAbsoluteMotion for each motion. */
void dmxConsoleUpdatePosition(pointer private, int x, int y)
{
    GETONLYPRIVFROMPRIVATE;
    int tmpX, tmpY;

    tmpX = scalex(priv, x);
    tmpY = scaley(priv, y);
#if DMX_CONSOLE_DEBUG
    dmxLog(dmxDebug, "dmxConsoleUpdatePosition(,%d,%d) new=%d,%d old=%d,%d\n",
           x, y, tmpX, tmpY, priv->curX, priv->curY);
#endif
    
    if (priv->fine) dmxConsoleUpdateFineCursor(priv);
    if (tmpX != priv->curX || tmpY != priv->curY) {
        priv->curX = tmpX;
        priv->curY = tmpY;
        if (!priv->fine) {
            XWarpPointer(priv->display, priv->window,
                         priv->window, 0, 0, 0, 0, tmpX, tmpY);
            XSync(priv->display, False); /* Not a backend display */
        }
    }
}

void dmxConsoleCollectEvents(DevicePtr pDev,
                             dmxMotionProcPtr motion,
                             dmxEnqueueProcPtr enqueue,
                             dmxCheckSpecialProcPtr checkspecial)
{
    GETPRIVFROMPDEV;
    Display              *dsp        = priv->display;
    Window               win         = priv->window;
    int                  width       = priv->width;
    int                  height      = priv->height;
    XEvent               X, N;
    XSetWindowAttributes attribs;
    static int           rInitialized = 0;
    static Region        r;
    XRectangle           rect;
    static int           raising = 0, raiseX, raiseY;

    while (XPending(priv->display)) {
        XNextEvent(priv->display, &X);
	switch(X.type) {
        case VisibilityNotify:
            break;
	case Expose:
#if DMX_CONSOLE_DEBUG
            dmxLog(dmxDebug,
                   "dmxConsoleCollectEvents: Expose #%d %d %d %d %d\n",
                   X.xexpose.count,
                   X.xexpose.x, X.xexpose.y,
                   X.xexpose.width, X.xexpose.height);
#endif
            if (!rInitialized++) r = XCreateRegion();
            rect.x      = X.xexpose.x;
            rect.y      = X.xexpose.y;
            rect.width  = X.xexpose.width;
            rect.height = X.xexpose.height;
            XUnionRectWithRegion(&rect, r, r);
	    if (X.xexpose.count == 0) {
                XSetRegion(priv->display, priv->gc, r);
                XSetRegion(priv->display, priv->gcRev, r);
                dmxConsoleDraw(priv, 1);
                XSetClipMask(priv->display, priv->gc, None);
                XSetClipMask(priv->display, priv->gcRev, None);
                XDestroyRegion(r);
                rInitialized = 0;
            }
	    break;
	case ResizeRequest:
#if DMX_CONSOLE_DEBUG
            dmxLog(dmxDebug, "dmxConsoleCollectEvents: Resize %d %d\n",
                   X.xresizerequest.width, X.xresizerequest.height);
#endif
	    priv->xScale = (double)X.xresizerequest.width / width;
	    priv->yScale = (double)X.xresizerequest.height / height;
	    attribs.override_redirect = True;
	    XChangeWindowAttributes(dsp, win, CWOverrideRedirect, &attribs);
	    XResizeWindow(dsp, win,
                          X.xresizerequest.width, X.xresizerequest.height);
	    dmxConsoleDraw(priv, 1);
	    attribs.override_redirect = False;
	    XChangeWindowAttributes(dsp, win, CWOverrideRedirect, &attribs);
	    break;
        case LeaveNotify:
            dmxConsoleLeave(priv);
            break;
        case EnterNotify:
            dmxConsoleEnter(priv);
            if (raising) {
                raising = 0;
                dmxConsoleMoveAbsolute(priv, raiseX, raiseY,
                                       priv->mou, motion);
            } else {
                if (priv->fine) {
                    /* The raise will generate an event near the center,
                     * which is not where the cursor should be.  So we
                     * save the real position, do the raise, and move
                     * the cursor here again after the raise generates
                     * the event. */
                    raising = 1;
                    raiseX = X.xmotion.x;
                    raiseY = X.xmotion.y;
                    XRaiseWindow(priv->display, priv->window);
                }
                dmxConsoleMoveAbsolute(priv, X.xmotion.x, X.xmotion.y,
                                       priv->mou, motion);
            }
            break;
	case MotionNotify:
            if (priv->curX == X.xmotion.x && priv->curY == X.xmotion.y)
                continue;
            if (XPending(priv->display)) { /* do motion compression */
                XPeekEvent(priv->display, &N);
                if (N.type == MotionNotify) continue;
            }
#if DMX_CONSOLE_DEBUG
            dmxLog(dmxDebug, "dmxConsoleCollectEvents: %d %d\n",
                   X.xmotion.x, X.xmotion.y);
#endif
            if (raising) {
                raising = 0;
                dmxConsoleMoveAbsolute(priv, raiseX, raiseY,
                                       priv->mou, motion);
            } else {
                if (priv->fine)
                    dmxConsoleMoveRelative(priv, X.xmotion.x, X.xmotion.y,
                                           priv->mou, motion);
                else
                    dmxConsoleMoveAbsolute(priv, X.xmotion.x, X.xmotion.y,
                                           priv->mou, motion);
            }
	    break;
        case KeyPress:
        case KeyRelease:
            enqueue(priv->kbd, NULL, &X);
            break;
        default:
            enqueue(priv->mou, NULL, &X);
	    break;
	}
    }
}

static void dmxCloseConsole(myPrivate *priv)
{
    dmxLogInput(priv->dmxInput, "Closing\n");
    dmxConsoleLeave(priv);
    if (priv->display) {
        XFreeGC(priv->display, priv->gc);
        XFreeGC(priv->display, priv->gcRev);
        XCloseDisplay(priv->display);
    }
    priv->display = NULL;
}

static Bool dmxCloseConsoleScreen(int index, ScreenPtr pScreen)
{
    myPrivate *priv, *last;

    for (last = priv = pScreen->devPrivates[dmxScreenPrivateIndex].ptr;
         priv;
         priv = priv->next) dmxCloseConsole(last = priv);
    
    DMX_UNWRAP(CloseScreen, last, pScreen);
    return pScreen->CloseScreen(index, pScreen);
}

static Cursor dmxConsoleCreateEmptyCursor(myPrivate *priv)
{
    char                 noCursorData[] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    Pixmap               pixmap;
    Cursor               cursor;
    XColor               color, tmpColor;

                                 /* Create empty cursor for window */
    pixmap = XCreateBitmapFromData(priv->display, priv->window,
                                   noCursorData, 8, 8);
    if (!XAllocNamedColor(priv->display,
                          DefaultColormap(priv->display,
                                          DefaultScreen(priv->display)),
                          "black",
                          &color,
                          &tmpColor))
        dmxLog(dmxFatal, "Cannot allocate color for cursor\n");
    cursor = XCreatePixmapCursor(priv->display, pixmap, pixmap,
                                 &color, &color, 0, 0);
    XFreePixmap(priv->display, pixmap);
    return cursor;
}

void dmxConsoleInit(DevicePtr pDev)
{
    GETPRIVFROMPDEV;
    DMXInputInfo         *dmxInput = dmxLocal->dmxInput;
    int                  screen;
    int                  i;
    int                  consWidth, consHeight;
    unsigned long        mask;
    XSetWindowAttributes attribs;
    Display              *dsp;
    Window               win;
    XGCValues            gcvals;
    XColor               color;
    XClassHint           class_hints;
    unsigned long        tmp;

    if (dmxLocal->type == DMX_LOCAL_MOUSE)    priv->mou = pDev;
    if (dmxLocal->type == DMX_LOCAL_KEYBOARD) priv->kbd = pDev;
    if (priv->initialized++) return; /* Only do once for mouse/keyboard pair */

    if (!(dsp = priv->display = XOpenDisplay(dmxInput->name)))
        dmxLog(dmxFatal, "dmxOpenConsole: cannot open console display %s\n",
               dmxInput->name);

    /* Private initialization using computed values or constants. */
    priv->xScale             = 1.0;
    priv->yScale             = 1.0;
    priv->initPointerX       = scalex(priv, priv->width / 2);
    priv->initPointerY       = scaley(priv, priv->height / 2);
    priv->eventMask          = (ButtonPressMask
                                | ButtonReleaseMask
                                | PointerMotionMask
                                | EnterWindowMask
                                | LeaveWindowMask
                                | KeyPressMask
                                | KeyReleaseMask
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
    
    consWidth  = scalex(priv, priv->width);
    consHeight = scaley(priv, priv->height);

    mask = CWBackPixel | CWEventMask | CWColormap | CWOverrideRedirect;
    attribs.colormap = DefaultColormap(dsp, screen);
    if (XParseColor(dsp, attribs.colormap, CONSOLE_BG_COLOR, &color)
        && XAllocColor(dsp, attribs.colormap, &color)) {
	attribs.background_pixel = color.pixel;
    } else 
        attribs.background_pixel = WhitePixel(dsp, screen);

    attribs.event_mask        = priv->eventMask;
    attribs.override_redirect = FALSE;
    
    win = priv->window = XCreateWindow(dsp,
                                       RootWindow(dsp, screen),
                                       0, 0, consWidth, consHeight,
                                       0,
                                       DefaultDepth(dsp, screen),
                                       InputOutput,
                                       DefaultVisual(dsp, screen),
                                       mask, &attribs);

                                /* Set up properties */
    XStoreName(dsp, win, DMX_CONSOLE_NAME);
    class_hints.res_name  = DMX_RES_NAME;
    class_hints.res_class = DMX_RES_CLASS;
    XSetClassHint(dsp, win, &class_hints);


                                /* Map the window */
    XMapWindow(dsp, win);

                                /* Create cursors */
    priv->cursorNormal  = XCreateFontCursor(priv->display, XC_circle);
    priv->cursorGrabbed = XCreateFontCursor(priv->display, XC_spider);
    priv->cursorEmpty   = dmxConsoleCreateEmptyCursor(priv);
    XDefineCursor(priv->display, priv->window, priv->cursorNormal);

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

    tmp               = gcvals.background;
    gcvals.background = gcvals.foreground;
    gcvals.foreground = tmp;
    priv->gcRev = XCreateGC(dsp, win, mask, &gcvals);
    
    gcvals.background = gcvals.foreground;
    if (XParseColor(dsp, attribs.colormap, CONSOLE_SCREEN_CUR_COLOR, &color)
        && XAllocColor(dsp, attribs.colormap, &color)) {
        gcvals.foreground = color.pixel;
    } else
        gcvals.foreground = BlackPixel(dsp, screen);
    priv->gcCur = XCreateGC(dsp, win, mask, &gcvals);

    dmxConsoleDraw(priv, 1);

    if (screenInfo.screens[0]->devPrivates[dmxScreenPrivateIndex].ptr)
        priv->next = (screenInfo.screens[0]
                      ->devPrivates[dmxScreenPrivateIndex].ptr);
    else 
        DMX_WRAP(CloseScreen, dmxCloseConsoleScreen,
                 priv, screenInfo.screens[0]);
    screenInfo.screens[0]->devPrivates[dmxScreenPrivateIndex].ptr = priv;
}

void dmxConsoleMouGetInfo(DevicePtr pDev, DMXLocalInitInfoPtr info)
{
    info->buttonClass      = 1;
    dmxCommonMouGetMap(pDev, info->map, &info->numButtons);
    info->valuatorClass    = 1;
    info->numAxes          = 2;
    info->mode             = 0; /* Relative */
    info->minval           = 0;
    info->maxval           = 0;
    info->res              = 1;
    info->minres           = 0;
    info->maxres           = 1;
    info->ptrFeedbackClass = 1;
}

void dmxConsoleKbdGetInfo(DevicePtr pDev, DMXLocalInitInfoPtr info)
{
    info->keyboard         = 1;
    info->keyClass         = 1;
    dmxCommonKbdGetMap(pDev, &info->keySyms, info->modMap);
    info->focusClass       = 1;
    info->kbdFeedbackClass = 1;
}

int dmxConsoleFunctions(pointer private, DMXFunctionType function)
{
    GETONLYPRIVFROMPRIVATE;

    switch (function) {
    case DMX_FUNCTION_FINE:
        if (priv->fine) {
            priv->fine = 0;
            dmxConsoleClearCursor(priv, priv->globalX, priv->globalY);
            XDefineCursor(priv->display, priv->window,
                          priv->grabbed
                          ? priv->cursorGrabbed
                          : priv->cursorNormal);
            XWarpPointer(priv->display, priv->window, priv->window,
                         0, 0, 0, 0,
                         scalex(priv, priv->globalX),
                         scaley(priv, priv->globalY));
            XSync(priv->display, False); /* Not a backend display */
        } else {
            priv->fine = 1;
            XRaiseWindow(priv->display, priv->window);
            XDefineCursor(priv->display, priv->window, priv->cursorEmpty);
            dmxConsoleUpdateFineCursor(priv);
        }
        return 1;
    case DMX_FUNCTION_GRAB:
        if (priv->grabbed) {
            XUngrabKeyboard(priv->display, CurrentTime);
            XUngrabPointer(priv->display, CurrentTime);
            XDefineCursor(priv->display, priv->window,
                          priv->fine
                          ? priv->cursorEmpty
                          : priv->cursorNormal);
        } else {
            if (XGrabPointer(priv->display, priv->window, True,
                             0, GrabModeAsync, GrabModeAsync, priv->window,
                             None, CurrentTime)) {
                dmxLog(dmxError, "XGrabPointer failed\n");
                return 0;
            }
            if (XGrabKeyboard(priv->display, priv->window, True,
                              GrabModeAsync, GrabModeAsync, CurrentTime)) {
                dmxLog(dmxError, "XGrabKeyboard failed\n");
                XUngrabPointer(priv->display, CurrentTime);
                return 0;
            }
            XDefineCursor(priv->display, priv->window,
                          priv->fine
                          ? priv->cursorEmpty
                          : priv->cursorGrabbed);
        }
        priv->grabbed = !priv->grabbed;
        if (priv->fine) dmxConsoleUpdateFineCursor(priv);
        return 1;
    case DMX_FUNCTION_TERMINATE:
        return 1;
    default:
        return 0;
    }
}
