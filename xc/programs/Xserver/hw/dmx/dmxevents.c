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

#include "dmx.h"
#include "dmxlog.h"
#include "dmxevents.h"
#include "keysym.h"
#include "opaque.h"

/* For debugging -- FIXME */
#include "mi.h"
#include "mipointer.h"

extern char dispatchException;

void dmxCheckSpecialKeys(xEvent *xE,
                         KeySym keySym,
                         unsigned short state)
{
    dmxLog(dmxDebug,
           "dmxCheckSpecialKeys: scan=0x%02x %s keySym=0x%04x state=0x%04x\n",
           xE->u.u.detail, xE->u.u.type == KeyPress ? "press" : "release",
           keySym, state);
    
/*    if (xE->u.u.type != KeyPress) return; */

    if ((state & (ControlMask|Mod1Mask)) != (ControlMask|Mod1Mask)) return;
    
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
        dmxLog(dmxInfo, "Request to switch to VT %d\n", keySym - XK_F1);
        break;
        
    case XK_BackSpace:
    case XK_Delete:
    case XK_KP_Delete:
        dmxLog(dmxInfo, "Set dispatch exception flag\n");
        dispatchException |= DE_TERMINATE;
        break;
    }

}

void dmxEnqueueEvent(xEvent *xE)
{
    int x, y;
    
    miPointerPosition(&x, &y);
    
    dmxLog(dmxInfo, "Enqueuing 0x%0x @ %dx%d\n", xE->u.u.detail, x, y);
    mieqEnqueue(xE);
}
