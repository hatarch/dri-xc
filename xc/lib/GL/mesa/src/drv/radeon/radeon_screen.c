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

#include "radeon_dri.h"

#include "radeon_context.h"
#include "radeon_ioctl.h"
#include "radeon_tris.h"
#include "radeon_vb.h"
#include "radeon_pipeline.h"

#include <sys/mman.h>

#if 1
/* Including xf86PciInfo.h introduces a bunch of errors...
 */
#define PCI_CHIP_RADEON_QD	0x5144
#define PCI_CHIP_RADEON_QE	0x5145
#define PCI_CHIP_RADEON_QF	0x5146
#define PCI_CHIP_RADEON_QG	0x5147
#endif


/* Create the device specific screen private data struct */
radeonScreenPtr radeonCreateScreen(__DRIscreenPrivate *sPriv)
{
    radeonScreenPtr    radeonScreen;
    RADEONDRIPtr       radeonDRIPriv = (RADEONDRIPtr)sPriv->pDevPriv;
    int cpp;

    /* Allocate the private area */
    radeonScreen = (radeonScreenPtr)Xmalloc(sizeof(*radeonScreen));
    if (!radeonScreen) return NULL;

    /* This is first since which regions we map depends on whether or
       not we are using a PCI card */
    radeonScreen->IsPCI          = radeonDRIPriv->IsPCI;

    radeonScreen->mmioRgn.handle = radeonDRIPriv->registerHandle;
    radeonScreen->mmioRgn.size   = radeonDRIPriv->registerSize;
    if (drmMap(sPriv->fd,
	       radeonScreen->mmioRgn.handle,
	       radeonScreen->mmioRgn.size,
	       (drmAddressPtr)&radeonScreen->mmio)) {
	Xfree(radeonScreen);
	return NULL;
    }

    if (!radeonScreen->IsPCI) {
	radeonScreen->ringRgn.handle = radeonDRIPriv->ringHandle;
	radeonScreen->ringRgn.size   = radeonDRIPriv->ringMapSize;
	if (drmMap(sPriv->fd,
		   radeonScreen->ringRgn.handle,
		   radeonScreen->ringRgn.size,
		   (drmAddressPtr)&radeonScreen->ring)) {
	    drmUnmap((drmAddress)radeonScreen->mmio,
		     radeonScreen->mmioRgn.size);
	    Xfree(radeonScreen);
	    return NULL;
	}

	radeonScreen->ringReadRgn.handle = radeonDRIPriv->ringReadPtrHandle;
	radeonScreen->ringReadRgn.size   = radeonDRIPriv->ringReadMapSize;
	if (drmMap(sPriv->fd,
		   radeonScreen->ringReadRgn.handle,
		   radeonScreen->ringReadRgn.size,
		   (drmAddressPtr)&radeonScreen->ringReadPtr)) {
	    drmUnmap((drmAddress)radeonScreen->ring,
		     radeonScreen->ringRgn.size);
	    drmUnmap((drmAddress)radeonScreen->mmio,
		     radeonScreen->mmioRgn.size);
	    Xfree(radeonScreen);
	    return NULL;
	}

	radeonScreen->bufRgn.handle = radeonDRIPriv->bufHandle;
	radeonScreen->bufRgn.size   = radeonDRIPriv->bufMapSize;
	if (drmMap(sPriv->fd,
		   radeonScreen->bufRgn.handle,
		   radeonScreen->bufRgn.size,
		   (drmAddressPtr)&radeonScreen->buf)) {
	    drmUnmap((drmAddress)radeonScreen->ringReadPtr,
		     radeonScreen->ringReadRgn.size);
	    drmUnmap((drmAddress)radeonScreen->ring,
		     radeonScreen->ringRgn.size);
	    drmUnmap((drmAddress)radeonScreen->mmio,
		     radeonScreen->mmioRgn.size);
	    Xfree(radeonScreen);
	    return NULL;
	}
	radeonScreen->bufOffset     = radeonDRIPriv->bufOffset;

	radeonScreen->agpTexRgn.handle = radeonDRIPriv->agpTexHandle;
	radeonScreen->agpTexRgn.size   = radeonDRIPriv->agpTexMapSize;
	if (drmMap(sPriv->fd,
		   radeonScreen->agpTexRgn.handle,
		   radeonScreen->agpTexRgn.size,
		   (drmAddressPtr)&radeonScreen->agpTex)) {
	    drmUnmap((drmAddress)radeonScreen->buf,
		     radeonScreen->bufRgn.size);
	    drmUnmap((drmAddress)radeonScreen->ringReadPtr,
		     radeonScreen->ringReadRgn.size);
	    drmUnmap((drmAddress)radeonScreen->ring,
		     radeonScreen->ringRgn.size);
	    drmUnmap((drmAddress)radeonScreen->mmio,
		     radeonScreen->mmioRgn.size);
	    Xfree(radeonScreen);
	    return NULL;
	}
	radeonScreen->agpTexOffset     = radeonDRIPriv->agpTexOffset;

	if (!(radeonScreen->buffers = drmMapBufs(sPriv->fd))) {
	    drmUnmap((drmAddress)radeonScreen->agpTex,
		     radeonScreen->agpTexRgn.size);
	    drmUnmap((drmAddress)radeonScreen->buf,
		     radeonScreen->bufRgn.size);
	    drmUnmap((drmAddress)radeonScreen->ringReadPtr,
		     radeonScreen->ringReadRgn.size);
	    drmUnmap((drmAddress)radeonScreen->ring,
		     radeonScreen->ringRgn.size);
	    drmUnmap((drmAddress)radeonScreen->mmio,
		     radeonScreen->mmioRgn.size);
	    Xfree(radeonScreen);
	    return NULL;
	}
    }

    /* Allow both AGP and PCI cards to use vertex buffers.  PCI cards use
     * the ring walker method, ie. the vertex buffer data is actually part
     * of the command stream.
     */
    radeonScreen->bufMapSize       = radeonDRIPriv->bufMapSize;

    radeonScreen->deviceID         = radeonDRIPriv->deviceID;

    radeonScreen->depth            = radeonDRIPriv->depth;
    radeonScreen->bpp              = radeonDRIPriv->bpp;
    radeonScreen->pixel_code       = (radeonScreen->bpp != 16 ?
				      radeonScreen->bpp :
				      radeonScreen->depth);

    cpp                            = radeonScreen->bpp / 8;

    radeonScreen->fb               = sPriv->pFB;
    radeonScreen->fbOffset         = sPriv->fbOrigin;
    radeonScreen->fbStride         = sPriv->fbStride;
    radeonScreen->fbSize           = sPriv->fbSize;

    radeonScreen->frontX           = radeonDRIPriv->fbX;
    radeonScreen->frontY           = radeonDRIPriv->fbY;
    radeonScreen->frontOffset      = (radeonDRIPriv->fbY *
				      radeonScreen->fbStride +
				      radeonDRIPriv->fbX * cpp);
    radeonScreen->frontPitch       = radeonScreen->fbStride / cpp;

    radeonScreen->backX            = radeonDRIPriv->backX;
    radeonScreen->backY            = radeonDRIPriv->backY;
    radeonScreen->backOffset       = (radeonDRIPriv->backY *
				      radeonScreen->fbStride +
				      radeonScreen->backX * cpp);
    radeonScreen->backPitch        = radeonScreen->fbStride / cpp;

    radeonScreen->depthX           = radeonDRIPriv->depthX;
    radeonScreen->depthY           = radeonDRIPriv->depthY;
    radeonScreen->depthOffset      = (radeonDRIPriv->depthY *
				      radeonScreen->fbStride +
				      radeonScreen->depthX * cpp);
    radeonScreen->depthPitch       = radeonScreen->fbStride / cpp;

    radeonScreen->texOffset[RADEON_LOCAL_TEX_HEAP] =
	(radeonDRIPriv->textureY * radeonScreen->fbStride +
	 radeonDRIPriv->textureX * (radeonScreen->bpp/8));
    radeonScreen->texSize[RADEON_LOCAL_TEX_HEAP] =
	radeonDRIPriv->textureSize;
    radeonScreen->log2TexGran[RADEON_LOCAL_TEX_HEAP] =
	radeonDRIPriv->log2TexGran;

    if (radeonScreen->IsPCI) {
	radeonScreen->texOffset[RADEON_AGP_TEX_HEAP]   = 0;
	radeonScreen->texSize[RADEON_AGP_TEX_HEAP]     = 0;
	radeonScreen->log2TexGran[RADEON_AGP_TEX_HEAP] = 0;
	radeonScreen->NRTexHeaps                       = RADEON_NR_TEX_HEAPS-1;
    } else {
	radeonScreen->texOffset[RADEON_AGP_TEX_HEAP]   = 0;
	radeonScreen->texSize[RADEON_AGP_TEX_HEAP]     =
	    radeonDRIPriv->agpTexMapSize;
	radeonScreen->log2TexGran[RADEON_AGP_TEX_HEAP] =
	    radeonDRIPriv->log2AGPTexGran;
	radeonScreen->NRTexHeaps                       = RADEON_NR_TEX_HEAPS;
    }

    radeonScreen->AGPMode          = radeonDRIPriv->AGPMode;

    radeonScreen->CPMode           = radeonDRIPriv->CPMode;

    radeonScreen->ringEntries      = radeonDRIPriv->ringSize/sizeof(CARD32);
    if (!radeonScreen->IsPCI) {
	radeonScreen->ringStartPtr = (int *)radeonScreen->ring;
	radeonScreen->ringEndPtr   = (int *)(radeonScreen->ring
					     + radeonDRIPriv->ringSize);
    }

    radeonScreen->driScreen        = sPriv;

    switch ( radeonDRIPriv->deviceID ) {
    case PCI_CHIP_RADEON_QD:
    case PCI_CHIP_RADEON_QE:
    case PCI_CHIP_RADEON_QF:
    case PCI_CHIP_RADEON_QG:
	radeonScreen->chipset = RADEON_CARD_TYPE_RADEON;
	break;
    default:
	radeonScreen->chipset = RADEON_CARD_TYPE_RADEON;
	break;
    }

    radeonDDFastPathInit();
    radeonDDEltPathInit();
    radeonDDTriangleFuncsInit();
    radeonDDSetupInit();

    return radeonScreen;
}

/* Destroy the device specific screen private data struct */
void radeonDestroyScreen(__DRIscreenPrivate *sPriv)
{
    radeonScreenPtr radeonScreen = (radeonScreenPtr)sPriv->private;

    if (!radeonScreen->IsPCI) {
	drmUnmapBufs(radeonScreen->buffers);

	drmUnmap((drmAddress)radeonScreen->agpTex,
		 radeonScreen->agpTexRgn.size);
	drmUnmap((drmAddress)radeonScreen->buf,
		 radeonScreen->bufRgn.size);
	drmUnmap((drmAddress)radeonScreen->ringReadPtr,
		 radeonScreen->ringReadRgn.size);
	drmUnmap((drmAddress)radeonScreen->ring,
		 radeonScreen->ringRgn.size);
    }
    drmUnmap((drmAddress)radeonScreen->mmio,
	     radeonScreen->mmioRgn.size);

    Xfree(radeonScreen);
    sPriv->private = NULL;
}
