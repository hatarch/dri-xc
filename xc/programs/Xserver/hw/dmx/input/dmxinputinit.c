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

#include "dmxinputinit.h"

#include "dmxdummy.h"
#include "dmxbackend.h"
#include "dmxconsole.h"
#include "dmxcommon.h"
#include "dmxevents.h"
#include "dmxmotion.h"
#include "dmxeq.h"
#include "config/dmxconfig.h"

#include "lnx-keyboard.h"
#include "lnx-ms.h"
#include "lnx-ps2.h"
#include "usb-keyboard.h"
#include "usb-mouse.h"
#include "usb-other.h"
#include "usb-common.h"

#include "dmxsigio.h"
#include "dmxarg.h"

#include <X11/Xmu/SysUtil.h>

#ifdef XKB
#include <X11/extensions/XKB.h>
#include <X11/extensions/XKBstr.h>
#include <X11/extensions/XKBsrv.h>
#endif

#ifdef XINPUT
#include "XI.h"
#include "XIproto.h"
#include "exevents.h"
#define EXTENSION_PROC_ARGS void *
#include "extinit.h"
#endif

/* From XI.h */
#ifndef Relative
#define Relative 0
#endif
#ifndef Absolute
#define Absolute 1
#endif

static DMXLocalInputInfoRec DMXDummyMou = {
    "dummy-mou", DMX_LOCAL_MOUSE, 1,
    NULL, NULL, NULL, dmxDummyMouGetInfo
};

static DMXLocalInputInfoRec DMXDummyKbd = {
    "dummy-kbd", DMX_LOCAL_KEYBOARD, 1,
    NULL, NULL, NULL, dmxDummyKbdGetInfo
};

static DMXLocalInputInfoRec DMXBackendMou = {
    "backend-mou", DMX_LOCAL_MOUSE, 2,
    dmxBackendCreatePrivate, dmxBackendDestroyPrivate,
    dmxBackendInit, dmxBackendMouGetInfo,
    dmxCommonMouOn, dmxCommonMouOff, dmxBackendUpdatePosition,
    NULL, NULL, NULL,
    dmxBackendCollectEvents, dmxBackendProcessInput, dmxBackendFunctions,
    dmxCommonMouCtrl
};

static DMXLocalInputInfoRec DMXBackendKbd = {
    "backend-kbd", DMX_LOCAL_KEYBOARD, 1, /* With backend-mou or console-mou */
    dmxCommonCopyPrivate, NULL,
    dmxBackendInit, dmxBackendKbdGetInfo,
    dmxCommonKbdOn, dmxCommonKbdOff, NULL,
    NULL, NULL, NULL,
    NULL, NULL, NULL,
    NULL, dmxCommonKbdCtrl, dmxCommonKbdBell
};

static DMXLocalInputInfoRec DMXConsoleMou = {
    "console-mou", DMX_LOCAL_MOUSE, 2,
    dmxConsoleCreatePrivate, dmxConsoleDestroyPrivate,
    dmxConsoleInit, dmxConsoleMouGetInfo,
    dmxCommonMouOn, dmxCommonMouOff, dmxConsoleUpdatePosition,
    NULL, NULL, NULL,
    dmxConsoleCollectEvents, NULL, dmxConsoleFunctions,
    dmxCommonMouCtrl
};

static DMXLocalInputInfoRec DMXConsoleKbd = {
    "console-kbd", DMX_LOCAL_KEYBOARD, 1, /* With backend-mou or console-mou */
    dmxCommonCopyPrivate, NULL,
    dmxConsoleInit, dmxConsoleKbdGetInfo,
    dmxCommonKbdOn, dmxCommonKbdOff, NULL,
    NULL, NULL, NULL,
    NULL, NULL, NULL,
    NULL, dmxCommonKbdCtrl, dmxCommonKbdBell
};

static DMXLocalInputInfoRec DMXLocalDevices[] = {
    {
        "kbd", DMX_LOCAL_KEYBOARD, 1,
        kbdLinuxCreatePrivate, kbdLinuxDestroyPrivate,
        kbdLinuxInit, kbdLinuxGetInfo,
        kbdLinuxOn, kbdLinuxOff, NULL,
        kbdLinuxVTPreSwitch, kbdLinuxVTPostSwitch, kbdLinuxVTSwitch,
        kbdLinuxRead, NULL, NULL,
        NULL, kbdLinuxCtrl, kbdLinuxBell
    },
    {
        "ms", DMX_LOCAL_MOUSE, 1,
        msLinuxCreatePrivate, msLinuxDestroyPrivate,
        msLinuxInit, msLinuxGetInfo,
        msLinuxOn, msLinuxOff, NULL,
        msLinuxVTPreSwitch, msLinuxVTPostSwitch, NULL,
        msLinuxRead
    },
    {
        "ps2", DMX_LOCAL_MOUSE, 1,
        ps2LinuxCreatePrivate, ps2LinuxDestroyPrivate,
        ps2LinuxInit, ps2LinuxGetInfo,
        ps2LinuxOn, ps2LinuxOff, NULL,
        ps2LinuxVTPreSwitch, ps2LinuxVTPostSwitch, NULL,
        ps2LinuxRead
    },
    {
        "usb-kbd", DMX_LOCAL_KEYBOARD, 1,
        usbCreatePrivate, usbDestroyPrivate,
        kbdUSBInit, kbdUSBGetInfo,
        kbdUSBOn, usbOff, NULL,
        NULL, NULL, NULL,
        kbdUSBRead, NULL, NULL,
        NULL, kbdUSBCtrl
    },
    {
        "usb-mou", DMX_LOCAL_MOUSE, 1,
        usbCreatePrivate, usbDestroyPrivate,
        mouUSBInit, mouUSBGetInfo,
        mouUSBOn, usbOff, NULL,
        NULL, NULL, NULL,
        mouUSBRead
    },
    {
        "usb-oth", DMX_LOCAL_OTHER, 1,
        usbCreatePrivate, usbDestroyPrivate,
        othUSBInit, othUSBGetInfo,
        othUSBOn, usbOff, NULL,
        NULL, NULL, NULL,
        othUSBRead
    },
    { NULL }                    /* Must be last */
};

static void _dmxChangePointerControl(DMXLocalInputInfoPtr dmxLocal,
                                     PtrCtrl *ctrl)
{
    dmxLocal->mctrl = *ctrl;
    if (dmxLocal->mCtrl) dmxLocal->mCtrl(&dmxLocal->pDevice->public, ctrl);
}

void dmxChangePointerControl(DeviceIntPtr pDevice, PtrCtrl *ctrl)
{
    GETDMXLOCALFROMPDEVICE;
    int i, j;

    if (dmxLocal->sendsCore) {       /* Do for all core devices */
        for (i = 0; i < dmxNumInputs; i++) {
            DMXInputInfo *dmxInput = &dmxInputs[i];
            for (j = 0; j < dmxInput->numDevs; j++)
                if (dmxInput->devs[j]->sendsCore)
                    _dmxChangePointerControl(dmxInputs->devs[j], ctrl);
        }
    } else {                    /* Do for this device only */
        _dmxChangePointerControl(dmxLocal, ctrl);
    }
}

static void _dmxKeyboardKbdCtrlProc(DMXLocalInputInfoPtr dmxLocal,
                                    KeybdCtrl *ctrl)
{
    dmxLocal->kctrl = *ctrl;
    if (dmxLocal->kCtrl) {
        dmxLocal->kCtrl(&dmxLocal->pDevice->public, ctrl);
#ifdef XKB
        if (!noXkbExtension && dmxLocal->pDevice->kbdfeed) {
            XkbEventCauseRec cause;
            XkbSetCauseUnknown(&cause);
            /* Generate XKB events, as necessary */
            XkbUpdateIndicators(dmxLocal->pDevice, XkbAllIndicatorsMask, False,
                                NULL, &cause);
        }
#endif
    }
}

void dmxKeyboardKbdCtrlProc(DeviceIntPtr pDevice, KeybdCtrl *ctrl)
{
    GETDMXLOCALFROMPDEVICE;
    int i, j;

    if (dmxLocal->sendsCore) {       /* Do for all core devices */
        for (i = 0; i < dmxNumInputs; i++) {
            DMXInputInfo *dmxInput = &dmxInputs[i];
            for (j = 0; j < dmxInput->numDevs; j++)
                if (dmxInput->devs[j]->sendsCore)
                    _dmxKeyboardKbdCtrlProc(dmxInput->devs[j], ctrl);
        }
    } else {                    /* Do for this device only */
        _dmxKeyboardKbdCtrlProc(dmxLocal, ctrl);
    }
}

static void _dmxKeyboardBellProc(DMXLocalInputInfoPtr dmxLocal, int percent)
{
    if (dmxLocal->kBell) dmxLocal->kBell(&dmxLocal->pDevice->public,
                                         percent,
                                         dmxLocal->kctrl.bell,
                                         dmxLocal->kctrl.bell_pitch,
                                         dmxLocal->kctrl.bell_duration);
}

void dmxKeyboardBellProc(int percent, DeviceIntPtr pDevice,
                         pointer ctrl, int unknown)
{
    GETDMXLOCALFROMPDEVICE;
    int i, j;

    if (dmxLocal->sendsCore) {       /* Do for all core devices */
        for (i = 0; i < dmxNumInputs; i++) {
            DMXInputInfo *dmxInput = &dmxInputs[i];
            for (j = 0; j < dmxInput->numDevs; j++)
                if (dmxInput->devs[j]->sendsCore)
                    _dmxKeyboardBellProc(dmxInput->devs[j], percent);
        }
    } else {                    /* Do for this device only */
        _dmxKeyboardBellProc(dmxLocal, percent);
    }
}

static int dmxKeyboardOn(DeviceIntPtr pDevice, DMXLocalInitInfo *info)
{
#ifdef XKB
    GETDMXLOCALFROMPDEVICE;
#else
    DevicePtr pDev = &pDevice->public;
#endif

#ifdef XKB
    if (noXkbExtension) {
#endif
        if (!InitKeyboardDeviceStruct(pDev, &info->keySyms, info->modMap,
                                      dmxKeyboardBellProc,
                                      dmxKeyboardKbdCtrlProc))
            return BadImplementation;
#ifdef XKB
    } else {
        XkbSetRulesDflts(dmxConfigGetXkbRules(),
                         dmxConfigGetXkbModel(),
                         dmxConfigGetXkbLayout(),
                         dmxConfigGetXkbVariant(),
                         dmxConfigGetXkbOptions());
        if (XkbInitialMap) {    /* Set with -kbmap */
            dmxLogInput(dmxLocal->dmxInput,
                        "XKEYBOARD: Using %s (from command line)\n",
                        XkbInitialMap);
            if ((info->names.keymap = strchr(XkbInitialMap, '/')))
                ++info->names.keymap;
            else
                info->names.keymap = XkbInitialMap;
            info->names.keycodes   = NULL;
            info->names.types      = NULL;
            info->names.compat     = NULL;
            info->names.symbols    = NULL;
            info->names.geometry   = NULL;
        } else {
            if (info->names.keycodes) {
                if (info->names.symbols)
                    dmxLogInput(dmxLocal->dmxInput,
                                "XKEYBOARD: Using %s/%s (from driver)\n",
                                info->names.keycodes, info->names.symbols);
                else
                    dmxLogInput(dmxLocal->dmxInput,
                                "XKEYBOARD: Using %s (from driver)\n",
                                info->names.keycodes);
            } else {
                dmxLogInput(dmxLocal->dmxInput,
                            "XKEYBOARD: Using %s/%s(%s) %s %s (defaults)\n",
                            dmxConfigGetXkbRules(),
                            dmxConfigGetXkbLayout(),
                            dmxConfigGetXkbModel(),
                            dmxConfigGetXkbVariant()
                            ? dmxConfigGetXkbVariant() : "",
                            dmxConfigGetXkbOptions()
                            ? dmxConfigGetXkbOptions() : "");
            }
        }
        XkbInitKeyboardDeviceStruct(pDevice,
                                    &info->names,
                                    &info->keySyms,
                                    info->modMap,
                                    dmxKeyboardBellProc,
                                    dmxKeyboardKbdCtrlProc);
    }
    if (info->freenames) {
        if (info->names.keymap)   XFree(info->names.keymap);
        if (info->names.keycodes) XFree(info->names.keycodes);
        if (info->names.types)    XFree(info->names.types);
        if (info->names.compat)   XFree(info->names.compat);
        if (info->names.symbols)  XFree(info->names.symbols);
        if (info->names.geometry) XFree(info->names.geometry);
    }
#endif

    return Success;
}

    
static int dmxDeviceOnOff(DeviceIntPtr pDevice, int what)
{
    GETDMXLOCALFROMPDEVICE;
    int              fd;
    DMXLocalInitInfo info;
#ifdef XINPUT
    int              i;
#endif
    
    if (!dmxLocal) return BadImplementation;

    memset(&info, 0, sizeof(info));
    switch (what) {
    case DEVICE_INIT:
        if (dmxLocal->init) dmxLocal->init(pDev);
        if (dmxLocal->get_info) dmxLocal->get_info(pDev, &info);
        if (info.keyboard) {    /* XKEYBOARD makes this a special case */
            dmxKeyboardOn(pDevice, &info);
            break;
        }
        if (info.keyClass) {
            InitKeyClassDeviceStruct(pDevice, &info.keySyms, info.modMap);
        }
        if (info.buttonClass) {
            InitButtonClassDeviceStruct(pDevice, info.numButtons, info.map);
        }
        if (info.valuatorClass) {
            if (info.numRelAxes && dmxLocal->sendsCore) {
                InitValuatorClassDeviceStruct(pDevice, info.numRelAxes,
                                              miPointerGetMotionEvents,
                                              miPointerGetMotionBufferSize(),
                                              Relative);
#ifdef XINPUT
                for (i = 0; i < info.numRelAxes; i++)
                    InitValuatorAxisStruct(pDevice, i, info.minval[0],
                                           info.maxval[0], info.res[0],
                                           info.minres[0], info.maxres[0]);
#endif
            } else if (info.numRelAxes) {
                InitValuatorClassDeviceStruct(pDevice, info.numRelAxes,
                                              dmxPointerGetMotionEvents,
                                              dmxPointerGetMotionBufferSize(),
                                              Relative);
#ifdef XINPUT
                for (i = 0; i < info.numRelAxes; i++)
                    InitValuatorAxisStruct(pDevice, i, info.minval[0],
                                           info.maxval[0], info.res[0],
                                           info.minres[0], info.maxres[0]);
#endif
            } else if (info.numAbsAxes) {
                InitValuatorClassDeviceStruct(pDevice, info.numAbsAxes,
                                              dmxPointerGetMotionEvents,
                                              dmxPointerGetMotionBufferSize(),
                                              Absolute);
#ifdef XINPUT
                for (i = 0; i < info.numAbsAxes; i++)
                    InitValuatorAxisStruct(pDevice, i+info.numRelAxes,
                                           info.minval[i+1], info.maxval[i+1],
                                           info.res[i+1], info.minres[i+1],
                                           info.maxres[i+1]);
#endif
            }
        }
        if (info.focusClass)       InitFocusClassDeviceStruct(pDevice);
#ifdef XINPUT
        if (info.proximityClass)   InitProximityClassDeviceStruct(pDevice);
#endif
        if (info.ptrFeedbackClass)
            InitPtrFeedbackClassDeviceStruct(pDevice, dmxChangePointerControl);
        if (info.kbdFeedbackClass)
            InitKbdFeedbackClassDeviceStruct(pDevice, dmxKeyboardBellProc,
                                             dmxKeyboardKbdCtrlProc);
        if (info.intFeedbackClass || info.strFeedbackClass)
            dmxLog(dmxWarning,
                   "Integer and string feedback not supported for %s\n",
                   pDevice->name);
        if (!info.keyboard && (info.ledFeedbackClass || info.belFeedbackClass))
            dmxLog(dmxWarning,
                   "Led and bel feedback not supported for non-keyboard %s\n",
                   pDevice->name);
        break;
    case DEVICE_ON:
        if (dmxLocal->on && (fd = dmxLocal->on(pDev)) >= 0)
            dmxSigioRegister(dmxLocal->dmxInput, fd);
        pDev->on = TRUE;
        break;
    case DEVICE_OFF:
    case DEVICE_CLOSE:
        dmxSigioUnregister(dmxLocal->dmxInput);
        if (dmxLocal->off) dmxLocal->off(pDev);
        pDev->on = FALSE;
        break;
    }
#ifdef XKB
    if (info.xkb) XkbFreeKeyboard(info.xkb, 0, True);
#endif
    return Success;
}

static void dmxProcessInputEvents(DMXInputInfo *dmxInput)
{
    int i;

    dmxeqProcessInputEvents();   /* FIXME: only for dmxInput->index == 0? */
    miPointerUpdate();
    for (i = 0; i < dmxInput->numDevs; i += dmxInput->devs[i]->binding)
        if (dmxInput->devs[i]->process_input)
            dmxInput->devs[i]->process_input(dmxInput->devs[i]->private);
}

static void dmxBlockHandler(pointer blockData, OSTimePtr pTimeout,
                            pointer pReadMask)
{
}

static void dmxSwitchReturn(pointer p)
{
    DMXInputInfo *dmxInput = p;
    int          i;
    
    dmxLog(dmxInfo, "Returning from VT %d\n", dmxInput->vt_switched);

    if (!dmxInput->vt_switched)
        dmxLog(dmxFatal, "dmxSwitchReturn called, but not switched\n");
    dmxSigioEnableInput();
    for (i = 0; i < dmxInput->numDevs; i++)
        if (dmxInput->devs[i]->vt_post_switch)
            dmxInput->devs[i]->vt_post_switch(dmxInput->devs[i]->private);
    dmxInput->vt_switched = 0;
}

static void dmxWakeupHandler(pointer blockData, int result, pointer pReadMask)
{
    DMXInputInfo *dmxInput = blockData;
    int          i;

    if (dmxInput->vt_switch_pending) {
        dmxLog(dmxInfo, "Switching to VT %d\n", dmxInput->vt_switch_pending);
        for (i = 0; i < dmxInput->numDevs; i++)
            if (dmxInput->devs[i]->vt_pre_switch)
                dmxInput->devs[i]->vt_pre_switch(dmxInput->devs[i]->private);
        dmxInput->vt_switched       = dmxInput->vt_switch_pending;
        dmxInput->vt_switch_pending = 0;
        for (i = 0; i < dmxInput->numDevs; i++) {
            if (dmxInput->devs[i]->vt_switch) {
                dmxSigioDisableInput();
                if (!dmxInput->devs[i]->vt_switch(dmxInput->devs[i]->private,
                                                  dmxInput->vt_switched,
                                                  dmxSwitchReturn,
                                                  dmxInput))
                    dmxSwitchReturn(dmxInput);
                break;          /* Only call one vt_switch routine */
            }
        }
    }
    
    for (i = 0; i < dmxInput->numDevs; i += dmxInput->devs[i]->binding)
        if (dmxInput->devs[i]->collect_events)
            dmxInput->devs[i]->collect_events(&dmxInput->devs[i]
                                              ->pDevice->public,
                                              dmxMotion,
                                              dmxEnqueue,
                                              dmxCheckSpecialKeys, DMX_BLOCK);
}

static char *dmxMakeUniqueDeviceName(DMXLocalInputInfoPtr dmxLocal)
{
    static int           k = 0;
    static int           m = 0;
    static int           o = 0;
    static unsigned long dmxGeneration = 0;
#define LEN  32
    char *               buf = xalloc(LEN);

    if (dmxGeneration != serverGeneration) {
        k = m = o     = 0;
        dmxGeneration = serverGeneration;
    }

    switch (dmxLocal->type) {
    case DMX_LOCAL_KEYBOARD: XmuSnprintf(buf, LEN, "Keyboard%d", k++); break;
    case DMX_LOCAL_MOUSE:    XmuSnprintf(buf, LEN, "Mouse%d", m++);    break;
    default:                 XmuSnprintf(buf, LEN, "Other%d", o++);    break;
    }

    return buf;
}

static DeviceIntPtr dmxAddDevice(DMXLocalInputInfoPtr dmxLocal)
{
    DeviceIntPtr pDevice;
    Atom         atom;
    const char   *name = NULL;
    void         (*registerProcPtr)(DeviceIntPtr)   = NULL;
    char         *devname;

    if (!dmxLocal) return NULL;


    if (dmxLocal->sendsCore) {
        if (dmxLocal->type == DMX_LOCAL_KEYBOARD && !dmxLocalCoreKeyboard) {
            dmxLocal->isCore     = 1;
            dmxLocalCoreKeyboard = dmxLocal;
            name                 = "keyboard";
            registerProcPtr      = _RegisterKeyboardDevice;
        }
        if (dmxLocal->type == DMX_LOCAL_MOUSE && !dmxLocalCorePointer) {
            dmxLocal->isCore     = 1;
            dmxLocalCorePointer  = dmxLocal;
            name                 = "pointer";
            registerProcPtr      = _RegisterPointerDevice;
        }
    }

#ifdef XINPUT
    if (!name) {
        name            = "extension";
        registerProcPtr = RegisterOtherDevice;
    }
#else
    if (!name)
        dmxLog(dmxFatal,
               "Server not build with XINPUT support (cannot add %s)\n",
               dmxLocal->name);
#endif

    if (!name || !registerProcPtr)
        dmxLog(dmxFatal, "Cannot add device %s\n", dmxLocal->name);

    pDevice                       = AddInputDevice(dmxDeviceOnOff, TRUE);
    pDevice->public.devicePrivate = dmxLocal;
    dmxLocal->pDevice             = pDevice;

    registerProcPtr(pDevice);

    if (dmxLocal->isCore && dmxLocal->type == DMX_LOCAL_MOUSE)
        miRegisterPointerDevice(screenInfo.screens[0], pDevice);

    if (dmxLocal->create_private)
        dmxLocal->private = dmxLocal->create_private(pDevice);

    devname       = dmxMakeUniqueDeviceName(dmxLocal);
    atom          = MakeAtom((char *)devname, strlen(devname), TRUE);
    pDevice->type = atom;
    pDevice->name = devname;

    dmxLogInput(dmxLocal->dmxInput, "Added %s as %s device called %s%s\n",
                dmxLocal->name, name, devname,
                dmxLocal->isCore
                ? " [core]"
                : (dmxLocal->sendsCore
                   ? " [sends core events]"
                   : ""));

    return pDevice;
}

static DMXLocalInputInfoPtr dmxLookupLocal(const char *name)
{
    DMXLocalInputInfoPtr pt;
    
    for (pt = &DMXLocalDevices[0]; pt->name; ++pt)
        if (!strcmp(pt->name, name)) return pt;
    return NULL;
}

DMXLocalInputInfoPtr dmxInputCopyLocal(DMXInputInfo *dmxInput,
                                       DMXLocalInputInfoPtr s)
{
    DMXLocalInputInfoPtr dmxLocal = xalloc(sizeof(*dmxLocal));
    
    if (!dmxLocal)
        dmxLog(dmxFatal, "DMXLocalInputInfoPtr: out of memory\n");

    memcpy(dmxLocal, s, sizeof(*dmxLocal));
    dmxLocal->dmxInput       = dmxInput;
    dmxLocal->sendsCore      = dmxInput->core;
    dmxLocal->savedSendsCore = dmxInput->core;

    ++dmxInput->numDevs;
    dmxInput->devs = xrealloc(dmxInput->devs,
                              dmxInput->numDevs * sizeof(*dmxInput->devs));
    dmxInput->devs[dmxInput->numDevs-1] = dmxLocal;
    
    return dmxLocal;
}

static void dmxPopulateLocal(DMXInputInfo *dmxInput, dmxArg a)
{
    int                  i;
    int                  help = 0;
    DMXLocalInputInfoRec *pt;

    for (i = 1; i < dmxArgC(a); i++) {
        const char *name = dmxArgV(a, i);
        if ((pt = dmxLookupLocal(name))) {
            dmxInputCopyLocal(dmxInput, pt);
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
}

void dmxInputInit(DMXInputInfo *dmxInput)
{
    DeviceIntPtr         pKeyboard = NULL, pPointer = NULL;
    dmxArg               a;
    const char           *name;
    int                  i;
    static unsigned long dmxGeneration      = 0;
    static unsigned long dmxCoreInitialized = 0;

    if (dmxGeneration != serverGeneration) {
        dmxCoreInitialized = 0;
        dmxGeneration      = serverGeneration;
    }
    
    dmxLogInput(dmxInput, "Initializing input from %s\n", dmxInput->name);
    a = dmxArgParse(dmxInput->name);

    name = dmxArgV(a, 0);

    if (!strcmp(name, "local")) dmxPopulateLocal(dmxInput, a);
    else if (!strcmp(name, "dummy")) {
        dmxInputCopyLocal(dmxInput, &DMXDummyMou);
        dmxInputCopyLocal(dmxInput, &DMXDummyKbd);
        dmxLogInput(dmxInput, "Using dummy input\n");
    } else {
        int i, found;

        for (found = 0, i = 0; i < dmxNumScreens; i++) {
            if (!strcmp(dmxScreens[i].name, dmxInput->name)) {
                if (dmxScreens[i].shared)
                    dmxLog(dmxFatal,
                           "Cannot take input from shared backend (%s)\n",
                           dmxInput->name);
                if (!dmxInput->core) {
                    dmxLog(dmxWarning,
                           "Cannot use core devices on a backend (%s)"
                           " as XInput devices\n",
                           dmxInput->name);
                } else {
                    dmxInputCopyLocal(dmxInput, &DMXBackendMou);
                    dmxInputCopyLocal(dmxInput, &DMXBackendKbd);
                    dmxLogInput(dmxInput,
                                "Using backend input from %s\n",
                                dmxInput->name);
                }
                ++found;
                break;
            }
        }
        if (!found) {
            dmxInputCopyLocal(dmxInput, &DMXConsoleMou);
            dmxInputCopyLocal(dmxInput, &DMXConsoleKbd);
            dmxLogInput(dmxInput,
                        "Using console input from %s\n", dmxInput->name);
        }
    }

    dmxArgFree(a);

    for (i = 0; i < dmxInput->numDevs; i++) {
        DMXLocalInputInfoPtr dmxLocal = dmxInput->devs[i];
        DeviceIntPtr         pDevice  = dmxAddDevice(dmxLocal);

#ifndef XINPUT
        if (!dmxInput->core)
            dmxLog(dmxFatal,
                   "This server was not compiled to support the XInput"
                   " extension, but %s is not a core device.\n",
                   dmxLocal->name);
#endif
        if (dmxLocal->isCore) {
            if (dmxLocal->type == DMX_LOCAL_MOUSE)    pPointer  = pDevice;
            if (dmxLocal->type == DMX_LOCAL_KEYBOARD) pKeyboard = pDevice;
            if (pPointer && pKeyboard) {
                dmxLogInput(dmxInput,
                            "Using %s and %s as true core devices\n",
                            pKeyboard->name, pPointer->name);
                dmxeqInit(&pKeyboard->public, &pPointer->public);
            }
        }
    }

    dmxInput->processInputEvents    = dmxProcessInputEvents;
    
    RegisterBlockAndWakeupHandlers(dmxBlockHandler,
                                   dmxWakeupHandler,
                                   dmxInput);
}

static void dmxInputFreeLocal(DMXLocalInputInfoRec *local)
{
    if (!local) return;
    if (local->isCore && local->type == DMX_LOCAL_MOUSE)
        dmxLocalCorePointer  = NULL;
    if (local->isCore && local->type == DMX_LOCAL_KEYBOARD)
        dmxLocalCoreKeyboard = NULL;
    if (local->destroy_private) local->destroy_private(local->private);
    if (local->history)         xfree(local->history);
    local->private   = NULL;
    local->history   = NULL;
    xfree(local);
}

void dmxInputFree(DMXInputInfo *dmxInput)
{
    int i;
    
    if (!dmxInput) return;

    for (i = 0; i < dmxInput->numDevs; i++) {
        dmxInputFreeLocal(dmxInput->devs[i]);
        dmxInput->devs[i] = NULL;
    }
    xfree(dmxInput->devs);
    dmxInput->devs    = NULL;
    dmxInput->numDevs = 0;
}


void dmxInputLogDevices(void)
{
    int i, j;
    int total;

    for (total = 0, j = 0; j < dmxNumInputs; j++)
        total += dmxInputs[j].numDevs;
    
    dmxLog(dmxInfo, "%d devices:\n", total);
    dmxLog(dmxInfo, "  Id Name                 Classes\n");
    for (j = 0; j < dmxNumInputs; j++) {
        DMXInputInfo *dmxInput = &dmxInputs[j];
        const char   *pt = strchr(dmxInput->name, ',');
        int          len = pt ? pt-dmxInput->name : strlen(dmxInput->name);

        for (i = 0; i < dmxInput->numDevs; i++) {
            DeviceIntPtr pDevice = dmxInput->devs[i]->pDevice;
            if (pDevice) {
                dmxLog(dmxInfo, "  %2d %-20.20s",
                       pDevice->id,
                       pDevice->name);
                if (pDevice->key)        dmxLogCont(dmxInfo, " key");
                if (pDevice->valuator)   dmxLogCont(dmxInfo, " val");
                if (pDevice->button)     dmxLogCont(dmxInfo, " btn");
                if (pDevice->focus)      dmxLogCont(dmxInfo, " foc");
                if (pDevice->kbdfeed)    dmxLogCont(dmxInfo, " fb/kbd");
                if (pDevice->ptrfeed)    dmxLogCont(dmxInfo, " fb/ptr");
                if (pDevice->intfeed)    dmxLogCont(dmxInfo, " fb/int");
                if (pDevice->stringfeed) dmxLogCont(dmxInfo, " fb/str");
                if (pDevice->bell)       dmxLogCont(dmxInfo, " fb/bel");
                if (pDevice->leds)       dmxLogCont(dmxInfo, " fb/led");
                dmxLogCont(dmxInfo, "\t[i%d/%*.*s] %s\n",
                           dmxInput->index, len, len, dmxInput->name,
                           dmxInput->devs[i]->isCore
                           ? "core"
                           : (dmxInput->devs[i]->sendsCore
                              ? "extension (sends core events)"
                              : "extension"));
            }
        }
    }
}
