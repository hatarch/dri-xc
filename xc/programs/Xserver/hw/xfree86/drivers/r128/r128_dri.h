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
 *   Rickard E. Faith <faith@precisioninsight.com>
 *
 */

#ifndef _R128_DRI_
#define _R128_DRI_

#include <xf86drm.h>

/* The CCE will default to the following mode: */
#define R128_CCE_MODE R128_PM4_64PIO_64VCBM_64INDBM

#define R128CCE_USE_RING_BUFFER(m)                                        \
(((m) == R128_PM4_192BM) ||                                               \
 ((m) == R128_PM4_128BM_64INDBM) ||                                       \
 ((m) == R128_PM4_64BM_128INDBM) ||                                       \
 ((m) == R128_PM4_64BM_64VCBM_64INDBM))

typedef struct {
    /* FIXME: There needs to be two register regions.  One to allow
       read-only access to the block of non-FIFO'd GUI registers
       (0x0000-0x0FFC), and one to allow read/write acces to the block
       of FIFO'd GUI registers (0x1000-0x1FFC) */

    /* MMIO register data */
    drmHandle     registerHandle;
    drmSize       registerSize;

    /* AGP data */
    drmHandle     agpHandle;
    drmSize       agpSize;

    /* DRI screen private data */
    int           deviceID;	/* PCI device ID */
    int           width;	/* Width in pixels of display */
    int           height;	/* Height in scanlines of display */
    int           depth;	/* Depth of display (8, 15, 16, 24) */
    int           bpp;		/* Bit depth of display (8, 16, 24, 32) */

    int           fbX;		/* Start of frame buffer */
    int           fbY;
    int           backX;	/* Start of shared back buffer */
    int           backY;
    int           depthX;	/* Start of shared depth buffer */
    int           depthY;
    int           textureX;	/* Start of texture data in frame buffer */
    int           textureY;
    int           textureSize;
    int           log2TexGran;

    int           CCEMode;	/* CCE mode that server/clients use */
    int           CCEFifoSize;	/* Size of the CCE command FIFO */

    /* CCE ring buffer data */
    unsigned long ringStart;
    int           ringSize;
    unsigned long ringReadOffset;

    /* CCE vertex buffer data */
    unsigned long vbStart;
    int           vbSize;

    /* CCE indirect buffer data */
    unsigned long indStart;
    int           indSize;

    /* CCE AGP Texture data */
    unsigned long agpTexStart;
    int           agpTexSize;
    int           log2AGPTexGran;
} R128DRIRec, *R128DRIPtr;

#endif
