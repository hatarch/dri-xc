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
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

/* Register local core Keyboard and Pointer devices. */

#include "inputstr.h"
#include "input.h"
#include "keysym.h"
#include "mipointer.h"
#include "mi.h"
#include "scrnintstr.h"

#include "dmx.h"
#include "dmxlog.h"
#include "dmxinput.h"
#include "dmxlocal.h"
#include "dmxsigio.h"

#include "lnx-keyboard.h"


/* Driver functions must export:  FIXME: UPDATE FROM HEADER FILE
   void *keyboardInit(void)        returns a device private to pass later
   int  keyboardOn(void *)
   int  keyboardOff(void *)
   void keyboardRead(void *)

   void keyboardBellProc(int percent, DeviceIntPtr device, pointer ctrl, int)
   void keyboardControlProc(DeviceIntPtr device, KeybdCtrl ctrl)
   
   int  keyboardSoundBell(void *, int loudness, int pitch, int duration)
   void keyboardBell(int percent, DeviceIntPtr pKeyboard, pointer ctrl, int 
   int  keyboardSetLeds(void *, int leds)
   int  keyboardGetLeds(void *)
   int  keyboardSetRepeat(void *, int rate, int delay)
   void keyboardGetMapping(void *, KeySymsPtr *pKeySyms, CARD8 *pModMap)
   Bool LegalModifier(unsigned int key, DevicePtr pDev)
*/

static int nButtons = 3;
static unsigned char map[3] = {1, 2, 3};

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

static int dmxKeyboardOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr       pDev         = &pDevice->public;
    DMXInputInfo    *dmxInput    = pDev->devicePrivate;
    KeySymsRec      keysyms;
    CARD8           modmap[MAP_LENGTH];
    int             fd;

    switch (what) {
    case DEVICE_INIT:
        dmxInput->init(pDev);
        dmxInput->getmap(pDev, &keysyms, modmap);
        if (!InitKeyboardDeviceStruct(pDev, &keysyms, modmap,
                                      (BellProcPtr)NoopDDA,
                                      (KbdCtrlProcPtr)NoopDDA))
            return BadImplementation;
        break;
    case DEVICE_ON:
        if ((fd = dmxInput->on(pDev)) >= 0) dmxSigioRegister(dmxInput, fd);
        pDev->on = TRUE;
        break;
    case DEVICE_OFF:
    case DEVICE_CLOSE:
        dmxSigioUnregister(dmxInput);
        dmxInput->off(pDev);
        pDev->on = FALSE;
        break;
    }
    return Success;
}

static void dmxLocalCollectEvents(DMXInputInfo *dmxInput)
{
#if 0
    dmxLog(dmxDebug,"dmxLocalCollectEvents\n");
#endif
}

static void dmxLocalProcessInputEvents(DMXInputInfo *dmxInput)
{
#if 0
    dmxLog(dmxDebug,"dmxLocalCollectEvents\n");
#endif
    mieqProcessInputEvents();
    miPointerUpdate();
}

static void dmxLocalBlockHandler(pointer blockData, OSTimePtr pTimeout,
                                 pointer pReadMask)
{
}

static void dmxLocalWakeupHandler(pointer blockData, int result,
                                  pointer pReadMask)
{
    DMXInputInfo *dmxInput = blockData;
    
    dmxLocalCollectEvents(dmxInput);
}

void dmxLocalInitInput(DMXInputInfo *dmxInput)
{
    DeviceIntPtr pKeyboard, pPointer;

    pPointer = AddInputDevice(MouseOnOff, TRUE);
    pKeyboard = AddInputDevice(dmxKeyboardOnOff, TRUE);
    RegisterPointerDevice(pPointer);
    RegisterKeyboardDevice(pKeyboard);
    miRegisterPointerDevice(screenInfo.screens[0], pPointer);
    mieqInit(&pKeyboard->public, &pPointer->public);

    dmxInput->init    = kbdLinuxInit;
    dmxInput->on      = kbdLinuxOn;
    dmxInput->off     = kbdLinuxOff;
    dmxInput->getmap  = kbdLinuxGetMapping;
    dmxInput->private = kbdLinuxCreatePrivate(pKeyboard);
    dmxInput->read    = kbdLinuxRead;

    pKeyboard->public.devicePrivate = dmxInput;
    pPointer->public.devicePrivate  = dmxInput;

    dmxInput->processInputEvents = dmxLocalProcessInputEvents;
    
    RegisterBlockAndWakeupHandlers(dmxLocalBlockHandler, dmxLocalWakeupHandler,
                                   dmxInput);

    dmxLogInput(dmxInput, "Keyboard: %s; Pointer: %s\n",
                pKeyboard->name, pPointer->name);
}
