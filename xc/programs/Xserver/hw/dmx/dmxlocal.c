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

static void dmxKeyboardKbdCtrlProc(DeviceIntPtr pDevice, KeybdCtrl *ctrl)
{
    DevicePtr       pDev         = &pDevice->public;
    DMXInputInfo    *dmxInput    = pDev->devicePrivate;

    dmxInput->kbd->ledState = ctrl->leds;
    dmxInput->kbd->pitch    = ctrl->bell_pitch;
    dmxInput->kbd->duration = ctrl->bell_duration;

    if (dmxInput->kbd->leds)
        dmxInput->kbd->leds(pDev,  dmxInput->kbd->ledState);
}

static void dmxKeyboardBellProc(int percent, DeviceIntPtr pDevice,
                                pointer ctrl, int unknown)
{
    DevicePtr       pDev         = &pDevice->public;
    DMXInputInfo    *dmxInput    = pDev->devicePrivate;

    if (dmxInput->kbd->bell)
        dmxInput->kbd->bell(pDev,
                            percent,
                            dmxInput->kbd->pitch,
                            dmxInput->kbd->duration);
}

static int dmxKeyboardOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr       pDev         = &pDevice->public;
    DMXInputInfo    *dmxInput    = pDev->devicePrivate;
    static KeySymsRec      keysyms;
    static CARD8           modmap[MAP_LENGTH];
    int             fd;

    switch (what) {
    case DEVICE_INIT:
        dmxInput->kbd->init(pDev);
        dmxInput->kbd->getmap(pDev, &keysyms, modmap);
        if (!InitKeyboardDeviceStruct(pDev, &keysyms, modmap,
                                      dmxKeyboardBellProc,
                                      dmxKeyboardKbdCtrlProc))
            return BadImplementation;
        break;
    case DEVICE_ON:
        if ((fd = dmxInput->kbd->on(pDev)) >= 0)
            dmxSigioRegister(dmxInput, fd);
        pDev->on = TRUE;
        break;
    case DEVICE_OFF:
    case DEVICE_CLOSE:
        dmxSigioUnregister(dmxInput);
        dmxInput->kbd->off(pDev);
        pDev->on = FALSE;
        break;
    }
    return Success;
}

static void dmxLocalProcessInputEvents(DMXInputInfo *dmxInput)
{
    mieqProcessInputEvents();
    miPointerUpdate();
}

static void dmxLocalBlockHandler(pointer blockData, OSTimePtr pTimeout,
                                 pointer pReadMask)
{
}

static void dmxLocalSwitchReturn(pointer p)
{
    DMXInputInfo *dmxInput = p;
    
    dmxLog(dmxInfo, "Returning from VT %d\n", dmxInput->vt_switched);

    if (!dmxInput->vt_switched)
        dmxLog(dmxFatal, "dmxLocalSwitchReturn called, but not switched\n");
    if (dmxInput->kbd && dmxInput->kbd->vt_post_switch)
        dmxInput->kbd->vt_post_switch(dmxInput->kbd->private);
    if (dmxInput->mou && dmxInput->mou->vt_post_switch)
        dmxInput->mou->vt_post_switch(dmxInput->mou->private);
    dmxInput->vt_switched = 0;
}

static void dmxLocalWakeupHandler(pointer blockData, int result,
                                  pointer pReadMask)
{
    DMXInputInfo *dmxInput = blockData;

    if (dmxInput->vt_switch_pending) {
        dmxLog(dmxInfo, "Switching to VT %d\n", dmxInput->vt_switch_pending);
        if (dmxInput->kbd && dmxInput->kbd->vt_pre_switch)
            dmxInput->kbd->vt_pre_switch(dmxInput->kbd->private);
        if (dmxInput->mou && dmxInput->mou->vt_pre_switch)
            dmxInput->mou->vt_pre_switch(dmxInput->mou->private);
        dmxInput->vt_switched       = dmxInput->vt_switch_pending;
        dmxInput->vt_switch_pending = 0;
        if (dmxInput->kbd && dmxInput->kbd->vt_switch)
            dmxInput->kbd->vt_switch(dmxInput->kbd->private,
                                     dmxInput->vt_switched,
                                     dmxLocalSwitchReturn,
                                     dmxInput);
    }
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

    dmxInput->kbd                   = malloc(sizeof(*dmxInput->kbd));
    memset(dmxInput->kbd, 0, sizeof(*dmxInput->kbd));

    dmxInput->kbd->private          = kbdLinuxCreatePrivate(pKeyboard);
    dmxInput->kbd->destroy_private  = kbdLinuxDestroyPrivate;
    dmxInput->kbd->init             = kbdLinuxInit;
    dmxInput->kbd->on               = kbdLinuxOn;
    dmxInput->kbd->off              = kbdLinuxOff;

    dmxInput->kbd->vt_pre_switch    = kbdLinuxVTPreSwitch;
    dmxInput->kbd->vt_post_switch   = kbdLinuxVTPostSwitch;
    dmxInput->kbd->vt_switch        = kbdLinuxVTSwitch;
    
    dmxInput->kbd->read             = kbdLinuxRead;
    dmxInput->kbd->getmap           = kbdLinuxGetMapping;
    dmxInput->kbd->leds             = kbdLinuxLeds;
    dmxInput->kbd->bell             = kbdLinuxBell;


    dmxInput->mou                   = malloc(sizeof(*dmxInput->mou));
    memset(dmxInput->mou, 0, sizeof(*dmxInput->mou));

    pKeyboard->public.devicePrivate = dmxInput;
    pPointer->public.devicePrivate  = dmxInput;

    dmxInput->processInputEvents    = dmxLocalProcessInputEvents;
    
    RegisterBlockAndWakeupHandlers(dmxLocalBlockHandler, dmxLocalWakeupHandler,
                                   dmxInput);

    dmxLogInput(dmxInput, "Keyboard: %s; Pointer: %s\n",
                pKeyboard->name, pPointer->name);
}
