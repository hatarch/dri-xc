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
 *   Rickard E. (Rik) Faith <faith@alephnull.com>
 *
 */

#ifndef _DMXLOCAL_H_
#define _DMXLOCAL_H_

#define DMX_LOCAL_DEFAULT_KEYBOARD "kbd"
#define DMX_LOCAL_DEFAULT_POINTER  "ps2"

typedef pointer (*dmxCreatePrivateProcPtr)(DeviceIntPtr);
typedef void    (*dmxDestroyPrivateProcPtr)(pointer);

typedef void    (*dmxInitProcPtr)(DevicePtr);
typedef int     (*dmxOnProcPtr)(DevicePtr);
typedef void    (*dmxOffProcPtr)(DevicePtr);

typedef void    (*dmxVTPreSwitchProcPtr)(pointer);  /* Turn I/O Off */
typedef void    (*dmxVTPostSwitchProcPtr)(pointer); /* Turn I/O On */
typedef void    (*dmxVTSwitchReturnProcPtr)(pointer);
typedef int     (*dmxVTSwitchProcPtr)(pointer, int vt,
                                      dmxVTSwitchReturnProcPtr, pointer);

typedef void    (*dmxEnqueueProcPtr)(xEvent *);
typedef int     (*dmxCheckSpecialProcPtr)(pointer,
                                          xEvent *, KeySym, unsigned short);
typedef void    (*dmxKBReadProcPtr)(pointer,
                                    dmxEnqueueProcPtr,
                                    dmxCheckSpecialProcPtr,
                                    pointer);
typedef void    (*dmxMReadProcPtr)(pointer, dmxEnqueueProcPtr);

typedef void    (*dmxGetkbmapProcPtr)(DevicePtr, KeySymsPtr, CARD8 *);
typedef void    (*dmxGetmmapProcPtr)(DevicePtr, unsigned char *, int *);
typedef void    (*dmxLedsProcPtr)(DevicePtr, int leds);
typedef void    (*dmxBellProcPtr)(DevicePtr,
                                  int volume, int pitch, int duration);

typedef enum {
    DMX_LOCAL_KEYBOARD,
    DMX_LOCAL_MOUSE,
    DMX_LOCAL_OTHER
} DMXLocalInputType;

typedef struct _DMXLocalInputInfo {
    const char               *name;
    DMXLocalInputType        type;
    dmxCreatePrivateProcPtr  create_private;
    dmxDestroyPrivateProcPtr destroy_private;
    dmxInitProcPtr           init;
    dmxOnProcPtr             on;
    dmxOffProcPtr            off;
    dmxVTPreSwitchProcPtr    vt_pre_switch;
    dmxVTPostSwitchProcPtr   vt_post_switch;
    dmxVTSwitchProcPtr       vt_switch;
    
    dmxMReadProcPtr          mRead;
    dmxGetmmapProcPtr        mGetmap;
    
    dmxKBReadProcPtr         kRead;
    dmxGetkbmapProcPtr       kGetmap;
    dmxLedsProcPtr           leds;
    dmxBellProcPtr           bell;
    
    pointer                  private;
    int                      ledState;
    int                      pitch;
    int                      duration;
} DMXLocalInputInfoRec;

extern void dmxLocalInitInput(DMXInputInfo *dmxInput);

#endif
