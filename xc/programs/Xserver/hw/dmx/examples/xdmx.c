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
 *   Rickard E. (Rik) Faith <faith@redhat.com>
 *
 */

#include <stdio.h>
#include <stdlib.h>
#include <X11/Xlib.h>
#include "dmxext.h"

int main(int argc, char **argv)
{
    Display              *display = XOpenDisplay(NULL);
    int                  event_base;
    int                  error_base;
    int                  major_version, minor_version, patch_version;
    int                  count;
    int                  i;
    DMXScreenInformation sinf;
    DMXWindowInformation winf[128];

    if (!display) {
        printf("Cannot open display\n");
        return -1;
    }

    if (!DMXQueryExtension(display, &event_base, &error_base)) {
        printf("DMX extension not present\n");
        return -1;
    }
    printf("DMX extension present: event_base = %d, error_base = %d\n",
           event_base, error_base);

    if (!DMXQueryVersion(display,
                         &major_version, &minor_version, &patch_version)) {
        printf("Could not get extension version\n");
        return -1;
    }
    printf("Extension version: %d.%d patch %d\n",
           major_version, minor_version, patch_version);

    if (!DMXGetScreenCount(display, &count)) {
        printf("Could not get screen count\n");
        return -1;
    }
    printf("Screen count = %d\n", count);

    for (i = 0; i < count; i++) {
        if (!DMXGetScreenInformation(display, i, &sinf)) {
            printf("Count not get screen information for %d\n", i);
            return -1;
        }
        printf("%d: %s %ux%u+%d+%d %d @%dx%d\n",
               i, sinf.displayName,
               sinf.width, sinf.height,
               sinf.xoffset, sinf.yoffset,
               sinf.logicalScreen,
               sinf.xorigin, sinf.yorigin);
    }

    if (!DMXGetWindowInformation(display,
#if 0
                                 0x200001,
#else
                                 DefaultRootWindow(display),
#endif
                                 &count, 128, winf)) {
        printf("Could not get window information\n");
        return -1;
    }
    for (i = 0; i < count; i++) {
        printf("%d: %d %lu pos=%dx%d+%d+%d vis=%dx%d+%d+%d\n",
               i, winf[i].screen, winf[i].window,
               winf[i].pos.width, winf[i].pos.height,
               winf[i].pos.x, winf[i].pos.y,
               winf[i].vis.width, winf[i].vis.height,
               winf[i].vis.x, winf[i].vis.y);
    }
    
    XCloseDisplay(display);
    return 0;
}
