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
#include "dmxcb.h"
#include "dmxcommon.h"
#include "dmxmotion.h"
#include "dmxeq.h"
#include "dmxsigio.h"
#include "keysym.h"
#include "opaque.h"
#include "inputstr.h"
#include "mipointer.h"

#ifdef XINPUT
#include "XI.h"
#include "XIproto.h"
#include "XIstubs.h"
#include "exglobals.h"
#endif

#ifdef XTESTEXT1
extern int dmxXTestEvent(xEvent *xE);
#endif

extern char dispatchException;
static int  dmxGlobalX, dmxGlobalY; /* Global cursor position */

#define DMX_EVENTS_DEBUG 0

static int dmxApplyFunctions(DMXInputInfo *dmxInput, DMXFunctionType f)
{
    int i;
    int rc = 0;

    for (i = 0; i < dmxInput->numDevs; i+= dmxInput->devs[i]->binding)
        if (dmxInput->devs[i]->functions)
            rc += dmxInput->devs[i]->functions(dmxInput->devs[i]->private, f);
    return rc;
}

static int dmxCheckFunctionKeys(DMXLocalInputInfoPtr dmxLocal,
                                int type,
                                KeySym keySym,
                                unsigned short state)
{
    if (dmxLocal->sendsCore)
        state = dmxLocalCoreKeyboard->pDevice->key->state;
    else if (!state && dmxLocal->pDevice->key)
        state = dmxLocal->pDevice->key->state;
    
#if DMX_EVENTS_DEBUG
    dmxLog(dmxDebug,
           "dmxCheckFunctionKeys: keySym=0x%04x %s state=0x%04x\n",
           keySym, type == KeyPress ? "press" : "release", state);
#endif

    if ((state & (ControlMask|Mod1Mask)) != (ControlMask|Mod1Mask)) return 0;

    switch (keySym) {
    case XK_g:
        if (type == KeyPress)
            dmxApplyFunctions(dmxLocal->dmxInput, DMX_FUNCTION_GRAB);
        return 1;
    case XK_f:
        if (type == KeyPress)
            dmxApplyFunctions(dmxLocal->dmxInput, DMX_FUNCTION_FINE);
        return 1;
    case XK_q:
        if (type == KeyPress && dmxLocal->sendsCore)
            if (dmxApplyFunctions(dmxLocal->dmxInput,
                                  DMX_FUNCTION_TERMINATE)) {
                dmxLog(dmxInfo, "User request for termination\n");
                dispatchException |= DE_TERMINATE;
            }
        return 1;
    }
    
    return 0;
}

#ifdef XINPUT
static void dmxEnqueueExtEvent(DMXLocalInputInfoPtr dmxLocal, xEvent *e,
                               unsigned char state, DMXBlockType block)
{
    xEvent                 xE[2];
    deviceKeyButtonPointer *xev    = (deviceKeyButtonPointer *)xE;
    deviceValuator         *xv     = (deviceValuator *)xev+1;
    DeviceIntPtr           pDevice = dmxLocal->pDevice;
    int                    rootX, rootY;
    int                    type;

    miPointerPosition(&rootX, &rootY);

    switch (e->u.u.type) {
    case KeyPress:      type = DeviceKeyPress;      break;
    case KeyRelease:    type = DeviceKeyRelease;    break;
    case ButtonPress:   type = DeviceButtonPress;   break;
    case ButtonRelease: type = DeviceButtonRelease; break;
    case MotionNotify:
        dmxLog(dmxError,
               "dmxEnqueueExtEvent: MotionNotify not allowed here\n");
        return;
    default:
        dmxLogInput(dmxLocal->dmxInput,
                    "dmxEnqueueExtEvent: Unhandled %s event (%d)\n",
                    e->u.u.type >= LASTEvent ? "extension" : "non-extension",
                    e->u.u.type);
        return;
    }

    switch (e->u.u.type) {
        /* In ProcessOtherEvent, device_state is set from the underlying
         * *ClassPtr. */
    case KeyPress:
    case KeyRelease:
        if (pDevice->key)    pDevice->key->state    = state;
        break;
    case ButtonPress:
    case ButtonRelease:
        if (pDevice->button) pDevice->button->state = state;
        break;
    }
    
    xev->type          = type;
    xev->detail        = e->u.u.detail;
    xev->time          = e->u.keyButtonPointer.time;
    xev->root_x        = rootX;
    xev->root_y        = rootY;
    xev->deviceid      = pDevice->id | MORE_EVENTS;

    xv->type           = DeviceValuator;
    xv->deviceid       = pDevice->id;
    xv->num_valuators  = 0;
    xv->first_valuator = 0;

    if (block) dmxSigioBlock();
    dmxeqEnqueue(xE);
    if (block) dmxSigioUnblock();
}
#endif

static DMXScreenInfo *dmxFindFirstScreen(int x, int y)
{
    int i;

    for (i = 0; i < dmxNumScreens; i++) {
        DMXScreenInfo *dmxScreen = &dmxScreens[i];
        if (x >= dmxScreen->originX
            && x < dmxScreen->originX + dmxScreen->width
            && y >= dmxScreen->originY
            && y < dmxScreen->originY + dmxScreen->height) {
            return dmxScreen;
        }
    }
    return NULL;
}

static void dmxCoreMotion(int x, int y, int delta, DMXBlockType block)
{
    DMXScreenInfo *dmxScreen;
    DMXInputInfo  *dmxInput;
    ScreenPtr     pScreen;
    int           localX;
    int           localY;
    int           i;

    if (dmxGlobalX == x && dmxGlobalY == y) return;
    
#if DMX_EVENTS_DEBUG > 1
            dmxLog(dmxDebug,
                   "dmxCoreMotion(%d,%d,%d) dmxGlobalX=%d dmxGlobalY=%d\n",
                   x, y, delta, dmxGlobalX, dmxGlobalY);
#endif

    dmxGlobalX = x;
    dmxGlobalY = y;

    if (dmxGlobalX < 0)                dmxGlobalX = 0;
    if (dmxGlobalY < 0)                dmxGlobalY = 0;
    if (dmxGlobalX >= dmxGlobalWidth)  dmxGlobalX = dmxGlobalWidth + delta;
    if (dmxGlobalY >= dmxGlobalHeight) dmxGlobalY = dmxGlobalHeight + delta;
    
    if ((dmxScreen = dmxFindFirstScreen(dmxGlobalX, dmxGlobalY))) {
        localX = dmxGlobalX - dmxScreen->originX;
        localY = dmxGlobalY - dmxScreen->originY;
        if ((pScreen = miPointerCurrentScreen())
            && pScreen->myNum == dmxScreen->index) {
                                /* Screen is old screen */
            if (block) dmxSigioBlock();
            miPointerAbsoluteCursor(localX, localY, GetTimeInMillis());
            if (block) dmxSigioUnblock();
        } else {
                                /* Screen is new */
#if DMX_EVENTS_DEBUG > 1
            dmxLog(dmxDebug,
                   "   New screen: old=%d new=%d localX=%d localY=%d\n",
                   pScreen->myNum, dmxScreen->index, localX, localY);
#endif
            if (block) dmxSigioBlock();
            dmxeqProcessInputEvents();
            miPointerSetNewScreen(dmxScreen->index, localX, localY);
            miPointerAbsoluteCursor(localX, localY, GetTimeInMillis());
            if (block) dmxSigioUnblock();
        }
        miPointerPosition(&localX, &localY);

        if ((pScreen = miPointerCurrentScreen())) {
            dmxGlobalX = localX + dmxScreens[pScreen->myNum].originX;
            dmxGlobalY = localY + dmxScreens[pScreen->myNum].originY;
#if DMX_EVENTS_DEBUG > 1
            dmxLog(dmxDebug,
                   "   Moved to dmxGlobalX=%d dmxGlobalY=%d"
                   " on screen index=%d/%d localX=%d localY=%d\n",
                   dmxGlobalX, dmxGlobalY,
                   dmxScreen ? dmxScreen->index : -1, pScreen->myNum,
                   localX, localY);
#endif
        }
    }
                                /* Send updates down to all core input
                                 * drivers */
    for (i = 0, dmxInput = &dmxInputs[0]; i < dmxNumInputs; i++, dmxInput++) {
        int j;

        for (j = 0; j < dmxInput->numDevs; j += dmxInput->devs[j]->binding)
            if (dmxInput->devs[j]->sendsCore
                && dmxInput->devs[j]->update_position)
                dmxInput->devs[j]->update_position(dmxInput->devs[j]->private,
                                                   dmxGlobalX, dmxGlobalY);
    }
#if DMX_EVENTS_DEBUG > 1
    if ((pScreen = miPointerCurrentScreen())
        && pScreen->myNum != dmxScreen->index) 
        dmxLog(dmxDebug,
               "   Warning ***** miPointerCurrentScreen = %d, not %d\n",
               pScreen->myNum, dmxScreen->index);
#endif
}

#ifdef XINPUT
#define DMX_MAX_AXES 32         /* Max axes reported by this routine */
static void dmxExtMotion(DMXLocalInputInfoPtr dmxLocal,
                         int numAxes, int *v, int firstAxis, int axesCount,
                         DMXMotionType type, DMXBlockType block)
{
    DeviceIntPtr           pDevice = dmxLocal->pDevice;
    xEvent                 xE[2 * DMX_MAX_AXES/6];
    deviceKeyButtonPointer *xev    = (deviceKeyButtonPointer *)xE;
    deviceValuator         *xv     = (deviceValuator *)xev+1;
    int                    thisX   = 0;
    int                    thisY   = 0;
    int                    rootX, rootY;
    int                    i;
    int                    count;

    memset(xE, 0, sizeof(xE));
    miPointerPosition(&rootX, &rootY);

    if (numAxes > DMX_MAX_AXES) numAxes = DMX_MAX_AXES;

    if (!pDevice->valuator->mode && numAxes == 2) {
                                /* The dmx console is a relative mode
                                 * device that sometimes reports
                                 * absolute motion.  It only has two
                                 * axes. */
        if (type == DMX_RELATIVE) {
            thisX = -v[0];
            thisY = -v[1];
            dmxLocal->lastX += thisX;
            dmxLocal->lastY += thisY;
            if (dmxLocal->update_position)
                dmxLocal->update_position(dmxLocal->private,
                                          dmxLocal->lastX, dmxLocal->lastY);
        } else {                    /* Convert to relative */
            if (dmxLocal->lastX || dmxLocal->lastY) {
                thisX = v[0] - dmxLocal->lastX;
                thisY = v[1] - dmxLocal->lastY;
            }
            dmxLocal->lastX = v[0];
            dmxLocal->lastY = v[1];
        }
        v[0] = thisX;
        v[1] = thisY;
    }

    if (axesCount <= 6) {
                                /* Optimize for the common case when
                                 * only 1 or 2 axes change. */
            xev->time          = GetTimeInMillis();
            xev->type          = DeviceMotionNotify;
            xev->detail        = 0;
            xev->deviceid      = pDevice->id | MORE_EVENTS;
            xev->root_x        = rootX;
            xev->root_y        = rootY;
            
            xv->type           = DeviceValuator;
            xv->deviceid       = pDevice->id;
            xv->num_valuators  = axesCount;
            xv->first_valuator = firstAxis;
            xv->valuator0      = v[firstAxis+0];
            xv->valuator1      = v[firstAxis+1];
            xv->valuator2      = v[firstAxis+2];
            xv->valuator3      = v[firstAxis+3];
            xv->valuator4      = v[firstAxis+4];
            xv->valuator5      = v[firstAxis+5];
            
            count              = 2;
    } else {
        for (i = 0, count = 0; i < numAxes; i += 6) {
            xev->time          = GetTimeInMillis();
            xev->type          = DeviceMotionNotify;
            xev->detail        = 0;
            xev->deviceid      = pDevice->id | MORE_EVENTS;
            xev->root_x        = rootX;
            xev->root_y        = rootY;
            xev               += 2;
            
            xv->type           = DeviceValuator;
            xv->deviceid       = pDevice->id;
            xv->num_valuators  = (i+6 >= numAxes ? numAxes - i : 6);
            xv->first_valuator = i;
            xv->valuator0      = v[i+0];
            xv->valuator1      = v[i+1];
            xv->valuator2      = v[i+2];
            xv->valuator3      = v[i+3];
            xv->valuator4      = v[i+4];
            xv->valuator5      = v[i+5];
            xv                += 2;
            
            count             += 2;
        }
    }

    if (block) dmxSigioBlock();
    dmxPointerPutMotionEvent(pDevice, numAxes, v, xev->time);
    dmxeqEnqueue(xE);
    if (block) dmxSigioUnblock();
}
#endif

static int dmxGetButtonMapping(DMXLocalInputInfoPtr dmxLocal, int button)
{
    ButtonClassPtr b = dmxLocal->pDevice->button;

    if (button > b->numButtons) { /* This shouldn't happen. */
        dmxLog(dmxWarning, "Button %d pressed, but only %d buttons?!?\n",
               button, b->numButtons);
        return button;
    }
    return b->map[button];
}

void dmxGetGlobalPosition(int *x, int *y)
{
    *x = dmxGlobalX;
    *y = dmxGlobalY;
}

void dmxMotion(DevicePtr pDev, int numAxes, int *v,
               int first, int count, DMXMotionType type, DMXBlockType block)
{
#ifdef XINPUT
    GETDMXLOCALFROMPDEV;

    if (!dmxLocal->sendsCore) {
        dmxExtMotion(dmxLocal, numAxes, v, first, count, type, block);
        return;
    }
#endif
    switch (type) {
      case DMX_RELATIVE:          dmxCoreMotion(dmxGlobalX - v[0],
                                                dmxGlobalY - v[1],
                                                0, block);              break;
      case DMX_ABSOLUTE:          dmxCoreMotion(v[0], v[1], 0, block);  break;
      case DMX_ABSOLUTE_CONFINED: dmxCoreMotion(v[0], v[1], -1, block); break;
    }
}

static KeySym dmxKeyCodeToKeySym(DMXLocalInputInfoPtr dmxLocal,
                                 KeyCode keyCode)
{
    KeySymsPtr pKeySyms = NULL;

    if (!dmxLocal || !dmxLocal->pDevice || !dmxLocal->pDevice->key)
        return NoSymbol;
    pKeySyms = &dmxLocal->pDevice->key->curKeySyms;
    if (!pKeySyms) return NoSymbol;
    
    if (keyCode > pKeySyms->minKeyCode && keyCode <= pKeySyms->maxKeyCode) {
#if DMX_EVENTS_DEBUG
        dmxLog(dmxDebug, "Translated keyCode=%d to keySym=0x%04x\n",
               keyCode,
               pKeySyms->map[(keyCode - pKeySyms->minKeyCode)
                             * pKeySyms->mapWidth]);
#endif
               
        return pKeySyms->map[(keyCode - pKeySyms->minKeyCode)
                             * pKeySyms->mapWidth];
    }
    return NoSymbol;
}

static KeyCode dmxKeySymToKeyCode(DMXLocalInputInfoPtr dmxLocal, KeySym keySym,
                                  int tryFirst)
{
    KeySymsPtr pKeySyms = &dmxLocal->pDevice->key->curKeySyms;
    int        i;

                                /* Optimize for similar maps */
    if (tryFirst >= pKeySyms->minKeyCode
        && tryFirst <= pKeySyms->maxKeyCode
        && pKeySyms->map[(tryFirst - pKeySyms->minKeyCode)
                         * pKeySyms->mapWidth] == keySym)
        return tryFirst;

    for (i = pKeySyms->minKeyCode; i <= pKeySyms->maxKeyCode; i++) {
        if (pKeySyms->map[(i - pKeySyms->minKeyCode)
                          * pKeySyms->mapWidth] == keySym) {
#if DMX_EVENTS_DEBUG
            dmxLog(dmxDebug,
                   "Translated keySym=0x%04x to keyCode=%d"
                   " (reverses to core keySym=0x%04x)\n",
                   keySym, i, dmxKeyCodeToKeySym(dmxLocalCoreKeyboard,i));
#endif
            return i;
        }
    }
    return 0;
}

static int dmxFixup(DevicePtr pDev, int detail, KeySym keySym)
{
    GETDMXLOCALFROMPDEV;
    int keyCode;
    
    if (!dmxLocal->pDevice->key) {
        dmxLog(dmxWarning, "dmxFixup: not a keyboard device (%s)\n",
               dmxLocal->pDevice->name);
        return NoSymbol;
    }
    if (!keySym) keySym = dmxKeyCodeToKeySym(dmxLocal, detail);
    if (keySym == NoSymbol) return detail;
    keyCode = dmxKeySymToKeyCode(dmxLocalCoreKeyboard, keySym, detail);

    return keyCode ? keyCode : detail;
}

void dmxEnqueue(DevicePtr pDev, int type, int detail, KeySym keySym,
                unsigned short state, DMXBlockType block)
{
    GETDMXLOCALFROMPDEV;
    xEvent xE;

#if DMX_EVENTS_DEBUG > 2
    dmxLog(dmxDebug, "dmxEnqueue: Enqueuing type=%d detail=0x%0x\n",
           type, detail);
#endif

    switch (type) {
    case KeyPress:
    case KeyRelease:
        if (!keySym) keySym = dmxKeyCodeToKeySym(dmxLocal, detail);
        if (dmxCheckFunctionKeys(dmxLocal, type, keySym, state))
            return;
        if (dmxLocal->sendsCore && dmxLocal != dmxLocalCoreKeyboard)
            xE.u.u.detail = dmxFixup(pDev, detail, keySym);
        break;
    case ButtonPress:
    case ButtonRelease:
        detail = dmxGetButtonMapping(dmxLocal, detail);
        break;
    case MotionNotify:
        /* All MotionNotify events should be sent via dmxCoreMotion and
         * dmxExtMotion -- no input driver should build motion events by
         * hand. */
        dmxLog(dmxError, "dmxEnqueueXEvent: MotionNotify not allowed here\n");
        break;
                                /* Always ignore these events */
    case EnterNotify:
    case LeaveNotify:
    case KeymapNotify:
        return;
        
    default:
#if 1 || DMX_EVENTS_DEBUG       /* FIXME: remove 1 || */
        if (type >= LASTEvent) {
            dmxLogInput(dmxLocal->dmxInput,
                        "Unhandled extension event: %d\n", type);
        } else {
            dmxLogInput(dmxLocal->dmxInput, "Unhandled event: %d (%s)\n",
                        type, dmxEventName(type));
        }
#endif
        return;
    }

    memset(&xE, 0, sizeof(xE));
    xE.u.u.type                = type;
    xE.u.u.detail              = detail;
    xE.u.keyButtonPointer.time = GetTimeInMillis();

#ifdef XTESTEXT1
    if (dmxXTestEvent(&xE)) return;
#endif

#ifdef XINPUT
    if (!dmxLocal->sendsCore) dmxEnqueueExtEvent(dmxLocal, &xE, state, block);
    else
#endif
        dmxeqEnqueue(&xE);
}

int dmxCheckSpecialKeys(DevicePtr pDev,
                        int type,
                        KeySym keySym,
                        unsigned short state)
{
    GETDMXLOCALFROMPDEV;
    int          vt        = 0;

    if (!dmxLocal->sendsCore) return 0; /* Only for core devices */

#if DMX_EVENTS_DEBUG
    dmxLog(dmxDebug,
           "dmxCheckSpecialKeys: %s keySym=0x%04x state=0x%04x\n",
           type == KeyPress ? "press" : "release", keySym, state);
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
        dmxLocal->dmxInput->vt_switch_pending = vt;
        return vt;
    }

    return 0;                   /* Do nothing */
}
