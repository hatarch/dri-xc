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
#include "Xos.h"
#include <errno.h>
#include <linux/input.h>
#include <X11/Xmu/SysUtil.h>

#define USB_MOUSE_DEBUG 1

/*****************************************************************************/
/* Define some macros to make it easier to move this file to another
 * part of the Xserver tree.  All calls to the dmx* layer are #defined
 * here for the .c file.  The .h file will also have to be edited. */
#include "dmxinputinit.h"
#include "usb-mouse.h"

#define GETPRIV       myPrivate *priv                            \
                      = ((DMXLocalInputInfoPtr)(pDev->devicePrivate))->private

#define LOG0(f)       dmxLog(dmxDebug,f)
#define LOG1(f,a)     dmxLog(dmxDebug,f,a)
#define LOG2(f,a,b)   dmxLog(dmxDebug,f,a,b)
#define LOG3(f,a,b,c) dmxLog(dmxDebug,f,a,b,c)
#define FATAL0(f)     dmxLog(dmxFatal,f)
#define FATAL1(f,a)   dmxLog(dmxFatal,f,a)
#define FATAL2(f,a,b) dmxLog(dmxFatal,f,a,b)
#define MOTIONPROC    dmxMotionProcPtr
#define ENQUEUEPROC   dmxEnqueueProcPtr
#define CHECKPROC     dmxCheckSpecialProcPtr

/* End of interface definitions. */
/*****************************************************************************/

typedef struct _myPrivate {
    DeviceIntPtr   pMouse;
    int            fd;
} myPrivate;

void mouUSBRead(DevicePtr pDev,
                MOTIONPROC motion,
                ENQUEUEPROC enqueue,
                CHECKPROC checkspecial)
{
    GETPRIV;
    xEvent             xE;
    struct input_event raw;
    int                v[2];

#define PRESS(b)                                        \
    do {                                                \
        xE.u.keyButtonPointer.time = GetTimeInMillis(); \
        xE.u.u.type   = ButtonPress;                    \
        xE.u.u.detail = priv->pMouse->button->map[b];   \
        enqueue(pDev, &xE, NULL);                       \
    } while (0)

#define RELEASE(b)                                      \
    do {                                                \
        xE.u.keyButtonPointer.time = GetTimeInMillis(); \
        xE.u.u.type   = ButtonRelease;                  \
        xE.u.u.detail = priv->pMouse->button->map[b];   \
        enqueue(pDev, &xE, NULL);                       \
    } while (0)

    while (read(priv->fd, &raw, sizeof(raw)) > 0) {
#if USB_MOUSE_DEBUG > 1
        LOG3("MOU: type = %d, code = 0x%02x, value = %d\n",
             raw.type, raw.code, raw.value);
#endif
        switch (raw.type) {
        case EV_KEY:
                                /* raw.value = 1 for first, 2 for repeat */
            if (raw.code > BTN_MISC) {
                if (raw.value) PRESS(raw.code & 0x0f);
                else           RELEASE(raw.code & 0x0f);
            } else {
                xE.u.keyButtonPointer.time = GetTimeInMillis();
                xE.u.u.type   = raw.value ? KeyPress : KeyRelease;
                xE.u.u.detail = (raw.code & 0xff) + 8;
                enqueue(pDev, &xE, NULL);
            }
            break;
        case EV_REL:
            switch (raw.code) {
            case REL_X:
                v[0] = -raw.value;
                v[1] = 0;
                motion(pDev, 2, v, DMX_RELATIVE); break;
            case REL_Y:
                v[0] = 0;
                v[1] = -raw.value;
                motion(pDev, 2, v, DMX_RELATIVE); break;
            case REL_WHEEL:
                if (raw.value > 0) {
                    PRESS(4);
                    RELEASE(4);
                } else if (raw.value < 0) {
                    PRESS(5);
                    RELEASE(5);
                }
            }
            break;
        }
    }
}

void mouUSBInit(DevicePtr pDev)
{
    GETPRIV;
    char          name[64];
    int           i, j;
    char          buf[256] = { 0, };
    int           version;
    unsigned char mask[EV_MAX/8 + 1];

    if (priv->fd >=0) return;

#define test_bit(bit) (mask[(bit)/8] & (1 << ((bit)%8)))

    for (i = 0; i < 32; i++) {
        XmuSnprintf(name, sizeof(name), "/dev/input/event%d", i);
        if ((priv->fd = open(name, O_RDWR | O_NONBLOCK, 0)) >= 0) {
            ioctl(priv->fd, EVIOCGVERSION, &version);
            ioctl(priv->fd, EVIOCGNAME(sizeof(buf)), buf);
            ioctl(priv->fd, EVIOCGBIT(0, sizeof(mask)), mask);
#if USB_MOUSE_DEBUG
            LOG3("evdev version %d.%d.%d\n",
                 version >> 16, (version >> 8) & 0xff, version & 0xff);
            LOG2("%s: %s\n", name, buf);
#endif
            for (j = 0; j < EV_MAX; j++) {
                if (test_bit(j)) {
                    const char *type = "unknown";
                    switch(j) {
                    case EV_KEY: type = "keys/buttons"; break;
                    case EV_REL: type = "relative";     break;
                    case EV_ABS: type = "absolute";     break;
                    case EV_MSC: type = "reserved";     break;
                    case EV_LED: type = "leds";         break;
                    case EV_SND: type = "sound";        break;
                    case EV_REP: type = "repeat";       break;
                    case EV_FF:  type = "feedback";     break;
                    }
#if USB_MOUSE_DEBUG
                    LOG3("%s: Feature 0x%02x = %s\n", name, j, type);
#endif
                }
            }
            if (test_bit(EV_REL) && test_bit(EV_KEY)) break;
            close(priv->fd);
            priv->fd = -1;
        }
    }
    if (priv->fd < 0)
        FATAL1("mouUSBInit: Cannot open mouse port (%s)\n",
               strerror(errno));
}

int mouUSBOn(DevicePtr pDev)
{
    GETPRIV;

    if (priv->fd < 0) mouUSBInit(pDev);
    return priv->fd;
}

void mouUSBOff(DevicePtr pDev)
{
    GETPRIV;

    if (priv->fd >= 0) close(priv->fd);
    priv->fd = -1;
}

static void mouUSBGetMap(DevicePtr pDev, unsigned char *map, int *nButtons)
{
    int i;
    
    if (nButtons) *nButtons = 3;
    if (map) for (i = 0; i <= *nButtons; i++) map[i] = i;
}

pointer mouUSBCreatePrivate(DeviceIntPtr pMouse)
{
    myPrivate *priv = xalloc(sizeof(*priv));
    memset(priv, 0, sizeof(*priv));
    priv->fd     = -1;
    priv->pMouse = pMouse;
    return priv;
}

void mouUSBDestroyPrivate(pointer priv)
{
    if (priv) xfree(priv);
}

void mouUSBGetInfo(DevicePtr pDev, DMXLocalInitInfoPtr info)
{
    info->buttonClass      = 1;
    mouUSBGetMap(pDev, info->map, &info->numButtons);
    info->valuatorClass    = 1;
    info->numAxes          = 2;
    info->mode             = 0; /* Relative */
    info->minval           = 0;
    info->maxval           = 0;
    info->res              = 1;
    info->minres           = 0;
    info->maxres           = 1;
    info->ptrFeedbackClass = 1;
}
