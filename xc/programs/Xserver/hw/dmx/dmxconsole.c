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
 *   David H. Dawes <dawes@xfree86.org>
 *   Kevin E. Martin <kem@redhat.com>
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#define DEBUG 0

#include "X.h"

#include "inputstr.h"
#include "input.h"
#include "mipointer.h"
#include "mi.h"

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxconsole.h"
#include "dmxbepointer.h"
#include "dmxbekeyboard.h"

#include "globals.h"

#define CONSOLE_NUM 3
#define CONSOLE_DEN 4
#define DMX_CONSOLE_NAME "DMX Console"
#define CONSOLE_BG_COLOR "gray75"
#define CONSOLE_FG_COLOR "black"
#define CONSOLE_SCREEN_BG_COLOR "white"
#define CONSOLE_SCREEN_FG_COLOR "black"

static void dmxDrawConsole(DMXConsoleInfo *dmxConsole)
{
    Display       *dsp   = dmxConsole->display;
    Window        win    = dmxConsole->window;
    XlibGC        gc     = dmxConsole->gc;
    double        xScale = dmxConsole->xScale;
    double        yScale = dmxConsole->yScale;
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

static int dmxFindPointerScreen(DMXConsoleInfo *dmxConsole, int x, int y)
{
    int i;
    int x1, y1;

    x1 = (int)(x / dmxConsole->xScale);
    y1 = (int)(y / dmxConsole->yScale);

    for (i = 0; i < dmxNumScreens; i++) {
	if ((x1 >= dixScreenOrigins[i].x) &&
	    (x1 < dixScreenOrigins[i].x + screenInfo.screens[i]->width) &&
	    (y1 >= dixScreenOrigins[i].y) &&
	    (y1 < dixScreenOrigins[i].y + screenInfo.screens[i]->height))
	    return i;
    }
    return -1;
}
    
static void dmxCollectCursorEvents(DMXConsoleInfo *dmxConsole)
{
    Display              *dsp   = dmxConsole->display;
    Window               win    = dmxConsole->window;
    int                  width  = dmxConsole->width;
    int                  height = dmxConsole->height;
    XEvent               X;
    xEvent               x;
    int                  screen;
    XSetWindowAttributes attribs;

    while (XCheckWindowEvent(dsp, win, dmxConsole->eventMask, &X)) {
#if DEBUG > 2
	ErrorF("Console event type %d\n", X.type);
#endif
	switch(X.type) {
	case Expose:
	    if (X.xexpose.count == 0) dmxDrawConsole(dmxConsole);
	    break;
	case ResizeRequest:
	    dmxConsole->xScale = (double)X.xresizerequest.width / width;
	    dmxConsole->yScale = (double)X.xresizerequest.height / height;
	    attribs.override_redirect = True;
	    XChangeWindowAttributes(dsp, win, CWOverrideRedirect, &attribs);
	    XResizeWindow(dsp, win,
                          X.xresizerequest.width, X.xresizerequest.height);
	    dmxDrawConsole(dmxConsole);
	    attribs.override_redirect = False;
	    XChangeWindowAttributes(dsp, win, CWOverrideRedirect, &attribs);
	    break;
	case EnterNotify:
	case LeaveNotify:
	    break;

	case KeyPress:
	    x.u.u.type = KeyPress;
	    x.u.u.detail = X.xkey.keycode;
	    x.u.keyButtonPointer.time = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;

	case KeyRelease:
	    x.u.u.type = KeyRelease;
	    x.u.u.detail = X.xkey.keycode;
	    x.u.keyButtonPointer.time = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;

	case ButtonPress:
	    x.u.u.type = ButtonPress;
	    x.u.u.detail = X.xbutton.button;
	    x.u.keyButtonPointer.time = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;
      
	case ButtonRelease:
	    x.u.u.type = ButtonRelease;
	    x.u.u.detail = X.xbutton.button;
	    x.u.keyButtonPointer.time = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;
      
	case MotionNotify:
#ifdef CROSS_SCREENS_HERE
	    x.u.u.type = MotionNotify;
	    screen = dmxFindPointerScreen(dmxConsole,
                                          X.xmotion.x, X.xmotion.y);
	    if (screen == -1) {
		lastScreen = -1;
		break;
	    }
	    x.u.keyButtonPointer.rootX = (int)(X.xmotion.x / xScale) -
						dixScreenOrigins[screen].x;
	    x.u.keyButtonPointer.rootY = (int)(X.xmotion.y / yScale) -
						dixScreenOrigins[screen].y;
#if DEBUG > 1
	    ErrorF("CollectCursorEvents: cons X, Y is (%4d, %3d), "
		   "FE X, Y is (%4d, %3d)\n",
		   X.xmotion.x, X.xmotion.y,
		   x.u.keyButtonPointer.rootX, x.u.keyButtonPointer.rootY);
#endif
	    x.u.keyButtonPointer.time = GetTimeInMillis();

	    if (screen != lastScreen) {
		/*
		 * XXX This method for changing the pointer screen works
		 * most of the time, but sometimes it fails.  This needs
		 * further investigation.
		 *
		 * (The method is calling miPointerSetNewScreen() then
		 * miPointerWarpCursor().  The motion event gets queued
		 * by doing this, so don't call mieqEnqeue directly.)
		 */
#if DEBUG
		ErrorF("CollectCursorEvents: Screen change: %2d -> %d\n",
			lastScreen, screen);
#endif
		miPointerSetNewScreen(screen,
				      x.u.keyButtonPointer.rootX,
				      x.u.keyButtonPointer.rootY);
		miPointerWarpCursor(screenInfo.screens[screen],
				      x.u.keyButtonPointer.rootX,
				      x.u.keyButtonPointer.rootY);
		lastScreen = screen;
	    } else {
		mieqEnqueue(&x);
		miPointerAbsoluteCursor(x.u.keyButtonPointer.rootX,
				    x.u.keyButtonPointer.rootY,
				    x.u.keyButtonPointer.time);
	    }
#else
	    /* This checks if the pointer is in a "dead" area. */
	    screen = dmxFindPointerScreen(dmxConsole,
                                          X.xmotion.x, X.xmotion.y);
	    if (screen == -1) {
		break;
	    }
	    /*
	     * Find the screen the pointer was on and deliver the pointer
	     * position based on its origin.  If the new position
	     * is beyond it's bounds, the mipointer code will handle changing
	     * to the new screen.  This is more reliable than the method
	     * above where changing the screen is handled by calling
	     * miPointerSetNewScreen() and miPointerWarpCursor().
	     */
	    screen = miPointerCurrentScreen()->myNum;
	    x.u.u.type = MotionNotify;
	    x.u.keyButtonPointer.rootX = ((int)(X.xmotion.x
                                                / dmxConsole->xScale)
                                          - dixScreenOrigins[screen].x);
	    x.u.keyButtonPointer.rootY = ((int)(X.xmotion.y
                                                / dmxConsole->yScale)
                                          - dixScreenOrigins[screen].y);
#if DEBUG > 1
	    ErrorF("CollectCursorEvents: cons X, Y is (%4d, %3d), "
		   "FE X, Y is (%4d, %3d)\n",
		   X.xmotion.x, X.xmotion.y,
		   x.u.keyButtonPointer.rootX, x.u.keyButtonPointer.rootY);
#endif
	    x.u.keyButtonPointer.time = GetTimeInMillis();

	    mieqEnqueue(&x);
	    miPointerAbsoluteCursor(x.u.keyButtonPointer.rootX,
				    x.u.keyButtonPointer.rootY,
				    x.u.keyButtonPointer.time);
#endif
	    break;

	default:
	    ErrorF("Unhanded Console event: %d\n", X.type);
	    break;
	}
    }
}

static void dmxConsoleWakeupHandler(pointer blockData, int result,
                                    pointer pReadMask)
{
    DMXConsoleInfo *dmxConsole = blockData;
    
    dmxCollectCursorEvents(dmxConsole);
}

void dmxCloseConsole(DMXConsoleInfo *dmxConsole)
{
    if (dmxConsole->display) XCloseDisplay(dmxConsole->display);
    dmxConsole->display = NULL;
}

static Bool dmxCloseConsoleScreen(int index, ScreenPtr pScreen)
{
    DMXConsoleInfo *dmxConsole = &dmxConsoles[0]; /* FIXME: use devprivate */
    
    pScreen->CloseScreen = dmxConsole->CloseScreen;
    dmxCloseConsole(dmxConsole);
    return pScreen->CloseScreen(index, pScreen);
}

Bool dmxOpenConsole(DMXConsoleInfo *dmxConsole)
{
    Display              *dsp;
    Window               win;
    int                  screen;
    int                  consWidth, consHeight;
    int                  i;
    unsigned long        mask;
    XSetWindowAttributes attribs;
    XGCValues            gcvals;
    XColor               color;

    if (!(dsp = dmxConsole->display = XOpenDisplay(dmxConsole->name))) {
        dmxLog(dmxWarning, "dmxOpenConsole: cannot open console display %s\n",
               dmxConsole->name);
	return FALSE;
    }

    /* Set up defaults */
    dmxConsole->xScale     = 1.0;
    dmxConsole->yScale     = 1.0;
    dmxConsole->lastScreen = -1;

    screen     = DefaultScreen(dsp);
    consWidth  = DisplayWidth(dsp, screen) * CONSOLE_NUM / CONSOLE_DEN;
    consHeight = DisplayHeight(dsp, screen) * CONSOLE_NUM / CONSOLE_DEN;

    for (i = 0; i < dmxNumScreens; i++) {
	if (dixScreenOrigins[i].x + screenInfo.screens[i]->width
            > dmxConsole->width)
	    dmxConsole->width = (dixScreenOrigins[i].x
                                    + screenInfo.screens[i]->width);
        
	if (dixScreenOrigins[i].y + screenInfo.screens[i]->height
            > dmxConsole->height)
	    dmxConsole->height = (dixScreenOrigins[i].y
                                  + screenInfo.screens[i]->height);
    }

    if ((double)consWidth / (double)dmxConsole->width <
	(double)consHeight / (double)dmxConsole->height)
	dmxConsole->xScale
            = dmxConsole->yScale
            = (double)consWidth / (double)dmxConsole->width;
    else
	dmxConsole->xScale
            = dmxConsole->yScale
            = (double)consHeight / (double)dmxConsole->height;

    consWidth = (int)(dmxConsole->xScale * dmxConsole->width);
    consHeight = (int)(dmxConsole->yScale * dmxConsole->height);

    mask = CWBackPixel | CWEventMask | CWColormap | CWOverrideRedirect;
    attribs.colormap = DefaultColormap(dsp, screen);
    if (XParseColor(dsp, attribs.colormap, CONSOLE_BG_COLOR, &color)
        && XAllocColor(dsp, attribs.colormap, &color)) {
	attribs.background_pixel = color.pixel;
    } else 
	attribs.background_pixel = WhitePixel(dsp, screen);
    attribs.event_mask = (ButtonPressMask |
			  ButtonReleaseMask |
			  PointerMotionMask |
			  EnterWindowMask |
			  LeaveWindowMask |
			  KeyPressMask |
			  KeyReleaseMask |
			  FocusChangeMask |
			  ExposureMask |
			  ResizeRedirectMask);
    attribs.override_redirect = FALSE;

    win = dmxConsole->window = XCreateWindow(dsp,
                                             DefaultRootWindow(dsp),
                                             0, 0, consWidth, consHeight,
                                             0,
                                             DefaultDepth(dsp, screen),
                                             InputOutput,
                                             DefaultVisual(dsp, screen),
                                             mask, &attribs);

    XStoreName(dsp, win, DMX_CONSOLE_NAME);

    /* XXX Set a cursor for the window. */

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

    dmxConsole->gc = XCreateGC(dsp, win, mask, &gcvals);

    dmxDrawConsole(dmxConsole);
    dmxConsole->eventMask = ExposureMask | ResizeRedirectMask;
    AddEnabledDevice(XConnectionNumber(dsp));
    /* A handler to check events. */
    RegisterBlockAndWakeupHandlers((BlockHandlerProcPtr)NoopDDA,
				   dmxConsoleWakeupHandler, dmxConsole);

    /* Wrap screen 0's CloseScreen */
    dmxConsole->CloseScreen = screenInfo.screens[0]->CloseScreen;
    screenInfo.screens[0]->CloseScreen = dmxCloseConsoleScreen;
    
    return TRUE;
}

static void dmxConsoleProcessInputEvents(DMXInputInfo *dmxInput)
{
    mieqProcessInputEvents();
    miPointerUpdate();
}

/* dmxConsoleInitInput initilized input from the console.  Checking for
 * dmxNumConsoles is done in InitOutput. */
void dmxConsoleInitInput(DMXInputInfo *dmxInput)
{
    DMXConsoleInfo *dmxConsole = &dmxConsoles[0]; /* FIXME */
    DeviceIntPtr   pKeyboard, pPointer;
    
    pPointer = AddInputDevice(dmxPointerProc, TRUE);
    pKeyboard = AddInputDevice(dmxKeyboardProc, TRUE);
    RegisterPointerDevice(pPointer);
    RegisterKeyboardDevice(pKeyboard);
    miRegisterPointerDevice(screenInfo.screens[0], pPointer);
    mieqInit(&pKeyboard->public, &pPointer->public);

    pKeyboard->public.devicePrivate = dmxInput;
    pPointer->public.devicePrivate  = dmxInput;

    dmxInput->display            = dmxConsole->display;
    dmxInput->window             = dmxConsole->window;
    dmxInput->pEventMask         = &dmxConsole->eventMask;
    dmxInput->processInputEvents = dmxConsoleProcessInputEvents;
    dmxInput->dmxScreen          = NULL;
    dmxInput->dmxConsole         = dmxConsole;
    dmxInput->initPointerX       = (int)(dmxConsole->xScale
                                         * dmxScreens[0].width / 2);
    dmxInput->initPointerY       = (int)(dmxConsole->yScale
                                         * dmxScreens[0].width / 2);
    dmxConsole->eventMask       |= (EnterWindowMask | LeaveWindowMask);

    dmxLogInput(dmxInput, "Keyboard: %s; Pointer: %s\n",
                pKeyboard->name, pPointer->name);
}
