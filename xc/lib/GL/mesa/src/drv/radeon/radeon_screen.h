/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
               VA Linux Systems Inc., Fremont, California.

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
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef _RADEON_SCREEN_H_
#define _RADEON_SCREEN_H_

#ifdef GLX_DIRECT_RENDERING

#include "radeon_sarea.h"

typedef struct {
    drmHandle  handle;			/* Handle to the DRM region */
    drmSize    size;			/* Size of the DRM region */
} radeonRegionRec, *radeonRegionPtr;

typedef struct {
    /* MMIO register data */
    radeonRegionRec     mmioRgn;
    unsigned char      *mmio;

    /* CP ring buffer data */
    radeonRegionRec     ringRgn;
    unsigned char      *ring;

    /* CP ring read pointer data */
    radeonRegionRec     ringReadRgn;

    /* CP vertex/indirect buffer data */
    radeonRegionRec     bufRgn;
    unsigned char      *buf;
    int                 bufOffset;
    int                 bufMapSize;
    drmBufMapPtr        buffers;

    /* CP AGP Texture data */
    radeonRegionRec     agpTexRgn;
    unsigned char      *agpTex;
    int                 agpTexOffset;

    /* Frame buffer data */
    unsigned char      *fb;
    unsigned long       fbOffset;
    int                 fbStride;
    int                 fbSize;

    unsigned int	frontX, frontY;	/* Start of front buffer */
    unsigned int	frontOffset, frontPitch;
    unsigned int	backX, backY;	/* Start of shared back buffer */
    unsigned int	backOffset, backPitch;
    unsigned int	depthX, depthY;	/* Start of shared depth buffer */
    unsigned int	depthOffset, depthPitch;

    int			chipset;
    int                 IsPCI;		/* Current card is a PCI card */
    int                 AGPMode;

    int                 CPMode;		/* CP mode that server/clients use */

    /* CP ring buffer data */
    int                 ringEntries;

    volatile int       *ringReadPtr;	/* Pointer to current read addr */
    int                *ringStartPtr;   /* Pointer to end of ring buffer */
    int                *ringEndPtr;     /* Pointer to end of ring buffer */

    /* DRI screen private data */
    int                 deviceID;	/* PCI device ID */
    int                 depth;		/* Depth of display (8, 15, 16, 24) */
    int                 bpp;		/* Bit depth of disp (8, 16, 24, 32) */
    int                 pixel_code;	/* 8, 15, 16, 24, 32 */

    /* Shared texture data */
    int                 NRTexHeaps;
    int                 texOffset[RADEON_NR_TEX_HEAPS];
    int                 texSize[RADEON_NR_TEX_HEAPS];
    int                 log2TexGran[RADEON_NR_TEX_HEAPS];

    __DRIscreenPrivate *driScreen;
} radeonScreenRec, *radeonScreenPtr;

radeonScreenPtr radeonCreateScreen(__DRIscreenPrivate *sPriv);
void            radeonDestroyScreen(__DRIscreenPrivate *sPriv);

#endif
#endif /* _RADEON_SCREEN_H_ */
