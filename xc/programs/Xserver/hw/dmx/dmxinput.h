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
 *
 */

#ifndef DMXINPUT_H
#define DMXINPUT_H

struct _DMXInputInfo;

typedef void (*ProcessInputEventsProc)(struct _DMXInputInfo *);

typedef struct _DMXLocalInputInfo *DMXLocalInputInfoPtr;

typedef enum {
    DMX_NOSIGIO = 0,
    DMX_USESIGIO,
    DMX_ACTIVESIGIO
} dmxSigioState;

#define DMX_XI_UNKNOWN "UNKNOWN"
typedef enum {
    dmxXIUnknown = -1,
    dmxXIKeyboard = 0,
    dmxXIMouse,
    dmxXITablet,
    dmxXITouchscreen,
    dmxXITouchpad,
    dmxXIBarcode,
    dmxXIButtonbox,
    dmxXIKnobBox,
    dmxXIOneKnob,
    dmxXINineKnob,
    dmxXITrackball,
    dmxXIQuadrature,
    dmxXIIdModule,
    dmxXISpaceball,
    dmxXIDataglove,
    dmxXIEyetracker,
    dmxXICursorkeys,
    dmxXIFootmouse
} dmxXIType;

/* Typedef DMXInputInfo in dmx.h */
struct _DMXInputInfo {
    const char              *name; /* Name from command line or config file  */
    int                     index; /* Index into dmxScreens global           */
    Bool                    core;  /* Initialize as device that sends
                                    * core events */

    ProcessInputEventsProc  processInputEvents;

                                /* Local input information */
    dmxSigioState           sigioState;
    int                     sigioFdCount;
    int                     sigioFd[DMX_MAX_SIGIO_FDS];
    Bool                    sigioAdded[DMX_MAX_SIGIO_FDS];
    int                     vt_switch_pending;
    int                     vt_switched;

    int                     numDevs;
    DMXLocalInputInfoPtr    *devs;
};

/* Global variables available to all Xserver/hw/dmx routines. */
extern int                  dmxNumInputs;
extern DMXInputInfo         *dmxInputs;

/* These functions are defined in input/dmxinputinit.c, but are declared
 * here so that hw/dmx does not have to include any files from
 * hw/dmx/input. */
extern void dmxInputInit(DMXInputInfo *dmxInput);
extern void dmxInputFree(DMXInputInfo *dmxInput);
extern void dmxInputLogDevices(void);

#endif /* DMXINPUT_H */
