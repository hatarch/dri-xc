/* $XFree86$ */
/*
 * Copyright 2002 Red Hat Inc., Durham, North Carolina.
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
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include "dmxinputinit.h"
#include "dmxevents.h"
#include "dmxcb.h"
#include "keysym.h"
#include "opaque.h"
#include "inputstr.h"
#include "mi.h"
#include "mipointer.h"

#ifdef XINPUT
#include "XI.h"
#include "XIproto.h"
#include "XIstubs.h"
#include "exglobals.h"
#endif

extern char dispatchException;
static int  dmxGlobalX, dmxGlobalY; /* Global cursor position */

#define DMX_EVENTS_DEBUG 0

static int dmxApplyFunctions(DMXInputInfo *dmxInput, DMXFunctionType f)
{
    int i;
    int rc = 0;

    for (i = 0; i < dmxInput->numDevs; i+= dmxInput->devs[i]->binding)
        if (dmxInput->devs[i]->functions)
            rc += dmxInput->devs[i]->functions(dmxInput->devs[i]->private, f);
    return rc;
}

static int dmxCheckFunctionKeys(DMXInputInfo *dmxInput, XEvent *X)
{
    unsigned int state  = X->xkey.state;
    KeySym       keySym = XLookupKeysym(&X->xkey, 0);
    
    if ((state & (ControlMask|Mod1Mask)) != (ControlMask|Mod1Mask)) return 0;

    switch (keySym) {
    case XK_g:
        if (X->xkey.type == KeyPress) dmxApplyFunctions(dmxInput, DMX_FUNCTION_GRAB);
        return 1;
    case XK_f:
        if (X->xkey.type == KeyPress) dmxApplyFunctions(dmxInput, DMX_FUNCTION_FINE);
        return 1;
    case XK_q:
        if (X->xkey.type == KeyPress)
            if (dmxApplyFunctions(dmxInput, DMX_FUNCTION_TERMINATE)) {
                dmxLog(dmxInfo, "User request for termination\n");
                dispatchException |= DE_TERMINATE;
            }
        return 1;
    }
    
    return 0;
}

int dmxCheckSpecialKeys(pointer p,
                        xEvent *xE,
                        KeySym keySym,
                        unsigned short state)
{
    DMXInputInfo *dmxInput = p;
    int          vt        = 0;
    
#if DMX_EVENTS_DEBUG > 1
    dmxLog(dmxDebug,
           "dmxCheckSpecialKeys: scan=0x%02x %s keySym=0x%04x state=0x%04x\n",
           xE->u.u.detail, xE->u.u.type == KeyPress ? "press" : "release",
           keySym, state);
#endif
    
    if ((state & (ControlMask|Mod1Mask)) != (ControlMask|Mod1Mask)) return 0;
    
    switch (keySym) {
    case XK_F1:
    case XK_F2:
    case XK_F3:
    case XK_F4:
    case XK_F5:
    case XK_F6:
    case XK_F7:
    case XK_F8:
    case XK_F9:
    case XK_F10:
        vt = keySym - XK_F1 + 1;
        break;

    case XK_F11:
    case XK_F12:
        vt = keySym - XK_F11 + 11;
        break;

    case XK_q:                  /* To avoid confusion  */
    case XK_BackSpace:
    case XK_Delete:
    case XK_KP_Delete:
        dmxLog(dmxInfo, "User request for termination\n");
        dispatchException |= DE_TERMINATE;
        return -1;              /* Terminate */
        break;
    }

    if (vt) {
        dmxLog(dmxInfo, "Request to switch to VT %d\n", vt);
        dmxInput->vt_switch_pending = vt;
        return vt;
    }

    return 0;                   /* Do nothing */
}

void dmxEnqueueRawEvent(xEvent *xE)
{
#if DMX_EVENTS_DEBUG > 1
    int x, y;
    
    miPointerPosition(&x, &y);
    dmxLog(dmxDebug, "dmxEnqueueRawEvent: Enqueuing 0x%0x @ %dx%d\n",
           xE->u.u.detail, x, y);
#endif
#if XTESTEXT1
    if (dmxXTestEvent(xE)) return;
#endif

    if (xE->u.u.type != MotionNotify) mieqEnqueue(xE);
    else {
        /* All MotionNotify events should be sent via dmxAbsoluteMotion
         * and dmxRelativeMotion -- no input driver should build motion
         * events by hand. */
        dmxLog(dmxError,
               "dmxEnqueueRawEvent: MotionNotify events not allowed here\n");
    }
}

void dmxEnqueueExtEvent(xEvent *xE)
{
    dmxLog(dmxDebug, "dmxEnqueueRawEvent: Enqueuing 0x%0x\n", xE->u.u.detail);
}

void dmxGetGlobalPosition(int *x, int *y)
{
    *x = dmxGlobalX;
    *y = dmxGlobalY;
}

static DMXScreenInfo *dmxFindFirstScreen(int x, int y)
{
    int i;

    for (i = 0; i < dmxNumScreens; i++) {
        DMXScreenInfo *dmxScreen = &dmxScreens[i];
        if (x >= dmxScreen->originX
            && x < dmxScreen->originX + dmxScreen->width
            && y >= dmxScreen->originY
            && y < dmxScreen->originY + dmxScreen->height) {
            return dmxScreen;
        }
    }
    return NULL;
}

static void _dmxAbsoluteMotion(int x, int y, int delta)
{
    DMXScreenInfo *dmxScreen;
    DMXInputInfo  *dmxInput;
    ScreenPtr     pScreen;
    int           localX;
    int           localY;
    int           i;

    if (dmxGlobalX == x && dmxGlobalY == y) return;
    
#if DMX_EVENTS_DEBUG
            dmxLog(dmxDebug,
                   "dmxAbsoluteMotion(%d,%d,%d) dmxGlobalX=%d dmxGlobalY=%d\n",
                   x, y, delta, dmxGlobalX, dmxGlobalY);
#endif

    dmxGlobalX = x;
    dmxGlobalY = y;

    if (dmxGlobalX < 0)                dmxGlobalX = 0;
    if (dmxGlobalY < 0)                dmxGlobalY = 0;
    if (dmxGlobalX >= dmxGlobalWidth)  dmxGlobalX = dmxGlobalWidth + delta;
    if (dmxGlobalY >= dmxGlobalHeight) dmxGlobalY = dmxGlobalHeight + delta;
    
    if ((dmxScreen = dmxFindFirstScreen(dmxGlobalX, dmxGlobalY))) {
        localX = dmxGlobalX - dmxScreen->originX;
        localY = dmxGlobalY - dmxScreen->originY;
        if ((pScreen = miPointerCurrentScreen())
            && pScreen->myNum == dmxScreen->index) {
                                /* Screen is old screen */
            miPointerAbsoluteCursor(localX, localY, GetTimeInMillis());
        } else {
                                /* Screen is new */
#if DMX_EVENTS_DEBUG
            dmxLog(dmxDebug, "   New screen: index=%d localX=%d localY=%d\n",
                   dmxScreen->index, localX, localY);
#endif
            miPointerSetNewScreen(dmxScreen->index, localX, localY);
            miPointerAbsoluteCursor(localX, localY, GetTimeInMillis());
        }
        miPointerPosition(&localX, &localY);

        if ((pScreen = miPointerCurrentScreen())) {
            dmxGlobalX = localX + dmxScreens[pScreen->myNum].originX;
            dmxGlobalY = localY + dmxScreens[pScreen->myNum].originY;
#if DMX_EVENTS_DEBUG
            dmxLog(dmxDebug,
                   "   Moved to dmxGlobalX=%d dmxGlobalY=%d"
                   " on screen inded=%d localX=%d localY=%d\n",
                   dmxGlobalX, dmxGlobalY,
                   dmxScreen ? dmxScreen->index : -1,
                   localX, localY);
#endif
        }
    }
                                /* Send updates down to all input drivers */
    for (i = 0, dmxInput = &dmxInputs[0]; i < dmxNumInputs; i++, dmxInput++) {
        int j;

        for (j = 0; j < dmxInput->numDevs; j += dmxInput->devs[j]->binding)
            if (dmxInput->devs[j]->update_position)
                dmxInput->devs[j]->update_position(dmxInput->devs[j]->private,
                                                   dmxGlobalX, dmxGlobalY);
    }
}

void dmxAbsoluteMotion(int x, int y)
{
    _dmxAbsoluteMotion(x, y, 0);
}

void dmxAbsoluteMotionConfined(int x, int y)
{
    _dmxAbsoluteMotion(x, y, -1);
}

void dmxRelativeMotion(int x, int y)
{
#if DMX_EVENTS_DEBUG
    dmxLog(dmxDebug, "dmxRelativeMotion: %d,%d (absolut=%d,%d)\n",
           x, y, dmxGlobalX - x, dmxGlobalY - y);
#endif
    dmxAbsoluteMotion(dmxGlobalX - x, dmxGlobalY - y);
}

void dmxMotion(DeviceIntPtr pDev, int x, int y, int relative)
{
    if (relative) dmxRelativeMotion(x, y);
    else          dmxAbsoluteMotion(x, y);
}

void dmxExtMotion(DeviceIntPtr pDev, int x, int y, int relative)
{
#if XINPUT
    xEvent                 xE[2];
    deviceKeyButtonPointer *xev = (deviceKeyButtonPointer *)xE;
    deviceValuator         *xv  = (deviceValuator *)xev+1;
    int                    rootX;
    int                    rootY;

    miPointerPosition(&rootX, &rootY);
    
    if (relative) {
        xev->time          = GetTimeInMillis();
        xev->type          = DeviceMotionNotify;
        xev->detail        = 0;
        xev->deviceid      = pDev->id | MORE_EVENTS;
        xev->root_x         = rootX;
        xev->root_y        = rootY;

        xv->type           = DeviceValuator;
        xv->deviceid       = pDev->id;
        xv->num_valuators  = 2;
        xv->first_valuator = 0;
        xv->device_state   = 0; /* FIXME: pointer.buttons */
        xv->valuator0      = x;
        xv->valuator1      = y;
        if (pDev->public.processInputProc)
            pDev->public.processInputProc(&xE[0], pDev, 2);
        else
            dmxLog(dmxDebug, "No processInputProc for %s\n", pDev->name);
    }
#endif
}

#if 0                           /* FIXME */
static int dmxGetButtonMapping(DMXInputInfo *dmxInput, int button)
{
    ButtonClassPtr b = dmxInput->mou->pDevice->button;

    if (button > b->numButtons) { /* This shouldn't happen. */
        dmxLog(dmxWarning, "Button %d pressed, but only %d buttons?!?\n",
               button, b->numButtons);
        return button;
    }
    return b->map[button];
}
#endif

void dmxEnqueueXEvent(DMXInputInfo *dmxInput, XEvent *X)
{
    xEvent x;

    switch (X->type) {
    case KeyPress:
        if (dmxCheckFunctionKeys(dmxInput, X)) return;
        x.u.u.type                = KeyPress;
        x.u.u.detail              = X->xkey.keycode;
        x.u.keyButtonPointer.time = GetTimeInMillis();
        dmxEnqueueRawEvent(&x);
        break;
    case KeyRelease:
        if (dmxCheckFunctionKeys(dmxInput, X)) return;
        x.u.u.type                = KeyRelease;
        x.u.u.detail              = X->xkey.keycode;
        x.u.keyButtonPointer.time = GetTimeInMillis();
        dmxEnqueueRawEvent(&x);
        break;
    case ButtonPress:
        x.u.u.type                = ButtonPress;
#if 0
        x.u.u.detail              = dmxGetButtonMapping(dmxInput,
                                                        X->xbutton.button);
#else
        x.u.u.detail              = X->xbutton.button; /* FIXME */
#endif
        x.u.keyButtonPointer.time = GetTimeInMillis();
        dmxEnqueueRawEvent(&x);
        break;
    case ButtonRelease:
        x.u.u.type                = ButtonRelease;
#if 0
        x.u.u.detail              = dmxGetButtonMapping(dmxInput,
                                                        X->xbutton.button);
#else
        x.u.u.detail              = X->xbutton.button; /* FIXME ********* */
#endif
        x.u.keyButtonPointer.time = GetTimeInMillis();
        dmxEnqueueRawEvent(&x);
        break;
    case MotionNotify:
        /* All MotionNotify events should be sent via dmxAbsoluteMotion
         * and dmxRelativeMotion -- no input driver should build motion
         * events by hand. */
        dmxLog(dmxError, "dmxEnqueueXEvent: MotionNotify not allowed here\n");
        dmxEnqueueRawEvent(&x);
        break;

                                /* Always ignore these events */
    case EnterNotify:
    case LeaveNotify:
    case KeymapNotify:
        break;

    default:
#if 1 || DMX_EVENTS_DEBUG       /* FIXME: remove 1 || */
        if (X->type == Expose) {
            dmxLogInput(dmxInput,
                        "Unhandled event (%d) on window %lu:"
                        " %s [%dx%d w=%d h=%d c=%d]\n",
                        X->type, X->xexpose.window, dmxEventName(X->type),
                        X->xexpose.x, X->xexpose.y,
                        X->xexpose.width, X->xexpose.height, X->xexpose.count);
        } else if (X->type >= LASTEvent) {
            dmxLogInput(dmxInput, "Unhandled extension event (%d)\n", X->type);
        } else {
            dmxLogInput(dmxInput, "Unhandled event (%d): %s\n",
                        X->type, dmxEventName(X->type));
        }
#endif
        break;
    }
}
