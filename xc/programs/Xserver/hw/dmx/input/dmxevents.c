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
#include "keysym.h"
#include "opaque.h"
#include "inputstr.h"

/* For debugging -- FIXME */
#include "mi.h"
#include "mipointer.h"

extern char dispatchException;

#define DMX_EVENTS_DEBUG 0

static int dmxCheckFunctionKeys(DMXInputInfo *dmxInput, XEvent *X)
{
    unsigned int state  = X->xkey.state;
    KeySym       keySym = XLookupKeysym(&X->xkey, 0);
    
    if ((state & (ControlMask|Mod1Mask)) != (ControlMask|Mod1Mask)) return 0;

    switch (keySym) {
    case XK_g:
        if (X->xkey.type == KeyPress) {
            if (dmxInput->gen && dmxInput->gen->functions)
                dmxInput->gen->functions(dmxInput->gen->private,
                                         DMX_FUNCTION_GRAB);
        }
        return 1;
    case XK_f:
        if (X->xkey.type == KeyPress) {
            if (dmxInput->gen && dmxInput->gen->functions)
                dmxInput->gen->functions(dmxInput->gen->private,
                                         DMX_FUNCTION_FINE);
        }
        return 1;
    case XK_q:
        if (X->xkey.type == KeyPress) {
            if (dmxInput->gen && dmxInput->gen->functions) {
                if (dmxInput->gen->functions(dmxInput->gen->private,
                                             DMX_FUNCTION_TERMINATE)) {
                    dmxLog(dmxInfo, "User request for termination\n");
                    dispatchException |= DE_TERMINATE;
                }
            }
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
    dmxLog(dmxDebug, "Enqueuing 0x%0x @ %dx%d\n", xE->u.u.detail, x, y);
#endif
#if XTESTEXT1
    if (dmxXTestEvent(xE)) return;
#endif

    switch (xE->u.u.type) {
    case MotionNotify:
        if (xE->u.keyButtonPointer.pad1) {
            xE->u.keyButtonPointer.pad1 = 0;
            miPointerDeltaCursor(xE->u.keyButtonPointer.rootX,
                                 xE->u.keyButtonPointer.rootY,
                                 xE->u.keyButtonPointer.time);
        } else {
#if DMX_EVENTS_DEBUG
            dmxLog(dmxDebug, "Enqueueing move to %d %d\n",
                   xE->u.keyButtonPointer.rootX,
                   xE->u.keyButtonPointer.rootY);
#endif
            miPointerAbsoluteCursor(xE->u.keyButtonPointer.rootX,
                                    xE->u.keyButtonPointer.rootY,
                                    xE->u.keyButtonPointer.time);
        }
        break;
    default:
        mieqEnqueue(xE);
    }
}

static int dmxGetButtonMapping(DMXInputInfo *dmxInput, int button)
{
#if 0
    return button;
#else
    ButtonClassPtr b = dmxInput->pPointer->button;

    if (button > b->numButtons) { /* This shouldn't happen. */
        dmxLog(dmxWarning, "Button %d pressed, but only %d buttons?!?\n",
               button, b->numButtons);
        return button;
    }
    return b->map[button];
#endif
}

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
        x.u.u.detail              = dmxGetButtonMapping(dmxInput,
                                                        X->xbutton.button);
        x.u.keyButtonPointer.time = GetTimeInMillis();
        dmxEnqueueRawEvent(&x);
        break;
    case ButtonRelease:
        x.u.u.type                = ButtonRelease;
        x.u.u.detail              = dmxGetButtonMapping(dmxInput,
                                                        X->xbutton.button);
        x.u.keyButtonPointer.time = GetTimeInMillis();
        dmxEnqueueRawEvent(&x);
        break;
    case MotionNotify:
        dmxEnqueueRawEvent(&x);
        break;

                                /* Always ignore these events */
    case EnterNotify:
    case LeaveNotify:
    case KeymapNotify:
        break;
        
    default:
#if 1 || DMX_EVENTS_DEBUG       /* FIXME: remove 1 || */
        dmxLogInput(dmxInput, "Unhandled event (%d): %s\n",
                    X->type, dmxEventName(X->type));
#endif
        break;
    }
}
