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
#include "lnx-ms.h"
#include "lnx-ps2.h"

static DMXLocalInputInfoRec DMXLocalDevices[] = {
    {
        "kbd",
        DMX_LOCAL_KEYBOARD,
        kbdLinuxCreatePrivate,
        kbdLinuxDestroyPrivate,
        kbdLinuxInit,
        kbdLinuxOn,
        kbdLinuxOff,
        kbdLinuxVTPreSwitch,
        kbdLinuxVTPostSwitch,
        kbdLinuxVTSwitch,
        NULL, NULL,
        kbdLinuxRead,
        kbdLinuxGetMap,
        kbdLinuxLeds,
        kbdLinuxBell
    },
    {
        "ms",
        DMX_LOCAL_MOUSE,
        msLinuxCreatePrivate,
        msLinuxDestroyPrivate,
        msLinuxInit,
        msLinuxOn,
        msLinuxOff,
        msLinuxVTPreSwitch,
        msLinuxVTPostSwitch,
        NULL,
        msLinuxRead,
        msLinuxGetMap
    },
    {
        "ps2",
        DMX_LOCAL_MOUSE,
        ps2LinuxCreatePrivate,
        ps2LinuxDestroyPrivate,
        ps2LinuxInit,
        ps2LinuxOn,
        ps2LinuxOff,
        ps2LinuxVTPreSwitch,
        ps2LinuxVTPostSwitch,
        NULL,
        ps2LinuxRead,
        ps2LinuxGetMap
    }
};

#define ARRAYSIZE(x) (sizeof(x)/sizeof(x[0]))

static int dmxMouseOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr     pDev      = &pDevice->public;
    DMXInputInfo  *dmxInput = pDev->devicePrivate;
    unsigned char map[64];
    int           nButtons;
    int           fd;

    switch (what) {
    case DEVICE_INIT:
        dmxInput->mou->init(pDev);
        dmxInput->mou->mGetmap(pDev, map, &nButtons);
        if (!InitPointerDeviceStruct(pDev, map, nButtons,
                                     miPointerGetMotionEvents,
                                     (PtrCtrlProcPtr)NoopDDA,
                                     miPointerGetMotionBufferSize()))
            return BadImplementation;
	break;
    case DEVICE_ON:
        if ((fd = dmxInput->mou->on(pDev)) >= 0)
            dmxSigioRegister(dmxInput, fd);
	pDev->on = TRUE;
	break;
    case DEVICE_OFF:
    case DEVICE_CLOSE:
        dmxSigioUnregister(dmxInput);
        dmxInput->mou->off(pDev);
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
    DevicePtr       pDev      = &pDevice->public;
    DMXInputInfo    *dmxInput = pDev->devicePrivate;
    KeySymsRec      keysyms;
    CARD8           modmap[MAP_LENGTH];
    int             fd;

    if (!dmxInput->kbd) return BadImplementation;

    switch (what) {
    case DEVICE_INIT:
        dmxInput->kbd->init(pDev);
        dmxInput->kbd->kGetmap(pDev, &keysyms, modmap);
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
    dmxSigioEnableInput();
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
        if (dmxInput->kbd && dmxInput->kbd->vt_switch) {
            dmxSigioDisableInput();
            if (!dmxInput->kbd->vt_switch(dmxInput->kbd->private,
                                          dmxInput->vt_switched,
                                          dmxLocalSwitchReturn,
                                          dmxInput))
                dmxLocalSwitchReturn(dmxInput);
        }
    }
}

static DeviceIntPtr dmxLocalAddKeyboard(DMXInputInfo *dmxInput,
                                        const char *name)
{
    DeviceIntPtr pKeyboard;
    int          i;

    for (i = 0; i < ARRAYSIZE(DMXLocalDevices); i++) {
        if (DMXLocalDevices[i].type != DMX_LOCAL_KEYBOARD) continue;
        if (!strcmp(DMXLocalDevices[i].name, name)
            && !DMXLocalDevices[i].private) {
            pKeyboard = AddInputDevice(dmxKeyboardOnOff, TRUE);
            pKeyboard->public.devicePrivate = dmxInput;
            RegisterKeyboardDevice(pKeyboard);
            dmxInput->kbd = &DMXLocalDevices[i];
            dmxInput->kbd->private = dmxInput->kbd->create_private(pKeyboard);
            return pKeyboard;
        }
    }
    return NULL;
}

static DeviceIntPtr dmxLocalAddMouse(DMXInputInfo *dmxInput, const char *name)
{
    DeviceIntPtr pPointer;
    int          i;

    for (i = 0; i < ARRAYSIZE(DMXLocalDevices); i++) {
        if (DMXLocalDevices[i].type != DMX_LOCAL_MOUSE) continue;
        if (!strcmp(DMXLocalDevices[i].name, name)
            && !DMXLocalDevices[i].private) {
            pPointer = AddInputDevice(dmxMouseOnOff, TRUE);
            pPointer->public.devicePrivate = dmxInput;
            RegisterPointerDevice(pPointer);
            miRegisterPointerDevice(screenInfo.screens[0], pPointer);
            dmxInput->mou = &DMXLocalDevices[i];
            dmxInput->mou->private = dmxInput->mou->create_private(pPointer);
            return pPointer;
        }
    }
    return NULL;
}

void dmxLocalInitInput(DMXInputInfo *dmxInput)
{
    DeviceIntPtr pKeyboard = NULL, pPointer = NULL;
    const char   *pname = NULL;
    const char   *kname = NULL;
    const char   *start;
    char         *pt, *tmp = NULL;
    int          i;
    int          found;
    int          help = 0;

    dmxLog(dmxDebug, "Parsing %s\n", dmxInput->name);

    if (dmxInput->name) {
        tmp = malloc(strlen(dmxInput->name)+1);
        strcpy(tmp, dmxInput->name);
        if ((pt = strchr(tmp, ','))) {
            for (start = ++pt; pt && *pt; start = ++pt) {
                for (;*pt && *pt != ','; pt++);
                *pt = '\0';
                for (found = 0, i = 0; i < ARRAYSIZE(DMXLocalDevices); i++) {
                    if (!strcmp(DMXLocalDevices[i].name, start)) {
                        ++found;
                        switch (DMXLocalDevices[i].type) {
                        case DMX_LOCAL_MOUSE:    pname = start; break;
                        case DMX_LOCAL_KEYBOARD: kname = start; break;
                        default:
                            dmxLog(dmxWarning,
                                   "Driver %s has unknown type %d\n",
                                   start, DMXLocalDevices[i].type);
                            ++help;
                            break;
                        }
                    }
                }
                if (!found) {
                    dmxLog(dmxWarning,
                           "Could not find a driver called %s\n", start);
                    ++help;
                }
            }
        }
    }
    if (!pname) {
        pname = DMX_LOCAL_DEFAULT_POINTER;
        dmxLog(dmxInfo,
               "Could not find pointer name: using %s\n", pname);
        ++help;
    }
    if (!kname) {
        kname = DMX_LOCAL_DEFAULT_KEYBOARD;
        dmxLog(dmxInfo,
               "Could not find keyboard name: using %s\n", kname);
        ++help;
    }

    if (help) {
        dmxLog(dmxInfo, "Available local device drivers:\n");
        for (i = 0; i < ARRAYSIZE(DMXLocalDevices); i++) {
            const char *type;
            switch (DMXLocalDevices[i].type) {
            case DMX_LOCAL_MOUSE:    type = "pointer";  break;
            case DMX_LOCAL_KEYBOARD: type = "keyboard"; break;
            default:                 type = "unknown";  break;
            }
            dmxLog(dmxInfo, "   %s (%s)\n", DMXLocalDevices[i].name, type);
        }
    }
    
    pKeyboard = dmxLocalAddKeyboard(dmxInput, kname);
    pPointer  = dmxLocalAddMouse(dmxInput, pname);

    
    mieqInit(&pKeyboard->public, &pPointer->public);

    dmxInput->processInputEvents    = dmxLocalProcessInputEvents;
    
    RegisterBlockAndWakeupHandlers(dmxLocalBlockHandler,
                                   dmxLocalWakeupHandler,
                                   dmxInput);

    dmxLogInput(dmxInput, "Keyboard: %s (%s); Pointer: %s (%s)\n",
                pKeyboard->name, kname, pPointer->name, pname);
    if (tmp) free(tmp);         /* After last use of kname, pname */
}
