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

#include "inputstr.h"
#include "input.h"
#include "mipointer.h"
#include "mi.h"

#include "dmxinputinit.h"

#include "dmxdummy.h"
#include "dmxbackend.h"
#include "dmxconsole.h"
#include "dmxcommon.h"
#include "config/dmxconfig.h"

#include "lnx-keyboard.h"
#include "lnx-ms.h"
#include "lnx-ps2.h"
#include "usb-keyboard.h"
#include "usb-mouse.h"

#include "dmxsigio.h"
#include "dmxarg.h"

#ifdef XKB
#include <X11/extensions/XKB.h>
#include <X11/extensions/XKBstr.h>
#include <X11/extensions/XKBsrv.h>
#endif

static DMXLocalInputInfoRec DMXDummyKbd = {
    "dummy-kbd",
    DMX_LOCAL_KEYBOARD,
    NULL, NULL,
    NULL, NULL, NULL, NULL,
    NULL, NULL, NULL,
    NULL, NULL, NULL,
    NULL,
    dmxDummyKbdGetMap,
};

static DMXLocalInputInfoRec DMXDummyMou = {
    "common-mou",
    DMX_LOCAL_MOUSE,
    NULL, NULL,
    NULL, NULL, NULL, NULL,
    NULL, NULL, NULL,
    NULL,
    dmxDummyMouGetMap
};

static DMXLocalInputInfoRec DMXCommonKbd = {
    "common-kbd",
    DMX_LOCAL_KEYBOARD,
    NULL, NULL,
    NULL,
    dmxCommonKbdOn,
    dmxCommonKbdOff,
    NULL,
    NULL, NULL, NULL,
    NULL, NULL, NULL,
    NULL,
    dmxCommonKbdGetMap,
    dmxCommonKbdCtrl,
    dmxCommonKbdBell
};

static DMXLocalInputInfoRec DMXCommonMou = {
    "common-mou",
    DMX_LOCAL_MOUSE,
    NULL, NULL,
    NULL,
    dmxCommonMouOn,
    dmxCommonMouOff,
    NULL,
    NULL, NULL, NULL,
    NULL,
    dmxCommonMouGetMap,
    dmxCommonMouCtrl
};

static DMXLocalInputInfoRec DMXBackendGen = {
    "backend-gen",
    DMX_LOCAL_HIGHLEVEL,
    NULL, NULL,
    NULL, NULL, NULL,
    dmxBackendUpdatePosition,
    NULL, NULL, NULL,
    NULL, NULL,
    NULL, NULL, NULL, NULL, NULL,
    dmxBackendCreatePrivate,
    dmxBackendDestroyPrivate,
    dmxBackendInitialize,
    dmxCommonEnableDevice,
    dmxBackendCollectEvents,
    dmxBackendProcessInput,
    dmxBackendFunctions
};

static DMXLocalInputInfoRec DMXConsoleGen = {
    "console-gen",
    DMX_LOCAL_HIGHLEVEL,
    NULL, NULL,
    NULL, NULL, NULL,
    dmxConsoleUpdatePosition,
    NULL, NULL, NULL,
    NULL, NULL,
    NULL, NULL, NULL, NULL, NULL,
    dmxConsoleCreatePrivate,
    dmxConsoleDestroyPrivate,
    dmxConsoleInitialize,
    dmxCommonEnableDevice,
    dmxConsoleCollectEvents,
    NULL,
    dmxConsoleFunctions
};

static DMXLocalInputInfoRec DMXLocalDevices[] = {
    {
        "kbd",
        DMX_LOCAL_KEYBOARD,
        kbdLinuxCreatePrivate,
        kbdLinuxDestroyPrivate,
        kbdLinuxInit,
        kbdLinuxOn,
        kbdLinuxOff,
        NULL,
        kbdLinuxVTPreSwitch,
        kbdLinuxVTPostSwitch,
        kbdLinuxVTSwitch,
        NULL, NULL, NULL,
        kbdLinuxRead,
        kbdLinuxGetMap,
        kbdLinuxCtrl,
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
        NULL,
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
        NULL,
        ps2LinuxVTPreSwitch,
        ps2LinuxVTPostSwitch,
        NULL,
        ps2LinuxRead,
        ps2LinuxGetMap
    },
    {
        "usb-kbd",
        DMX_LOCAL_KEYBOARD,
        kbdUSBCreatePrivate,
        kbdUSBDestroyPrivate,
        kbdUSBInit,
        kbdUSBOn,
        kbdUSBOff,
        NULL,
        NULL, NULL, NULL,
        NULL, NULL, NULL,
        kbdUSBRead,
        kbdUSBGetMap,
        kbdUSBCtrl,
    },
    {
        "usb-mou",
        DMX_LOCAL_MOUSE,
        mouUSBCreatePrivate,
        mouUSBDestroyPrivate,
        mouUSBInit,
        mouUSBOn,
        mouUSBOff,
        NULL,
        NULL, NULL,
        NULL,
        mouUSBRead,
        mouUSBGetMap
    },
    { NULL }                    /* Must be last */
};

static void dmxChangePointerControl(DeviceIntPtr pDev, PtrCtrl *ctrl)
{
    int i;

    for (i = 0; i < dmxNumInputs; i++) {
        DMXInputInfo *dmxInput = &dmxInputs[i];
        if (dmxInput->mou) {
            dmxInput->mou->mctrl = *ctrl;
            if (dmxInput->mou->mCtrl)
                dmxInput->mou->mCtrl(&dmxInput->pPointer->public, ctrl);
        }
    }
#if 0
    DMXInputInfo *dmxInput = pDev->public.devicePrivate;
    Display      *dsp      = dmxInput->gen->display;

    dmxLogInput(dmxInput, "dmxChangePointerControl\n");

    XChangePointerControl(dsp, True, True, 
                          ctrl->num, ctrl->den, ctrl->threshold);
#endif
}

static int dmxMouseOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr     pDev      = &pDevice->public;
    DMXInputInfo  *dmxInput = pDev->devicePrivate;
    unsigned char map[64];
    int           nButtons;
    int           fd;

    switch (what) {
    case DEVICE_INIT:
        if (dmxInput->mou->init) dmxInput->mou->init(pDev);
        dmxInput->mou->mGetmap(pDev, map, &nButtons);
        if (!InitPointerDeviceStruct(pDev, map, nButtons,
                                     miPointerGetMotionEvents,
                                     dmxChangePointerControl,
                                     miPointerGetMotionBufferSize()))
            return BadImplementation;
	break;
    case DEVICE_ON:
        if (dmxInput->mou->on && (fd = dmxInput->mou->on(pDev)) >= 0)
            dmxSigioRegister(dmxInput, fd);
	pDev->on = TRUE;
	break;
    case DEVICE_OFF:
    case DEVICE_CLOSE:
        dmxSigioUnregister(dmxInput);
        if (dmxInput->mou->off) dmxInput->mou->off(pDev);
	pDev->on = FALSE;
	break;
    }
    return Success;
}

static void dmxKeyboardKbdCtrlProc(DeviceIntPtr pDevice, KeybdCtrl *ctrl)
{
    int i;

    for (i = 0; i < dmxNumInputs; i++) {
        DMXInputInfo *dmxInput = &dmxInputs[i];
        if (dmxInput->kbd) {
            dmxInput->kbd->kctrl = *ctrl;
            if (dmxInput->kbd->kCtrl)
                dmxInput->kbd->kCtrl(&dmxInput->pKeyboard->public, ctrl);
        }
    }
#if XKB
    if (!noXkbExtension) {
        XkbEventCauseRec cause;
        XkbSetCauseUnknown(&cause);
                                /* Generate XKB events, as necessary */
        XkbUpdateIndicators(pDevice, XkbAllIndicatorsMask, False,
                            NULL, &cause);
    }
#endif
}

static void dmxKeyboardBellProc(int percent, DeviceIntPtr pDevice,
                                pointer ctrl, int unknown)
{
    int             i;

    for (i = 0; i < dmxNumInputs; i++) {
        DMXInputInfo *di = &dmxInputs[i];
        if (di->kbd && di->kbd->kBell)
            di->kbd->kBell(&di->pKeyboard->public,
                           percent,
                           di->kbd->kctrl.bell,
                           di->kbd->kctrl.bell_pitch,
                           di->kbd->kctrl.bell_duration);
    }
}

static int dmxKeyboardOnOff(DeviceIntPtr pDevice, int what)
{
    DevicePtr       pDev      = &pDevice->public;
    DMXInputInfo    *dmxInput = pDev->devicePrivate;
    KeySymsRec      keysyms;
    CARD8           modmap[MAP_LENGTH];
    int             fd;
    XPointer        tmp;
    
    if (!dmxInput->kbd) return BadImplementation;

    switch (what) {
    case DEVICE_INIT:
        if (dmxInput->kbd->init) dmxInput->kbd->init(pDev);
        tmp = dmxInput->kbd->kGetmap(pDev, &keysyms, modmap);
#ifdef XKB
        if (noXkbExtension) {
#endif
            if (!InitKeyboardDeviceStruct(pDev, &keysyms, modmap,
                                          dmxKeyboardBellProc,
                                          dmxKeyboardKbdCtrlProc))
                return BadImplementation;
#ifdef XKB
        } else {
            XkbComponentNamesRec names;
            names.keymap   = XkbInitialMap;
            names.keycodes = NULL;
            names.types    = NULL;
            names.compat   = NULL;
            names.symbols  = NULL;
            names.geometry = NULL;
            dmxLog(dmxInfo, "Initializing XKEYBOARD with %s %s %s %s %s\n",
                   dmxConfigGetXkbRules(),
                   dmxConfigGetXkbModel(),
                   dmxConfigGetXkbLayout(),
                   dmxConfigGetXkbVariant() ? dmxConfigGetXkbVariant() : "",
                   dmxConfigGetXkbOptions() ? dmxConfigGetXkbOptions() : "");
            XkbSetRulesDflts(dmxConfigGetXkbRules(),
                             dmxConfigGetXkbModel(),
                             dmxConfigGetXkbLayout(),
                             dmxConfigGetXkbVariant(),
                             dmxConfigGetXkbOptions());
            XkbInitKeyboardDeviceStruct(pDevice,
                                        &names,
                                        &keysyms,
                                        modmap,
                                        dmxKeyboardBellProc,
                                        dmxKeyboardKbdCtrlProc);
        }
#endif
            
        
        if (tmp) XFree(tmp);
        break;
    case DEVICE_ON:
        if (dmxInput->kbd->on && (fd = dmxInput->kbd->on(pDev)) >= 0)
            dmxSigioRegister(dmxInput, fd);
        pDev->on = TRUE;
        break;
    case DEVICE_OFF:
    case DEVICE_CLOSE:
        dmxSigioUnregister(dmxInput);
        if (dmxInput->kbd->off) dmxInput->kbd->off(pDev);
        pDev->on = FALSE;
        break;
    }
    return Success;
}

static void dmxProcessInputEvents(DMXInputInfo *dmxInput)
{
    mieqProcessInputEvents();
    miPointerUpdate();
    if (dmxInput->gen && dmxInput->gen->process_input)
        dmxInput->gen->process_input(dmxInput->gen->private);
}

static void dmxBlockHandler(pointer blockData, OSTimePtr pTimeout,
                            pointer pReadMask)
{
}

static void dmxSwitchReturn(pointer p)
{
    DMXInputInfo *dmxInput = p;
    
    dmxLog(dmxInfo, "Returning from VT %d\n", dmxInput->vt_switched);

    if (!dmxInput->vt_switched)
        dmxLog(dmxFatal, "dmxSwitchReturn called, but not switched\n");
    dmxSigioEnableInput();
    if (dmxInput->kbd && dmxInput->kbd->vt_post_switch)
        dmxInput->kbd->vt_post_switch(dmxInput->kbd->private);
    if (dmxInput->mou && dmxInput->mou->vt_post_switch)
        dmxInput->mou->vt_post_switch(dmxInput->mou->private);
    dmxInput->vt_switched = 0;
}

static void dmxWakeupHandler(pointer blockData, int result, pointer pReadMask)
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
                                          dmxSwitchReturn,
                                          dmxInput))
                dmxSwitchReturn(dmxInput);
        }
    }
    
    if (dmxInput->gen && dmxInput->gen->collect_events)
        dmxInput->gen->collect_events(dmxInput->gen->private);
}

static DeviceIntPtr dmxAddKeyboard(DMXInputInfo *dmxInput)
{
    DeviceIntPtr pKeyboard;

    pKeyboard = AddInputDevice(dmxKeyboardOnOff, TRUE);
    pKeyboard->public.devicePrivate = dmxInput;

    RegisterKeyboardDevice(pKeyboard);

    if (dmxInput->kbd->create_private)
        dmxInput->kbd->private = dmxInput->kbd->create_private(pKeyboard);
    return pKeyboard;
}

static DeviceIntPtr dmxAddMouse(DMXInputInfo *dmxInput)
{
    DeviceIntPtr pPointer;

    pPointer = AddInputDevice(dmxMouseOnOff, TRUE);
    pPointer->public.devicePrivate = dmxInput;

    RegisterPointerDevice(pPointer);
    miRegisterPointerDevice(screenInfo.screens[0], pPointer);

    if (dmxInput->mou->create_private)
        dmxInput->mou->private = dmxInput->mou->create_private(pPointer);
    return pPointer;
}

static DMXLocalInputInfoPtr dmxLookupLocal(const char *name)
{
    DMXLocalInputInfoPtr pt;
    
    for (pt = &DMXLocalDevices[0]; pt->name; ++pt)
        if (!strcmp(pt->name, name)) return pt;
    return NULL;
}

static DMXLocalInputInfoPtr dmxInputCopyLocal(DMXLocalInputInfoPtr s)
{
    DMXLocalInputInfoPtr d = xalloc(sizeof(*d));
    memcpy(d, s, sizeof(*d));
    return d;
}

static void dmxPopulateLocal(DMXInputInfo *dmxInput, dmxArg a)
{
    int                  i;
    int                  help = 0;
    DMXLocalInputInfoRec *pt;

    for (i = 1; i < dmxArgC(a); i++) {
        const char *name = dmxArgV(a, i);
        if ((pt = dmxLookupLocal(name))) {
            switch (pt->type) {
            case DMX_LOCAL_KEYBOARD:
                dmxInput->kbd = dmxInputCopyLocal(pt);
                break;
            case DMX_LOCAL_MOUSE:
                dmxInput->mou = dmxInputCopyLocal(pt);
                break;
            default:
                break;
            }
        } else {
            if (strlen(name))
                dmxLog(dmxWarning,
                       "Could not find a driver called %s\n", name);
            ++help;
        }
    }
    if (help) {
        dmxLog(dmxInfo, "Available local device drivers:\n");
        for (pt = &DMXLocalDevices[0]; pt->name; ++pt) {
            const char *type;
            switch (pt->type) {
            case DMX_LOCAL_KEYBOARD: type = "keyboard"; break;
            case DMX_LOCAL_MOUSE:    type = "pointer";  break;
            default:                 type = "unknown";  break;
            }
            dmxLog(dmxInfo, "   %s (%s)\n", pt->name, type);
        }
    }
    
    if (!dmxInput->kbd)
        dmxInput->kbd = dmxInputCopyLocal(
            dmxLookupLocal(DMX_LOCAL_DEFAULT_KEYBOARD));
    if (!dmxInput->mou)
        dmxInput->mou = dmxInputCopyLocal(
            dmxLookupLocal(DMX_LOCAL_DEFAULT_POINTER));
    
    dmxLogInput(dmxInput, "Using local (raw) device drivers: %s, %s\n",
                dmxInput->kbd->name, dmxInput->mou->name);
}

void dmxInputInit(DMXInputInfo *dmxInput)
{
    DeviceIntPtr pKeyboard = NULL, pPointer = NULL;
    dmxArg       a;
    const char   *name;
    
    dmxLogInput(dmxInput, "Initializing...\n");
    a = dmxArgParse(dmxInput->name);

    name = dmxArgV(a, 0);

    if (!strcmp(name, "local")) dmxPopulateLocal(dmxInput, a);
    else if (!strcmp(name, "dummy")) {
        dmxInput->mou = dmxInputCopyLocal(&DMXDummyMou);
        dmxInput->kbd = dmxInputCopyLocal(&DMXDummyKbd);
        dmxInput->gen = NULL;
        dmxLogInput(dmxInput, "Using dummy input\n");
    } else {
        int i, found;

        for (found = 0, i = 0; i < dmxNumScreens; i++) {
            if (!strcmp(dmxScreens[i].name, dmxInput->name)) {
                if (dmxScreens[i].shared)
                    dmxLog(dmxFatal,
                           "Cannot take input from shared backend (%s)\n",
                           dmxInput->name);
                dmxInput->mou = dmxInputCopyLocal(&DMXCommonMou);
                dmxInput->kbd = dmxInputCopyLocal(&DMXCommonKbd);
                dmxInput->gen = dmxInputCopyLocal(&DMXBackendGen);
                dmxLogInput(dmxInput,
                            "Using backend input from %s\n", dmxInput->name);
                ++found;
                break;
            }
        }
        if (!found) {
            dmxInput->mou = dmxInputCopyLocal(&DMXCommonMou);
            dmxInput->kbd = dmxInputCopyLocal(&DMXCommonKbd);
            dmxInput->gen = dmxInputCopyLocal(&DMXConsoleGen);
            dmxLogInput(dmxInput,
                        "Using console input from %s\n", dmxInput->name);
        }
    }

    dmxArgFree(a);

    if (dmxInput->gen && dmxInput->gen->create_gen_private)
        dmxInput->gen->private = dmxInput->gen->create_gen_private(dmxInput);
    if (dmxInput->gen && dmxInput->gen->initialize)
        dmxInput->gen->initialize(dmxInput->gen->private);

    pKeyboard = dmxAddKeyboard(dmxInput);
    pPointer  = dmxAddMouse(dmxInput);
    
    mieqInit(&pKeyboard->public, &pPointer->public);

    dmxInput->processInputEvents    = dmxProcessInputEvents;
    dmxInput->pKeyboard             = pKeyboard;
    dmxInput->pPointer              = pPointer;
    
    RegisterBlockAndWakeupHandlers(dmxBlockHandler,
                                   dmxWakeupHandler,
                                   dmxInput);


    if (dmxInput->gen && dmxInput->gen->enable_device)
        dmxInput->gen->enable_device(dmxInput->gen->private);

    dmxLogInput(dmxInput, "Keyboard: %s; Pointer: %s\n",
                pKeyboard->name, pPointer->name);
}

static void dmxInputFreeLocal(DMXLocalInputInfoRec *local)
{
    if (!local) return;
    if (local->destroy_private) local->destroy_private(local->private);
    local->private   = NULL;
    xfree(local);
}

void dmxInputFree(DMXInputInfo *dmxInput)
{
    if (!dmxInput) return;
    
    dmxInputFreeLocal(dmxInput->kbd);
    dmxInputFreeLocal(dmxInput->mou);
    dmxInputFreeLocal(dmxInput->gen);

    dmxInput->pKeyboard = NULL; /* Freed in dix/devices.c::CloseDownDevices */
    dmxInput->pPointer  = NULL; /* Freed in dix/devices.c::CloseDownDevices */
    dmxInput->kbd       = NULL;
    dmxInput->mou       = NULL;
    dmxInput->gen       = NULL;
}
