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

/* Register dummy core Keyboard and Pointer devices. */

#include "inputstr.h"
#include "input.h"
#include "keysym.h"
#include "mipointer.h"
#include "mi.h"
#include "scrnintstr.h"

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxdummy.h"

static int nButtons = 3;
static unsigned char map[3] = {1, 2, 3};

/* 8 is the smallest legal key code. */
static KeySym keymap[] = {
    NoSymbol,	/* 0x08 */
};

static KeySymsRec keysyms = {
    keymap,		/* map */
    8,			/* min keycode */
    8,			/* max keycode */
    1			/* width */
};

/* XXX Does this need to be initialised? */
static CARD8 modmap[MAP_LENGTH];

static int MouseOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr pDev = &pDevice->public;

    switch (what) {
    case DEVICE_INIT:
	InitPointerDeviceStruct(pDev, map, nButtons, miPointerGetMotionEvents,
				(PtrCtrlProcPtr)NoopDDA,
				miPointerGetMotionBufferSize());
	break;

    case DEVICE_ON:
	pDev->on = TRUE;
	break;

    case DEVICE_OFF:
    case DEVICE_CLOSE:
	pDev->on = FALSE;
	break;
    }
    return Success;
}


static int KeyboardOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr pDev = &pDevice->public;

    switch (what) {
    case DEVICE_INIT:
	InitKeyboardDeviceStruct(pDev, &keysyms, modmap,
				 (BellProcPtr)NoopDDA,
				 (KbdCtrlProcPtr)NoopDDA);
	break;

    case DEVICE_ON:
	pDev->on = TRUE;
	break;

    case DEVICE_OFF:
    case DEVICE_CLOSE:
	pDev->on = FALSE;
	break;
    }
    return Success;
}

static void dmxDummyProcessInputEvents(DMXInputInfo *dmxInput)
{
}

void dmxDummyInitInput(DMXInputInfo *dmxInput)
{
    DeviceIntPtr pKeyboard, pPointer;

    pPointer = AddInputDevice(MouseOnOff, TRUE);
    pKeyboard = AddInputDevice(KeyboardOnOff, TRUE);
    RegisterPointerDevice(pPointer);
    RegisterKeyboardDevice(pKeyboard);
    miRegisterPointerDevice(screenInfo.screens[0], pPointer);
    mieqInit(&pKeyboard->public, &pPointer->public);

    pKeyboard->public.devicePrivate = dmxInput;
    pPointer->public.devicePrivate  = dmxInput;

    dmxInput->processInputEvents = dmxDummyProcessInputEvents;

    dmxLogInput(dmxInput, "Keyboard: %s; Pointer: %s\n",
                pKeyboard->name, pPointer->name);
}
