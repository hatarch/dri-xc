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
 *
 */

#define DEBUG 0

#include "X.h"

#include "inputstr.h"
#include "input.h"
#include "mipointer.h"
#include "mi.h"

#include "dmx.h"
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

Window dmxConsoleWindow;
XlibGC dmxConsoleGC;

static long consoleEventMask = 0;
static double xScale = 1.0;
static double yScale = 1.0;
static int dmxWidth = 0;
static int dmxHeight = 0;

static void dmxConsoleWakeupHandler(pointer, int, pointer);
static Bool dmxCloseConsole(int i, ScreenPtr pScreen);

#ifdef CROSS_SCREENS_HERE
static int lastScreen = -1;
#endif

static CARD32 lastEventTime = 0;

static CloseScreenProcPtr closeScreen = NULL;

static void
DrawConsole(void)
{
    int i;
    unsigned long mask;
    XGCValues gcvals;
    unsigned long savedPixel;

    XClearWindow(dmxConsoleDisplay, dmxConsoleWindow);

    /* Draw screen backgrounds. */
    mask = GCForeground | GCBackground;
    XGetGCValues(dmxConsoleDisplay, dmxConsoleGC, mask, &gcvals);
    savedPixel = gcvals.foreground;
    gcvals.foreground = gcvals.background;
    XChangeGC(dmxConsoleDisplay, dmxConsoleGC, GCForeground, &gcvals);
    for (i = 0; i < dmxNumScreens; i++) {
	XFillRectangle(dmxConsoleDisplay, dmxConsoleWindow, dmxConsoleGC,
		       (int)(xScale * dixScreenOrigins[i].x),
		       (int)(yScale * dixScreenOrigins[i].y),
		       (int)(xScale * screenInfo.screens[i]->width),
		       (int)(yScale * screenInfo.screens[i]->height));
    }

    /* Draw screen outlines. */
    gcvals.foreground = savedPixel;
    XChangeGC(dmxConsoleDisplay, dmxConsoleGC, GCForeground, &gcvals);
    for (i = 0; i < dmxNumScreens; i++) {
	XDrawRectangle(dmxConsoleDisplay, dmxConsoleWindow, dmxConsoleGC,
		       (int)(xScale * dixScreenOrigins[i].x),
		       (int)(yScale * dixScreenOrigins[i].y),
		       (int)(xScale * screenInfo.screens[i]->width),
		       (int)(yScale * screenInfo.screens[i]->height));
    }
    XSync(dmxConsoleDisplay, False);
}

Bool
dmxOpenConsole(const char *name)
{
    int screen;
    int consWidth, consHeight;
    int i;
    unsigned long mask;
    XSetWindowAttributes attribs;
    XGCValues gcvals;
    XColor color;

    if (!(dmxConsoleDisplay = XOpenDisplay(name))) {
	ErrorF("dmxOpenConsole: Warning: cannot open console display \"%s\"\n",
		name);
	return FALSE;
    }

    screen = DefaultScreen(dmxConsoleDisplay);
    consWidth = DisplayWidth(dmxConsoleDisplay, screen) *
			CONSOLE_NUM / CONSOLE_DEN;
    consHeight = DisplayHeight(dmxConsoleDisplay, screen) *
			CONSOLE_NUM / CONSOLE_DEN;

    for (i = 0; i < dmxNumScreens; i++) {
	if (dixScreenOrigins[i].x + screenInfo.screens[i]->width > dmxWidth)
	    dmxWidth = dixScreenOrigins[i].x + screenInfo.screens[i]->width;
	if (dixScreenOrigins[i].y + screenInfo.screens[i]->height > dmxHeight)
	    dmxHeight = dixScreenOrigins[i].y + screenInfo.screens[i]->height;
    }

    if ((double)consWidth / (double)dmxWidth <
	(double)consHeight / (double)dmxHeight)
	xScale = yScale = (double)consWidth / (double)dmxWidth;
    else
	xScale = yScale = (double)consHeight / (double)dmxHeight;

    consWidth = (int)(xScale * dmxWidth);
    consHeight = (int)(yScale * dmxHeight);

    mask = CWBackPixel | CWEventMask | CWColormap | CWOverrideRedirect;
    attribs.colormap = DefaultColormap(dmxConsoleDisplay, screen);
    if (XParseColor(dmxConsoleDisplay, attribs.colormap,
		    CONSOLE_BG_COLOR, &color) &&
	XAllocColor(dmxConsoleDisplay, attribs.colormap, &color)) {
	attribs.background_pixel = color.pixel;
    } else 
	attribs.background_pixel = WhitePixel(dmxConsoleDisplay, screen);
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

    dmxConsoleWindow = XCreateWindow(dmxConsoleDisplay,
				     DefaultRootWindow(dmxConsoleDisplay),
				     0, 0, consWidth, consHeight,
				     0,
				     DefaultDepth(dmxConsoleDisplay, screen),
				     InputOutput,
				     DefaultVisual(dmxConsoleDisplay, screen),
				     mask, &attribs);

    XStoreName(dmxConsoleDisplay, dmxConsoleWindow, DMX_CONSOLE_NAME);

    /* XXX Set a cursor for the window. */

    /* Map the window. */
    XMapWindow(dmxConsoleDisplay, dmxConsoleWindow);

    /* Create GC */
    mask = (GCFunction | GCPlaneMask | GCClipMask | GCForeground |
	    GCBackground | GCLineWidth | GCLineStyle | GCCapStyle |
	    GCFillStyle);
    gcvals.function = GXcopy;
    gcvals.plane_mask = AllPlanes;
    gcvals.clip_mask = None;
    if (XParseColor(dmxConsoleDisplay, attribs.colormap,
		    CONSOLE_SCREEN_FG_COLOR, &color) &&
	XAllocColor(dmxConsoleDisplay, attribs.colormap, &color)) {
	gcvals.foreground = color.pixel;
    } else
	gcvals.foreground = BlackPixel(dmxConsoleDisplay, screen);
    if (XParseColor(dmxConsoleDisplay, attribs.colormap,
		    CONSOLE_SCREEN_BG_COLOR, &color) &&
	XAllocColor(dmxConsoleDisplay, attribs.colormap, &color)) {
	gcvals.background = color.pixel;
    } else
	gcvals.background = WhitePixel(dmxConsoleDisplay, screen);
    gcvals.line_width = 0;
    gcvals.line_style = LineSolid;
    gcvals.cap_style = CapNotLast;
    gcvals.fill_style = FillSolid;

    dmxConsoleGC = XCreateGC(dmxConsoleDisplay, dmxConsoleWindow,
			     mask, &gcvals);

    DrawConsole();
    consoleEventMask = ExposureMask | ResizeRedirectMask;
    AddEnabledDevice(XConnectionNumber(dmxConsoleDisplay));
    /* A handler to check events. */
    RegisterBlockAndWakeupHandlers((BlockHandlerProcPtr)NoopDDA,
				   dmxConsoleWakeupHandler, NULL);

    /* Wrap screen 0's CloseScreen */
    closeScreen = screenInfo.screens[0]->CloseScreen;
    screenInfo.screens[0]->CloseScreen = dmxCloseConsole;
    
    return TRUE;
}

static void
dmxConsoleProcessInputEvents(void)
{
    mieqProcessInputEvents();
    miPointerUpdate();
}

void
dmxConsoleInitInput(int argc, char **argv)
{
    DeviceIntPtr pKeyboard, pPointer;

    pPointer = AddInputDevice(dmxPointerProc, TRUE);
    pKeyboard = AddInputDevice(dmxKeyboardProc, TRUE);
    RegisterPointerDevice(pPointer);
    RegisterKeyboardDevice(pKeyboard);
    miRegisterPointerDevice(screenInfo.screens[0], pPointer);
    mieqInit(&pKeyboard->public, &pPointer->public);
    dmxInputRec.display = dmxConsoleDisplay;
    dmxInputRec.window = dmxConsoleWindow;
    dmxInputRec.pEventMask = &consoleEventMask;
    dmxInputRec.processInputEvents = dmxConsoleProcessInputEvents;
    dmxInputRec.dmxScreen = NULL;
    dmxInputRec.initPointerX = (int)(xScale * dmxScreens[0].width / 2);
    dmxInputRec.initPointerY = (int)(yScale * dmxScreens[0].height / 2);
    consoleEventMask |= (EnterWindowMask | LeaveWindowMask);
}

static int
FindPointerScreen(int x, int y)
{
    int i;
    int x1, y1;

    x1 = (int)(x / xScale);
    y1 = (int)(y / yScale);

    for (i = 0; i < dmxNumScreens; i++) {
	if ((x1 >= dixScreenOrigins[i].x) &&
	    (x1 < dixScreenOrigins[i].x + screenInfo.screens[i]->width) &&
	    (y1 >= dixScreenOrigins[i].y) &&
	    (y1 < dixScreenOrigins[i].y + screenInfo.screens[i]->height))
	    return i;
    }
    return -1;
}
    
static void
CollectCursorEvents(void)
{
    XEvent X;
    xEvent x;
    int screen;
    XSetWindowAttributes attribs;

    while (XCheckWindowEvent(dmxConsoleDisplay, dmxConsoleWindow,
			     consoleEventMask, &X)) {
#if DEBUG > 2
	ErrorF("Console event type %d\n", X.type);
#endif
	switch(X.type) {
	case Expose:
	    if (X.xexpose.count == 0) {
		DrawConsole();
	    }
	    break;
	case ResizeRequest:
	    xScale = (double)X.xresizerequest.width / (double)dmxWidth;
	    yScale = (double)X.xresizerequest.height / (double)dmxHeight;
	    attribs.override_redirect = True;
	    XChangeWindowAttributes(dmxConsoleDisplay, dmxConsoleWindow,
				    CWOverrideRedirect, &attribs);
	    XResizeWindow(dmxConsoleDisplay, dmxConsoleWindow,
			  X.xresizerequest.width, X.xresizerequest.height);
	    DrawConsole();
	    attribs.override_redirect = False;
	    XChangeWindowAttributes(dmxConsoleDisplay, dmxConsoleWindow,
				    CWOverrideRedirect, &attribs);
	    break;
	case EnterNotify:
	case LeaveNotify:
	    break;

	case KeyPress:
	    x.u.u.type = KeyPress;
	    x.u.u.detail = X.xkey.keycode;
	    x.u.keyButtonPointer.time = lastEventTime = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;

	case KeyRelease:
	    x.u.u.type = KeyRelease;
	    x.u.u.detail = X.xkey.keycode;
	    x.u.keyButtonPointer.time = lastEventTime = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;

	case ButtonPress:
	    x.u.u.type = ButtonPress;
	    x.u.u.detail = X.xbutton.button;
	    x.u.keyButtonPointer.time = lastEventTime = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;
      
	case ButtonRelease:
	    x.u.u.type = ButtonRelease;
	    x.u.u.detail = X.xbutton.button;
	    x.u.keyButtonPointer.time = lastEventTime = GetTimeInMillis();
	    mieqEnqueue(&x);
	    break;
      
	case MotionNotify:
#ifdef CROSS_SCREENS_HERE
	    x.u.u.type = MotionNotify;
	    screen = FindPointerScreen(X.xmotion.x, X.xmotion.y);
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
	    x.u.keyButtonPointer.time = lastEventTime = GetTimeInMillis();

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
	    screen = FindPointerScreen(X.xmotion.x, X.xmotion.y);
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
	    x.u.keyButtonPointer.time = lastEventTime = GetTimeInMillis();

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


void
dmxConsoleWakeupHandler(pointer blockData, int result, pointer pReadMask)
{
    CollectCursorEvents();
}

void
dmxCloseConsoleDisplay()
{
    XCloseDisplay(dmxConsoleDisplay);
}

static Bool
dmxCloseConsole(int index, ScreenPtr pScreen)
{
    pScreen->CloseScreen = closeScreen;
    dmxCloseConsoleDisplay();
    return pScreen->CloseScreen(index, pScreen);
}

