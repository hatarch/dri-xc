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

#define DEBUG 0

/* Core devices on the back end X server -- like Xnest. */

#include "inputstr.h"
#include "input.h"
#include "keysym.h"
#include "mipointer.h"
#include "mi.h"
#include "scrnintstr.h"

#include "dmxinputinit.h"
#include "dmxevents.h"
#include "dmxbackend.h"
#include "dmxcommon.h"

#include "XInput.h"

typedef struct _myPrivate {
    DMX_COMMON_PRIVATE;
    int                     lastX;
    int                     lastY;
} myPrivate;

pointer dmxBackendCreatePrivate(DMXInputInfo *dmxInput)
{
    myPrivate *priv = xalloc(sizeof(*priv));
    memset(priv, 0, sizeof(*priv));
    priv->dmxInput  = dmxInput;
    return priv;
}

void dmxBackendDestroyPrivate(pointer private)
{
    if (private) xfree(private);
}


static Bool dmxEventPredicate(Display *display, XEvent *event, char *args)
{
    return TRUE;
}

void dmxBackendCollectEvents(pointer private)
{
    GETPRIVFROMPRIVATE;
    XEvent X;
    xEvent x;
    int    curX, curY;

    if (priv->lastX < 0 || priv->lastY < 0) {
	priv->lastX = priv->width / 2;
	priv->lastY = priv->height / 2;
    }

    while (XCheckIfEvent(priv->display, &X, dmxEventPredicate, NULL)) {
	switch (X.type) {
	case MotionNotify:
	    miPointerPosition(&curX, &curY);
            
	    x.u.keyButtonPointer.time  = GetTimeInMillis();
	    x.u.keyButtonPointer.rootX = curX + X.xmotion.x - priv->lastX;
	    x.u.keyButtonPointer.rootY = curY + X.xmotion.y - priv->lastY;
            x.u.keyButtonPointer.pad1  = 0; /* absolute motion */
	    x.u.u.type                 = MotionNotify;
            x.u.u.detail               = 0;
            
	    priv->lastX                = X.xmotion.x;
	    priv->lastY                = X.xmotion.y;
#if DEBUG
	    dmxLog(dmxDebug,
                   "dmxBackendCollectEvents: cursor position is (%4d, %3d)\n",
                   curX, curY);
	    dmxLog(dmxDebug,
                   "dmxBackendCollectEvents: BE was (%4d, %3d) is (%4d, %3d), "
		   "FE is (%4d, %3d)\n",
		   priv->lastX, priv->lastY, X.xmotion.x, X.xmotion.y,
		   x.u.keyButtonPointer.rootX, x.u.keyButtonPointer.rootY);
#endif
            dmxEnqueueRawEvent(&x);
	    break;

	default:
            dmxEnqueueXEvent(dmxInput, &X);
	    break;
	}
    }
}

void dmxBackendProcessInput(pointer private)
{
    GETONLYPRIVFROMPRIVATE;

    if ((priv->lastX != priv->width / 2)
        || (priv->lastY != priv->height / 2)) {
	priv->lastX = priv->width / 2;
	priv->lastY = priv->height / 2;
	XWarpPointer(priv->display, priv->window, priv->window,
		     0, 0, 0, 0, priv->lastX, priv->lastY);
    }
}

void dmxBackendInitialize(pointer private)
{
    GETPRIVFROMPRIVATE;
    XExtensionVersion *ext;
    XDeviceInfo       *devices;
    DMXScreenInfo     *dmxScreen;
    int               num;
    int               i;

    /* Fill in myPrivate */
    for (i = 0,dmxScreen = &dmxScreens[0]; i<dmxNumScreens; i++,dmxScreen++) {
        if (!strcmp(dmxInput->name, dmxScreen->name)) {
            priv->display            = dmxScreen->display;
            priv->window             = dmxScreen->window;
            priv->width              = dmxScreen->width;
            priv->height             = dmxScreen->height;
            break;
        }
    }
    if (i >= dmxNumScreens)
        dmxLog(dmxFatal,
               "%s is not an existing backend display - cannot initialize\n",
               dmxInput->name);
    
    /* Finish dmxInput initialization using computed values or constants. */
    priv->initPointerX       = priv->width / 2;
    priv->initPointerY       = priv->height / 2;
    priv->eventMask          = 0;
    priv->lastX              = -1;
    priv->lastY              = -1;

    /* Print out information about the XInput Extension. */
    ext = XGetExtensionVersion(priv->display, INAME);
    if (ext && ext != (XExtensionVersion *)NoSuchExtension) {
        dmxLogInput(dmxInput, "%s version %d.%d\n",
                    INAME, ext->major_version, ext->minor_version);
        devices = XListInputDevices(priv->display, &num);
        if (num)
            dmxLogInput(dmxInput, "Extended devices:\n");
        for (i = 0; i < num; i++) {
            const char *kind = "Unknown";
            switch (devices[i].use) {
            case IsXPointer:         kind = "XPointer";         break;
            case IsXKeyboard:        kind = "XKeyboard";        break;
            case IsXExtensionDevice: kind = "XExtensionDevice"; break;
            }
            dmxLogInput(dmxInput, "  \"%s\": %s\n",
                        devices[i].name ? devices[i].name : "<noname>", kind);
        }
        XFreeDeviceList(devices);
    }
}

