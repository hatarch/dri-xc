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

#ifndef _DMXEXT_H_
#define _DMXEXT_H_

typedef struct {
    char         *displayName;
    unsigned int width;
    unsigned int height;
    int          xoffset;
    int          yoffset;
    int          logicalScreen;
    int          xorigin;
    int          yorigin;
} DMXScreenInformation;

typedef struct DMXWindowInformationStruct {
    int          screen;
    Window       window;
    XRectangle   pos, vis;
} DMXWindowInformation;

_XFUNCPROTOBEGIN

extern Bool DMXQueryExtension(Display *dpy,
                              int *event_basep, int *error_basep);
extern Bool DMXQueryVersion(Display *dpy, int *major_version,
                            int *minor_version, int *patch_version);
extern Bool DMXGetScreenCount(Display *dpy, int *screen_count);
extern Bool DMXGetScreenInformation(Display *dpy, int physical_screen,
                                    DMXScreenInformation *inf);

/* Call DMXGetScreenCount and allocate info to that size.  Pass the size
 * in available_count.  This call can generate a large amount of wire
 * traffic and should not be used called with available_count=0 just to
 * determine the screen_count value -- use DMXGetScreenCount instead. */
extern Bool DMXGetWindowInformation(Display *dpy, Window window,
                                    int *screen_count, int available_count,
                                    DMXWindowInformation *inf);

_XFUNCPROTOEND
#endif
