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

#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>
#include <X11/XKBlib.h>

int main(int argc, char **argv)
{
    Display              *display = NULL;
    int                  opcode;
    int                  event_base;
    int                  error_base;
    int                  major_version = 1;
    int                  minor_version = 0;
    XkbDescPtr           xkb;

    if (argc == 2) {
        if (!(display = XOpenDisplay(argv[1]))) {
            printf("Cannot open display %s\n", argv[1]);
            return -1;
        }
    } else {
        printf("Usage: %s display\n", argv[0]);
        return -1;
    }

    if (!display && !(display = XOpenDisplay(NULL))) {
        printf("Cannot open default display\n");
        return -1;
    }

    if (!XkbQueryExtension(display, &opcode, &event_base, &error_base,
                           &major_version, &minor_version)) {
        printf("XKEYBOARD extension not present\n");
        return -1;
    }
    printf("XKEYBOARD extension present: event_base = %d, error_base = %d\n",
           event_base, error_base);

    printf("Version: %d.%d\n", major_version, minor_version);

    if (!(xkb = XkbGetKeyboard(display, XkbAllComponentsMask,XkbUseCoreKbd))) {
        printf("Cannot get keyboard description\n");
        return -1;
    }
    printf("Device id = %d\n", xkb->device_spec);
    printf("Min keycode = 0x%02x\n", xkb->min_key_code);
    printf("Max keycode = 0x%02x\n", xkb->max_key_code);
#define PRINTNAME(x)                                                       \
    printf("names.%s = %s\n",                                              \
           #x, xkb->names->x ? XGetAtomName(display, xkb->names->x) : "")
    PRINTNAME(keycodes);
    PRINTNAME(geometry);
    PRINTNAME(symbols);
    PRINTNAME(types);
    PRINTNAME(compat);

    XCloseDisplay(display);
    return 0;
}
