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

#ifndef _KBD_LINUX_H_
#define _KBD_LINUX_H_

extern pointer kbdLinuxCreatePrivate(DeviceIntPtr pKeyboard);
extern void    kbdLinuxDestroyPrivate(pointer private);
extern void    kbdLinuxBell(int percent, DeviceIntPtr pKeybaord, pointer ctrl,
                            int unused);
extern void    kbdLinuxLeds(void);
extern Bool    kbdLinuxLegalModifier(unsigned int key, DevicePtr pDev);
extern void    kbdLinuxOpenConsole(DevicePtr pDev);
extern void    kbdLinuxCloseConsole(DevicePtr pDev);
extern void    kbdLinuxInit(DevicePtr pDev);
extern int     kbdLinuxOn(DevicePtr pDev);
extern void    kbdLinuxOff(DevicePtr pDev);
extern void    kbdLinuxGetMapping(DevicePtr pDev,
                                  KeySymsPtr pKeySyms, CARD8 *pModMap);
extern void    kbdLinuxRead(pointer private,
                            void (*enqueue)(xEvent *xE),
                            void (*checkspecial)(xEvent *xE,
                                                 KeySym keySym,
                                                 unsigned short state));
#endif
