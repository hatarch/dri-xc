/* $XFree86$ */
/*
 * Copyright 2001,2002 Red Hat Inc., Durham, North Carolina.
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
 */

/* Core devices on the back end X server -- like Xnest. */

#include "inputstr.h"
#include "input.h"
#include "keysym.h"
#include "mipointer.h"
#include "mi.h"
#include "scrnintstr.h"

#include "dmxinputinit.h"
#include "dmxevents.h"
#include "dmxcommon.h"
#include "dmxprop.h"

#include "globals.h"

#include "XInput.h"

typedef struct _myPrivate {
    DMX_COMMON_PRIVATE;
} myPrivate;

void dmxCommonKbdBell(DevicePtr pDev, int volume, int pitch, int duration)
{
    GETPRIVFROMPDEV;
    XBell(priv->display, volume);
}

pointer dmxCommonKbdGetMap(DevicePtr pDev, KeySymsPtr pKeySyms, CARD8 *pModMap)
{
    GETPRIVFROMPDEV;
    int             min_keycode;
    int             max_keycode;
    int             map_width;
    KeySym          *keyboard_mapping;
    XModifierKeymap *modifier_mapping;
    int             i, j;

                                /* Compute pKeySyms */
    XDisplayKeycodes(priv->display, &min_keycode, &max_keycode);
    keyboard_mapping     = XGetKeyboardMapping(priv->display,
                                               min_keycode,
                                               max_keycode - min_keycode + 1,
                                               &map_width);
    pKeySyms->minKeyCode = min_keycode;
    pKeySyms->maxKeyCode = max_keycode;
    pKeySyms->mapWidth   = map_width;
    pKeySyms->map        = keyboard_mapping;


                                /* Compute pModMap  */
    modifier_mapping     = XGetModifierMapping(priv->display);
    for (i = 0; i < MAP_LENGTH; i++) pModMap[i] = 0;
    for (j = 0; j < 8; j++) {
        int max_keypermod = modifier_mapping->max_keypermod;
        
        for (i = 0; i < max_keypermod; i++) {
            CARD8 keycode = modifier_mapping->modifiermap[j*max_keypermod + i];
            if (keycode) pModMap[keycode] |= 1 << j;
        }
    }
    XFreeModifiermap(modifier_mapping);

    return keyboard_mapping; /* High-level code frees with XFree */
}

int dmxCommonKbdOn(DevicePtr pDev)
{
    GETPRIVFROMPDEV;
    priv->eventMask |= DMX_KEYBOARD_EVENT_MASK;
    XSelectInput(priv->display, priv->window, priv->eventMask);
    if (priv->backendScreen)
        XSetInputFocus(priv->display, priv->window, RevertToPointerRoot,
                       CurrentTime);
    return -1;
}

void dmxCommonKbdOff(DevicePtr pDev)
{
    GETPRIVFROMPDEV;
    priv->eventMask &= ~DMX_KEYBOARD_EVENT_MASK;
    XSelectInput(priv->display, priv->window, priv->eventMask);
}

void dmxCommonMouGetMap(DevicePtr pDev, unsigned char *map, int *nButtons)
{
    GETPRIVFROMPDEV;
    int i;
    
    *nButtons = XGetPointerMapping(priv->display, map, DMX_MAX_BUTTONS);
    for (i = 0; i <= *nButtons; i++) map[i] = i;
}

static void *dmxCommonXSelect(DMXScreenInfo *dmxScreen, void *closure)
{
    myPrivate *priv = closure;
    dmxLog(dmxDebug,"XSelectInput on display %p (win=%lu) 0x%08x\n",
           dmxScreen->display, dmxScreen->window, priv->eventMask);
    XSelectInput(dmxScreen->display, dmxScreen->window, priv->eventMask);
    return NULL;
}

int dmxCommonMouOn(DevicePtr pDev)
{
    GETPRIVFROMPDEV;

    if (!priv) return -1;
    priv->eventMask |= DMX_POINTER_EVENT_MASK;
    if (dmxShadowFB) {
        XWarpPointer(priv->display, priv->window, priv->window,
                     0, 0, 0, 0,
                     priv->initPointerX,
                     priv->initPointerY);
        XSync(priv->display, False);
    }
    if (!priv->backendScreen)
        XSelectInput(priv->display, priv->window, priv->eventMask);
    else
        dmxPropertyIterateServer(priv->backendScreen, dmxCommonXSelect, priv);
    
    return -1;
}

void dmxCommonMouOff(DevicePtr pDev)
{
    GETPRIVFROMPDEV;
    
    if (!priv) return;
    priv->eventMask &= ~DMX_POINTER_EVENT_MASK;
    if (!priv->backendScreen)
        XSelectInput(priv->display, priv->window, priv->eventMask);
    else
        dmxPropertyIterateServer(priv->backendScreen, dmxCommonXSelect, priv);
}

static void *dmxCommonAddEnabledDevice(DMXScreenInfo *dmxScreen, void *closure)
{
    dmxLog(dmxDebug,"AddEnabledDevice on display %p (win=%lu)\n",
           dmxScreen->display, dmxScreen->window);
    AddEnabledDevice(XConnectionNumber(dmxScreen->display));
    return NULL;
}

void dmxCommonEnableDevice(pointer private)
{
    GETONLYPRIVFROMPRIVATE;
    
    if (!priv) return;
    if (!priv->backendScreen)
        AddEnabledDevice(XConnectionNumber(priv->display));
    else
        dmxPropertyIterateServer(priv->backendScreen,
                                 dmxCommonAddEnabledDevice,
                                 NULL);

}

int dmxFindPointerScreen(int x, int y)
{
    int i;

    for (i = 0; i < dmxNumScreens; i++) {
	if (x >= dixScreenOrigins[i].x
            && x < dixScreenOrigins[i].x + screenInfo.screens[i]->width
            && y >= dixScreenOrigins[i].y
            && y < dixScreenOrigins[i].y + screenInfo.screens[i]->height)
	    return i;
    }
    return -1;
}
