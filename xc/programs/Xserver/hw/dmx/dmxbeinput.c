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
 *
 */

#define DEBUG 0

/* Core devices on the back end X server -- like Xnest. */

#include "inputstr.h"
#include "input.h"
#include "keysym.h"
#include "mipointer.h"
#include "mi.h"
#include "scrnintstr.h"

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxbeinput.h"
#include "dmxbepointer.h"
#include "dmxbekeyboard.h"

#include "XInput.h"

static Bool dmxEventPredicate(Display *display, XEvent *event, char *args) {
    return TRUE;
}

static void dmxCollectEvents(DMXInputInfo *dmxInput)
{
    XEvent X;
    xEvent x;
    int    curX, curY;

    if (dmxInput->lastX < 0 || dmxInput->lastY < 0) {
	dmxInput->lastX = dmxInput->width / 2;
	dmxInput->lastY = dmxInput->height / 2;
    }
    while (XCheckIfEvent(dmxInput->display, &X, dmxEventPredicate, NULL)) {
	switch (X.type) {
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
	    x.u.u.type = MotionNotify;
	    miPointerPosition(&curX, &curY);
	    x.u.keyButtonPointer.rootX = curX + (X.xmotion.x-dmxInput->lastX);
	    x.u.keyButtonPointer.rootY = curY + (X.xmotion.y-dmxInput->lastY);
#if DEBUG
	    dmxLog(dmxDebug,
                   "dmxCollectEvents: cursor position is (%4d, %3d)\n",
                   curX, curY);
	    dmxLog(dmxDebug,
                   "dmxCollectEvents: BE X, Y was (%4d, %3d) is (%4d, %3d), "
		   "FE X, Y is (%4d, %3d)\n",
		   lastX, lastY, X.xmotion.x, X.xmotion.y,
		   x.u.keyButtonPointer.rootX, x.u.keyButtonPointer.rootY);
#endif
	    dmxInput->lastX = X.xmotion.x;
	    dmxInput->lastY = X.xmotion.y;
	    x.u.keyButtonPointer.time = GetTimeInMillis();
	    
	    mieqEnqueue(&x);
	    miPointerAbsoluteCursor(x.u.keyButtonPointer.rootX,
				    x.u.keyButtonPointer.rootY,
				    x.u.keyButtonPointer.time);
	    break;

#if 0
	case FocusIn:
	case FocusOut:
	case KeymapNotify:
	case EnterNotify:
#endif

	default:
            dmxLog(dmxWarning, "Unhandled event (%d): %s\n",
                   X.type, dmxEventName(X.type));
	    break;
	}
	
    }
}

static void dmxBlockHandler(pointer blockData, OSTimePtr pTimeout,
                            pointer pReadMask)
{
}

static void dmxWakeupHandler(pointer blockData, int result, pointer pReadMask)
{
    DMXInputInfo *dmxInput = blockData;
    
    dmxCollectEvents(dmxInput);
}

static void dmxBackEndProcessInputEvents(DMXInputInfo *dmxInput)
{
    mieqProcessInputEvents();
    miPointerUpdate();
    if ((dmxInput->lastX != dmxInput->width / 2)
        || (dmxInput->lastY != dmxInput->height / 2)) {
	dmxInput->lastX = dmxInput->width / 2;
	dmxInput->lastY = dmxInput->height / 2;
	XWarpPointer(dmxInput->display, dmxInput->window, dmxInput->window,
		     0, 0, 0, 0, dmxInput->lastX, dmxInput->lastY);
    }
}

/* dmxBackEndInitDisplay initializes a display for input that is not
 * used as an output display. This function should fill in the same
 * information as does dmxBackEndInitFromScreen. */

static void dmxBackEndInitDisplay(DMXInputInfo *dmxInput)
{
    XWindowAttributes attribs;
    
    if (!(dmxInput->display = XOpenDisplay(dmxInput->name)))
        dmxLog(dmxFatal,
               "dmxBackEndInitDisplay: Unable to open display %s\n",
               dmxInput->name);
    
    XGetWindowAttributes(dmxInput->display,
                         DefaultRootWindow(dmxInput->display), &attribs);

                                /* FIXME: this doesn't work -- open a
                                 * window instead. */
    dmxInput->window        = DefaultRootWindow(dmxInput->display);
    dmxInput->width         = attribs.width;
    dmxInput->height        = attribs.height;
    dmxInput->dmxScreen     = NULL;
    dmxInput->dmxConsole    = NULL;
    dmxLogInput(dmxInput, "Using %dx%d display %s for input\n",
                dmxInput->width, dmxInput->height, dmxInput->name);
    dmxLog(dmxWarning,
           "Using non-backend X server for input is currently unsupported\n");
}

/* dmxBackEndInitFromScreen copies information from an already
 * initialized display (i.e., one of the backend displays).  This
 * function should fill in the same information as does
 * dmxBackEndInitDisplay. */

static void dmxBackEndInitFromScreen(DMXInputInfo *dmxInput,
                                     DMXScreenInfo *dmxScreen)
{
    dmxInput->display            = dmxScreen->display;
    dmxInput->window             = dmxScreen->window;
    dmxInput->width              = dmxScreen->width;
    dmxInput->height             = dmxScreen->height;
    dmxInput->dmxScreen          = dmxScreen;
    dmxInput->dmxConsole         = NULL;
}

void dmxBackEndInitInput(DMXInputInfo *dmxInput)
{
    DeviceIntPtr      pKeyboard, pPointer;
    XExtensionVersion *ext;
    XDeviceInfo       *devices;
    DMXScreenInfo     *dmxScreen;
    int               num;
    int               i;

    /* Fill in dmxInput either from an existing display or by opening a
     * new display. */
    for (i = 0,dmxScreen = &dmxScreens[0]; i<dmxNumScreens; i++,dmxScreen++) {
        if (!strcmp(dmxInput->name, dmxScreen->name)) {
            dmxBackEndInitFromScreen(dmxInput, dmxScreen);
            break;
        }
    }
    if (i >= dmxNumScreens) dmxBackEndInitDisplay(dmxInput);
    
    /* Finish dmxInput initialization using computed values or constants. */
    dmxInput->initPointerX       = dmxInput->width / 2;
    dmxInput->initPointerY       = dmxInput->height / 2;
    dmxInput->pEventMask         = &dmxInput->eventMask;
    dmxInput->processInputEvents = dmxBackEndProcessInputEvents;
    dmxInput->eventMask          = 0;
    dmxInput->lastX              = -1;
    dmxInput->lastY              = -1;

    /* Print out information about the XInput Extension. */
    ext = XGetExtensionVersion(dmxInput->display, INAME);
    if (ext && ext != (XExtensionVersion *)NoSuchExtension) {
        dmxLogInput(dmxInput, "%s version %d.%d\n",
                    INAME, ext->major_version, ext->minor_version);
        devices = XListInputDevices(dmxInput->display, &num);
        if (num)
            dmxLogInput(dmxInput, "Extended devices:\n");
        for (i = 0; i < num; i++) {
            const char *kind = "Unknown";
            switch (devices[i].use) {
            case IsXPointer:         kind = "XPointer";         break;
            case IsXKeyboard:        kind = "XKeybaord";        break;
            case IsXExtensionDevice: kind = "XExtensionDevice"; break;
            }
            dmxLogInput(dmxInput, "  \"%s\": %s\n",
                        devices[i].name ? devices[i].name : "<noname>", kind);
        }
        XFreeDeviceList(devices);
    }

    /* Register devices. */
    pPointer = AddInputDevice(dmxPointerProc, TRUE);
    pKeyboard = AddInputDevice(dmxKeyboardProc, TRUE);
    RegisterPointerDevice(pPointer);
    RegisterKeyboardDevice(pKeyboard);
    miRegisterPointerDevice(screenInfo.screens[0], pPointer);
    mieqInit(&pKeyboard->public, &pPointer->public);

    pKeyboard->public.devicePrivate = dmxInput;
    pPointer->public.devicePrivate  = dmxInput;

    AddEnabledDevice(XConnectionNumber(dmxInput->display));
    RegisterBlockAndWakeupHandlers(dmxBlockHandler, dmxWakeupHandler,
                                   dmxInput);

    dmxLogInput(dmxInput, "Keyboard: %s; Pointer: %s\n",
                pKeyboard->name, pPointer->name);
}
