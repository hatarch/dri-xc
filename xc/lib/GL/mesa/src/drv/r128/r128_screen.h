/* $XFree86$ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas. 
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#ifndef _R128_SCREEN_H_
#define _R128_SCREEN_H_

#ifdef GLX_DIRECT_RENDERING

#define R128_TIMEOUT 2000000

typedef struct {
    drmHandle  handle;
    drmSize    size;
} r128RegionRec, *r128RegionPtr;

typedef struct {
    r128RegionRec       mmioRgn;
    unsigned char      *mmio;

    r128RegionRec       agpRgn;
    unsigned char      *agp;

    int                 deviceID;

    int                 width;
    int                 height;
    int                 depth;
    int                 bpp;

    unsigned char      *fb;
    unsigned long       fbOffset;
    int                 fbStride;
    int                 fbSize;

    unsigned long       backOffset;
    unsigned long       depthOffset;
    unsigned long       textureOffset;
    int                 textureSize;

    int                 CCEMode;
    int                 CCEFifoSize;

    unsigned long       ringStart;
    int                 ringSize;
    int                *ringWritePtr;
    int                *ringReadPtr;

    int                 MMIOFifoSlots;
    int                 CCEFifoSlots;

    __DRIscreenPrivate *driScreen;
} r128ScreenRec, *r128ScreenPtr;

#define R128WaitForFifo(pScrn, entries)                                      \
do {                                                                         \
    if (pScrn->MMIOFifoSlots < entries)                                      \
	R128WaitForFifoFunction(pScrn, entries);                             \
    pScrn->MMIOFifoSlots -= entries;                                         \
} while (0)

#define R128CCEWaitForFifo(pScrn, entries)                                   \
do {                                                                         \
    if (pScrn->CCEFifoSlots < entries)                                       \
	R128CCEWaitForFifoFunction(pScrn, entries);                          \
    pScrn->CCEFifoSlots -= entries;                                          \
} while (0)

extern void R128EngineFlush(r128ScreenPtr pScrn);
extern void R128EngineReset(r128ScreenPtr pScrn);

extern void R128WaitForFifoFunction(r128ScreenPtr pScrn, int entries);
extern void R128WaitForIdle(r128ScreenPtr pScrn);

extern void R128CCEWaitForFifoFunction(r128ScreenPtr pScrn, int entries);
extern void R128CCEWaitForIdle(r128ScreenPtr pScrn);

#endif
#endif /* _R128_SCREEN_H_ */
