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
 * See Xserver/Xext/xtest1.frags, Xserver/hw/hp/input/x_hil.c, and
 * Xserver/hw/xfree86/common/xf86Evetns.c for examples from which this
 * code was derived.  This file serves to encapsulate all of the
 * XTest-related symbols and functions to minimize clutter in the other
 * files.
 *
 * Note that sufficient support for playback_on appears to be in
 * Xserver/os/WaitFor.c, and so isn't handled here.  FIXME?
 *
 */

int _dmx_xtest_c_placeholder;   /* So compiler doesn't complain about an
                                 * empty source file. */

#ifdef XTESTEXT1
#include "dmxinputinit.h"
#include "mipointer.h"
#include "xtestext1.h"
#include "xtest1dd.h"
#include "dmxxtest.h"
#if 0
#include "inputstr.h"
#include "input.h"
#include "mi.h"
#include "keysym.h"
#include "opaque.h"
#include "inputstr.h"
#endif

extern int     on_steal_input;
extern KeyCode xtest_command_key;
extern Bool    XTestStealKeyData(unsigned keycode, int keystate,
                                 int dev_type, int locx, int locy);
extern void    XTestStealMotionData(int dx, int dy, int dev_type,
                                    int mx, int my);

void dmxXTestValidKeyCode(KeyCode code)
{
    xtest_command_key = code;
}

int dmxXTestEvent(xEvent *xE)
{
    int x, y;
    int dx, dy;

    miPointerPosition(&x, &y);
    switch (xE->u.u.type) {
    case KeyPress:
    case KeyRelease:
        if (!on_steal_input
            || XTestStealKeyData(xE->u.u.detail, xE->u.u.type,
                                 XTestKEY_ACTION, x, y)) return 1;
        break;
    case MotionNotify:
        if (on_steal_input) {
            if (xE->u.keyButtonPointer.pad1) {
                dx = xE->u.keyButtonPointer.rootX;
                dy = xE->u.keyButtonPointer.rootY;
            } else {
                dx = xE->u.keyButtonPointer.rootX - x;
                dy = xE->u.keyButtonPointer.rootY - y;
            }
            XTestStealMotionData(dx, dy, XTestMOTION_ACTION, x, y);
        }
        break;
    }
    return 0;
}

void XTestGenerateEvent(int dev_type, int keycode, int keystate,
                        int mousex, int mousey)
{
    xEvent x;

    dmxLog(dmxDebug, "XTestGenerateEvent %d @ %d %d\n",
           dev_type, keycode, mousex, mousey);
    switch (dev_type) {
    case XTestMOTION_ACTION:
        x.u.u.type = (keystate == XTestKEY_UP) ? ButtonRelease : ButtonPress;
        break;
    case XTestKEY_ACTION:
    default:
        x.u.u.type = (keystate == XTestKEY_UP) ? KeyRelease : KeyPress;
        break;
    }
    x.u.u.detail               = keycode;
    x.u.keyButtonPointer.rootX = mousex;
    x.u.keyButtonPointer.rootY = mousey;
    x.u.keyButtonPointer.time  = GetTimeInMillis();
    dmxEnqueueRawEvent(&x);     /* FIXME: call mieqEnqueue directly? */
}

void XTestGetPointerPos(short *fmousex, short *fmousey)
{
    int x, y;

    miPointerPosition(&x, &y);
    *fmousex = x;
    *fmousey = y;
    dmxLog(dmxDebug, "XTestGetPointerPos %d %d\n", x, y);
}

void XTestJumpPointer(int jx, int jy, int dev_type)
{
    dmxLog(dmxDebug, "XTestJumpPointer %d %d\n", jx, jy);
    miPointerAbsoluteCursor(jx, jy, GetTimeInMillis());
}
#endif
