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

#include "dmx.h"
#include "dmxprop.h"
#include "dmxlog.h"
#include <X11/Xmu/SysUtil.h>
#include <X11/Xatom.h>

#define DMX_ATOMNAME "DMX_NAME"
#define DMX_IDENT    "Xdmx"

extern char *display;

static int (*dmxOldHandler)(Display *, XErrorEvent *);

static int dmxPropertyErrorHandler(Display *dpy, XErrorEvent *ev)
{
    return 0;
}

static const unsigned char *dmxPropertyIdentifier(void)
{
    static char   buf[128];
    static int    initialized = 0;
    char          hostname[256];

    if (initialized++) return (unsigned char *)buf;
    
    XmuGetHostname(hostname, sizeof(hostname));
    XmuSnprintf(buf, sizeof(buf), "%s:%s:%s", DMX_IDENT, hostname, display);
    return (unsigned char *)buf;
}

void *dmxPropertyIterateServer(DMXScreenInfo *start,
                               void *(*f)(DMXScreenInfo *dmxScreen, void *),
                               void *closure)
{
    DMXScreenInfo *pt;
    
    if (!start->next) return f(start, closure);

    for (pt = start->next; /* condition at end of loop */; pt = pt->next) {
        void *retval;
        if ((retval = f(pt, closure))) return retval;
        if (pt == start) break;
    }
    return NULL;
}

static void dmxPropertySameServer(DMXScreenInfo *dmxScreen, Atom atom,
                                  Window window)
{
    int           i;

    for (i = 0; i < dmxNumScreens; i++) {
        if (dmxScreens[i].window == window) {
            dmxScreen->next    = (dmxScreens[i].next
                                  ? dmxScreens[i].next
                                  : &dmxScreens[i]);
            dmxScreens[i].next = dmxScreen;
            return;
        }
    }
    dmxLog(dmxWarning,
           "Windows %lu and %lu both on %s, but %lu not in dmxScreens\n",
           dmxScreen->window, window, dmxScreen->name, window);
}

/* Returns 0 if this is the only Xdmx session on the display; 1 otherwise. */
static int dmxPropertyCheckOtherServers(DMXScreenInfo *dmxScreen, Atom atom)
{
    Display       *dpy    = dmxScreen->display;
    XTextProperty tp;
    XTextProperty tproot;
    const char    *pt;
    int           retcode = 0;
    char          **list  = NULL;
    int           count   = 0;
    int           i;

    if (!XGetTextProperty(dpy, DefaultRootWindow(dpy), &tproot, atom)
        || !tproot.nitems) return 0;
    
                                /* Ignore BadWindow errors for this
                                 * routine because the window id stored
                                 * in the property might be old */
    XSetErrorHandler(dmxPropertyErrorHandler);
    for (pt = (const char *)tproot.value; pt && *pt; pt = pt ? pt + 1 : NULL) {
        if ((pt = strchr(pt, ','))) {
            Window win = strtol(pt+1, NULL, 10);
            if (XGetTextProperty(dpy, win, &tp, atom) && tp.nitems) {
                if (!strncmp(tp.value, DMX_IDENT, strlen(DMX_IDENT))) {
                    int flag = 0;
                    ++retcode;
                    for (i = 0; i < count; i++)
                        if (!strcmp(list[i], tp.value)) {
                            ++flag;
                            break;
                        }
                    if (flag) continue;
                    dmxLogOutputWarning(dmxScreen,
                                        "%s also running on %s\n",
                                        tp.value, dmxScreen->name);
                    list = xrealloc(list, ++count * sizeof(*list));
                    list[count-1] = xalloc(tp.nitems + 1);
                    strcpy(list[count-1], tp.value);
                }
            }
        }
    }
    XSetErrorHandler(dmxOldHandler);

    for (i = 0; i < count; i++) xfree(list[i]);
    xfree(list);
    if (!retcode) dmxLog(dmxDebug, "No Xdmx server running on backend\n");
    return retcode;
}

/* Returns 0 if this is the only Xdmx window on the display.  Otherwise,
 * returns the window ID of one of the other windows on the display. */
static Window dmxPropertyCheckOtherWindows(DMXScreenInfo *dmxScreen, Atom atom)
{
    Display       *dpy    = dmxScreen->display;
    XTextProperty tproot;
    XTextProperty tp;
    const char    *pt;

    if (!XGetTextProperty(dpy, DefaultRootWindow(dpy), &tproot, atom)
        || !tproot.nitems) return 0;
                                /* Ignore BadWindow errors for this
                                 * routine because the window id stored
                                 * in the property might be old */
    
    XSetErrorHandler(dmxPropertyErrorHandler);
    for (pt = (const char *)tproot.value; pt && *pt; pt = pt ? pt + 1 : NULL) {
        if ((pt = strchr(pt, ','))) {
            Window win = strtol(pt+1, NULL, 10);
            if (XGetTextProperty(dpy, win, &tp, atom) && tp.nitems) {
                dmxLog(dmxDebug,"On %s/%lu: %s\n",
                       dmxScreen->name, win, tp.value);
                if (!strcmp(tp.value, dmxPropertyIdentifier())) return win;
            }
        }
    }
    XSetErrorHandler(dmxOldHandler);
    return 0;
}

/* Returns 0 if this is the only Xdmx session on the display; 1 otherwise. */
int dmxPropertyDisplay(DMXScreenInfo *dmxScreen)
{
    Atom                atom;
    const unsigned char *id  = dmxPropertyIdentifier();
    Display             *dpy = dmxScreen->display;

    atom = XInternAtom(dpy, DMX_ATOMNAME, False);
    if (dmxPropertyCheckOtherServers(dmxScreen, atom)) {
        dmxScreen->shared = 1;
        return 1;
    }
    XChangeProperty(dpy, DefaultRootWindow(dpy), atom, XA_STRING, 8,
                    PropModeReplace, id, strlen((char *)id));
    return 0;
}

void dmxPropertyWindow(DMXScreenInfo *dmxScreen)
{
    Atom                atom;
    const unsigned char *id  = dmxPropertyIdentifier();
    Display             *dpy = dmxScreen->display;
    Window              win  = dmxScreen->window;
    Window              other;
    char                buf[128];

    atom = XInternAtom(dpy, DMX_ATOMNAME, False);
    if ((other = dmxPropertyCheckOtherWindows(dmxScreen, atom)))
        dmxPropertySameServer(dmxScreen, atom, other);

    XmuSnprintf(buf, sizeof(buf), ",%lu", win);
    XChangeProperty(dpy, DefaultRootWindow(dpy), atom, XA_STRING, 8,
                    PropModeAppend, (unsigned char *)buf, strlen(buf));
    XChangeProperty(dpy, win, atom, XA_STRING, 8,
                    PropModeReplace, id, strlen((char *)id));
}
