/* $XFree86$ */
/*
 * Copyright 2001 Red Hat Inc., Durham, North Carolina.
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

#ifndef _DMXEVENTS_H_
#define _DMXEVENTS_H_
extern void dmxAbsoluteMotion(int x, int y);
extern void dmxAbsoluteMotionConfined(int x, int y);
extern void dmxRelativeMotion(int x, int y);
extern void dmxMotion(DeviceIntPtr pDev, int x, int y, int relative);
extern void dmxExtMotion(DeviceIntPtr pDev, int x, int y, int relative);
extern void dmxGetGlobalPosition(int *x, int *y);

extern void dmxEnqueueRawEvent(xEvent *xE);
extern void dmxEnqueueExtEvent(xEvent *xE);
extern void dmxEnqueueXEvent(DMXInputInfo *dmxInput, XEvent *X);
extern int  dmxCheckSpecialKeys(pointer dmxInput,
                                xEvent *xE,
                                KeySym keySym,
                                unsigned short state);
#endif
