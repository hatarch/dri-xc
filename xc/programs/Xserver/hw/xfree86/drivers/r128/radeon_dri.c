/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc. and VA Linux Systems, Inc.,
                                         Sunnyvale, California.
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
 *   Rickard E. Faith <faith@valinux.com>
 *
 */


				/* X and server generic header files */
#include "xf86.h"
#include "xf86_ansic.h"
#include "xf86_OSproc.h"
#include "xf86Resources.h"
#include "xf86RAC.h"
#include "xf86cmap.h"
#include "xf86fbman.h"

				/* Backing store, software cursor, and
                                   colormap initialization */
#include "mibstore.h"
#include "mipointer.h"
#include "micmap.h"

				/* CFB support */
#define PSZ 8
#include "cfb.h"
#undef PSZ
#include "cfb16.h"
#include "cfb24.h"
#include "cfb32.h"
#include "cfb24_32.h"

				/* XAA and Cursor Support */
#include "xaa.h"
#include "xf86Cursor.h"

				/* PCI support */
#include "xf86PciInfo.h"
#include "xf86Pci.h"

				/* DDC support */
#include "xf86DDC.h"

				/* DRI support */
#include "GL/glxint.h"
#include "GL/glxtokens.h"
#include "xf86drm.h"
#include "xf86drmRadeon.h"
#include "sarea.h"
#define _XF86DRI_SERVER_
#include "xf86dri.h"
#include "dri.h"
#include "radeon_dri.h"
#include "radeon_sarea.h"
#include "radeon_dripriv.h"

				/* Driver data structures */
#include "ati2.h"
#include "radeon.h"
#include "radeon_reg.h"

#if 0
#define RADEON_WATERMARK_L      16
#define RADEON_WATERMARK_M       8
#define RADEON_WATERMARK_N       8
#define RADEON_WATERMARK_K     128
#endif

#if 0
static int CPFifoSlots = 0;

#define RADEONCCEWaitForFifo(pScrn, entries)                                 \
do {                                                                         \
    if (CCEFifoSlots < entries) RADEONWaitForFifoFunction(pScrn, entries);   \
    CCEFifoSlots -= entries;                                                 \
} while (0)

/* Wait for at least `entries' slots are free.  The actual number of
   slots available is stored in info->CCEFifoSize. */
static void RADEONCCEWaitForFifoFunction(ScrnInfoPtr pScrn, int entries)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    for (;;) {
	for (i = 0; i < RADEON_TIMEOUT; i++) {
	    CCEFifoSlots = INREG(RADEON_PM4_STAT) & RADEON_PM4_FIFOCNT_MASK;
	    if (CCEFifoSlots >= entries) return;
	}
	RADEONEngineReset(pScrn);
	if (info->CCE2D) RADEONCCEStart(pScrn);
    }
}

/* Wait until the CCE is completely idle: the FIFO has drained and the
   CCE is idle. */
void RADEONCCEWaitForIdle(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    if (!info->CCEInUse || info->CCEMode == RADEON_PM4_NONPM4) return;

    if (RADEONCCE_USE_RING_BUFFER(info->CCEMode)) {
	volatile CARD32 *radeonRingReadPtr =
	    (volatile CARD32 *)(info->ringReadPtr);
	RADEONSAREAPrivPtr pSAREAPriv;

	OUTREGP(RADEON_PM4_BUFFER_DL_WPTR,
		RADEON_PM4_BUFFER_DL_DONE, ~RADEON_PM4_BUFFER_DL_DONE);

	pSAREAPriv = (RADEONSAREAPrivPtr)DRIGetSAREAPrivate(pScrn->pScreen);

	for (;;) {
	    for (i = 0; i < RADEON_TIMEOUT; i++) {
		if (*radeonRingReadPtr == pSAREAPriv->ringWrite) {
		    int pm4stat = INREG(RADEON_PM4_STAT);
		    if ((pm4stat & RADEON_PM4_FIFOCNT_MASK)
			>= info->CCEFifoSize
			&& !(pm4stat & (RADEON_PM4_BUSY |
					RADEON_PM4_GUI_ACTIVE))) {
			RADEONEngineFlush(pScrn);
			return;
		    }
		}
	    }
	    RADEONEngineReset(pScrn);
	    if (info->CCE2D) RADEONCCEStart(pScrn);
	}
    } else {
	RADEONCCEWaitForFifoFunction(pScrn, info->CCEFifoSize);

	for (;;) {
	    for (i = 0; i < RADEON_TIMEOUT; i++) {
		if (!(INREG(RADEON_PM4_STAT)
		      & (RADEON_PM4_BUSY | RADEON_PM4_GUI_ACTIVE))) {
		    RADEONEngineFlush(pScrn);
		    return;
		}
	    }
	    RADEONEngineReset(pScrn);
	    if (info->CCE2D) RADEONCCEStart(pScrn);
	}
    }
}
#endif

/* Reset the ring buffer status, if the engine was reset */
void RADEONCPResetRing(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr      info        = RADEONPTR(pScrn);
    unsigned char      *RADEONMMIO = info->MMIO;
    RADEONSAREAPrivPtr pSAREAPriv;
    volatile CARD32    *radeonRingReadPtr;

    if (!info->CPInUse || info->CPMode == RADEON_CSQ_PRIDIS_INDDIS) return;

    radeonRingReadPtr = (volatile CARD32 *)(info->ringReadPtr);
    pSAREAPriv        = (RADEONSAREAPrivPtr)DRIGetSAREAPrivate(pScrn->pScreen);

    OUTREG(RADEON_CP_RB_WPTR, 0);
    OUTREG(RADEON_CP_RB_RPTR, 0);
    pSAREAPriv->ringWrite = 0;
    *radeonRingReadPtr = 0;

    /* Resetting the ring turns off the CP */
    info->CPInUse = FALSE;
}

/* Start the CP, but only if it is not already in use and the requested
   mode is a CP mode.  The mode is stored in info->CPMode. */
void RADEONCPStart(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    if (info->CPInUse || info->CPMode == RADEON_CSQ_PRIDIS_INDDIS) return;

    RADEONWaitForIdle(pScrn);
    OUTREG(RADEON_CP_CSQ_CNTL, info->CPMode);
#if 0
    (void)INREG(RADEON_PM4_BUFFER_ADDR); /* as per the sample code */
#endif
    OUTREG(RADEON_CP_ME_CNTL, RADEON_CP_ME_FREERUN);
    info->CPInUse = TRUE;
}

/* Stop the CP, but only if it is in use and the requested mode is not
   the non-CP mode.  This function also flushes any outstanding
   requests before switching modes.*/
void RADEONCPStop(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    if (!info->CPInUse || info->CPMode == RADEON_CSQ_PRIDIS_INDDIS) return;

    RADEONWaitForIdle(pScrn);
    /* FIXME: Wait for CSQPrimary and CSQIndirect to Idle?? */
    OUTREG(RADEON_CP_ME_CNTL, 0);
    OUTREG(RADEON_CP_CSQ_CNTL, RADEON_CSQ_PRIDIS_INDDIS);
    RADEONEngineReset(pScrn);
    info->CPInUse = FALSE;
}

/* Initialize the visual configs that are supported by the hardware.
   These are combined with the visual configs that the indirect
   rendering core supports, and the intersection is exported to the
   client. */
static Bool RADEONInitVisualConfigs(ScreenPtr pScreen)
{
    ScrnInfoPtr         pScrn              = xf86Screens[pScreen->myNum];
    RADEONInfoPtr       info               = RADEONPTR(pScrn);
    int                 numConfigs         = 0;
    __GLXvisualConfig   *pConfigs          = 0;
    RADEONConfigPrivPtr pRADEONConfigs     = 0;
    RADEONConfigPrivPtr *pRADEONConfigPtrs = 0;
    int                 i, accum, stencil;

    switch (info->CurrentLayout.pixel_code) {
    case 8:  /* 8bpp mode is not support */
    case 15: /* FIXME */
    case 24: /* FIXME */
	return FALSE;

#define RADEON_USE_ACCUM   1
#define RADEON_USE_STENCIL 1

    case 16:
	numConfigs = 1;
	if (RADEON_USE_ACCUM)   numConfigs *= 2;
	if (RADEON_USE_STENCIL) numConfigs *= 2;

	if (!(pConfigs
	      = (__GLXvisualConfig*)xnfcalloc(sizeof(__GLXvisualConfig),
					      numConfigs))) {
	    return FALSE;
	}
	if (!(pRADEONConfigs
	      = (RADEONConfigPrivPtr)xnfcalloc(sizeof(RADEONConfigPrivRec),
					       numConfigs))) {
	    xfree(pConfigs);
	    return FALSE;
	}
	if (!(pRADEONConfigPtrs
	      = (RADEONConfigPrivPtr*)xnfcalloc(sizeof(RADEONConfigPrivPtr),
						numConfigs))) {
	    xfree(pConfigs);
	    xfree(pRADEONConfigs);
	    return FALSE;
	}

	i = 0;
	for (accum = 0; accum <= RADEON_USE_ACCUM; accum++) {
	    for (stencil = 0; stencil <= RADEON_USE_STENCIL; stencil++) {
		pRADEONConfigPtrs[i] = &pRADEONConfigs[i];

		pConfigs[i].vid                = -1;
		pConfigs[i].class              = -1;
		pConfigs[i].rgba               = TRUE;
		pConfigs[i].redSize            = 5;
		pConfigs[i].greenSize          = 6;
		pConfigs[i].blueSize           = 5;
		pConfigs[i].alphaSize          = 0;
		pConfigs[i].redMask            = 0x0000F800;
		pConfigs[i].greenMask          = 0x000007E0;
		pConfigs[i].blueMask           = 0x0000001F;
		pConfigs[i].alphaMask          = 0x00000000;
		if (accum) { /* Simulated in software */
		    pConfigs[i].accumRedSize   = 16;
		    pConfigs[i].accumGreenSize = 16;
		    pConfigs[i].accumBlueSize  = 16;
		    pConfigs[i].accumAlphaSize = 0;
		} else {
		    pConfigs[i].accumRedSize   = 0;
		    pConfigs[i].accumGreenSize = 0;
		    pConfigs[i].accumBlueSize  = 0;
		    pConfigs[i].accumAlphaSize = 0;
		}
		pConfigs[i].doubleBuffer       = TRUE;
		pConfigs[i].stereo             = FALSE;
		pConfigs[i].bufferSize         = 16;
		pConfigs[i].depthSize          = 16;
		if (stencil)
		    pConfigs[i].stencilSize    = 8; /* Simulated in software */
		else
		    pConfigs[i].stencilSize    = 0;
		pConfigs[i].auxBuffers         = 0;
		pConfigs[i].level              = 0;
		pConfigs[i].visualRating       = GLX_NONE_EXT;
		pConfigs[i].transparentPixel   = GLX_NONE;
		pConfigs[i].transparentRed     = 0;
		pConfigs[i].transparentGreen   = 0;
		pConfigs[i].transparentBlue    = 0;
		pConfigs[i].transparentAlpha   = 0;
		pConfigs[i].transparentIndex   = 0;
		i++;
	    }
	}
	break;
    case 32:
	numConfigs = 1;
	if (RADEON_USE_ACCUM)   numConfigs *= 2;
	if (RADEON_USE_STENCIL) numConfigs *= 2;

	if (!(pConfigs
	      = (__GLXvisualConfig*)xnfcalloc(sizeof(__GLXvisualConfig),
					      numConfigs))) {
	    return FALSE;
	}
	if (!(pRADEONConfigs
	      = (RADEONConfigPrivPtr)xnfcalloc(sizeof(RADEONConfigPrivRec),
					       numConfigs))) {
	    xfree(pConfigs);
	    return FALSE;
	}
	if (!(pRADEONConfigPtrs
	      = (RADEONConfigPrivPtr*)xnfcalloc(sizeof(RADEONConfigPrivPtr),
						numConfigs))) {
	    xfree(pConfigs);
	    xfree(pRADEONConfigs);
	    return FALSE;
	}

	i = 0;
	for (accum = 0; accum <= RADEON_USE_ACCUM; accum++) {
	    for (stencil = 0; stencil <= RADEON_USE_STENCIL; stencil++) {
		pRADEONConfigPtrs[i] = &pRADEONConfigs[i];

		pConfigs[i].vid                = -1;
		pConfigs[i].class              = -1;
		pConfigs[i].rgba               = TRUE;
		pConfigs[i].redSize            = 8;
		pConfigs[i].greenSize          = 8;
		pConfigs[i].blueSize           = 8;
		pConfigs[i].alphaSize          = 8;
		pConfigs[i].redMask            = 0x00FF0000;
		pConfigs[i].greenMask          = 0x0000FF00;
		pConfigs[i].blueMask           = 0x000000FF;
		pConfigs[i].alphaMask          = 0xFF000000;
		if (accum) { /* Simulated in software */
		    pConfigs[i].accumRedSize   = 16;
		    pConfigs[i].accumGreenSize = 16;
		    pConfigs[i].accumBlueSize  = 16;
		    pConfigs[i].accumAlphaSize = 16;
		} else {
		    pConfigs[i].accumRedSize   = 0;
		    pConfigs[i].accumGreenSize = 0;
		    pConfigs[i].accumBlueSize  = 0;
		    pConfigs[i].accumAlphaSize = 0;
		}
		pConfigs[i].doubleBuffer       = TRUE;
		pConfigs[i].stereo             = FALSE;
		pConfigs[i].bufferSize         = 24;
		if (stencil) {
		    pConfigs[i].depthSize      = 24;
		    pConfigs[i].stencilSize    = 8;
		} else {
		    pConfigs[i].depthSize      = 32;
		    pConfigs[i].stencilSize    = 0;
		}
		pConfigs[i].auxBuffers         = 0;
		pConfigs[i].level              = 0;
		pConfigs[i].visualRating       = GLX_NONE_EXT;
		pConfigs[i].transparentPixel   = GLX_NONE;
		pConfigs[i].transparentRed     = 0;
		pConfigs[i].transparentGreen   = 0;
		pConfigs[i].transparentBlue    = 0;
		pConfigs[i].transparentAlpha   = 0;
		pConfigs[i].transparentIndex   = 0;
		i++;
	    }
	}
	break;
    }

    info->numVisualConfigs   = numConfigs;
    info->pVisualConfigs     = pConfigs;
    info->pVisualConfigsPriv = pRADEONConfigs;
    GlxSetVisualConfigs(numConfigs, pConfigs, (void**)pRADEONConfigPtrs);
    return TRUE;
}

/* Create the Radeon-specific context information */
static Bool RADEONCreateContext(ScreenPtr pScreen, VisualPtr visual,
				drmContext hwContext, void *pVisualConfigPriv,
				DRIContextType contextStore)
{
    /* Nothing yet */
    return TRUE;
}

/* Destroy the Radeon-specific context information */
static void RADEONDestroyContext(ScreenPtr pScreen, drmContext hwContext,
				 DRIContextType contextStore)
{
    /* Nothing yet */
}

/* Called when the X server is woken up to allow the last client's
   context to be saved and the X server's context to be loaded.  This is
   not necessary for the Radeon since the client detects when it's
   context is not currently loaded and then load's it itself.  Since the
   registers to start and stop the CCE are privileged, only the X server
   can start/stop the engine. */
static void RADEONEnterServer(ScreenPtr pScreen)
{
    ScrnInfoPtr   pScrn = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info  = RADEONPTR(pScrn);

    if (info->accel) info->accel->NeedToSync = TRUE;

#if 1
    if (!info->CP2D) RADEONCPStop(pScrn);
#else
    if (info->CP2D) RADEONCPWaitForIdle(pScrn);
    else            RADEONCPStop(pScrn);
#endif
}

/* Called when the X server goes to sleep to allow the X server's
   context to be saved and the last client's context to be loaded.  This
   is not necessary for the Radeon since the client detects when it's
   context is not currently loaded and then load's it itself.  Since the
   registers to start and stop the CCE are privileged, only the X server
   can start/stop the engine. */
static void RADEONLeaveServer(ScreenPtr pScreen)
{
    ScrnInfoPtr   pScrn = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info  = RADEONPTR(pScrn);

#if 1
    if (!info->CP2D) RADEONCPStart(pScrn);
#else
    if (info->CP2D) RADEONCPWaitForIdle(pScrn);
    else            RADEONCPStart(pScrn);
#endif
}

/* Contexts can be swapped by the X server if necessary.  This callback
   is currently only used to perform any functions necessary when
   entering or leaving the X server, and in the future might not be
   necessary. */
static void RADEONDRISwapContext(ScreenPtr pScreen, DRISyncType syncType,
				 DRIContextType oldContextType,
				 void *oldContext,
				 DRIContextType newContextType,
				 void *newContext)
{
    if ((syncType==DRI_3D_SYNC) && (oldContextType==DRI_2D_CONTEXT) &&
	(newContextType==DRI_2D_CONTEXT)) { /* Entering from Wakeup */
	RADEONEnterServer(pScreen);
    }
    if ((syncType==DRI_2D_SYNC) && (oldContextType==DRI_NO_CONTEXT) &&
	(newContextType==DRI_2D_CONTEXT)) { /* Exiting from Block Handler */
	RADEONLeaveServer(pScreen);
    }
}

/* Initialize the state of the back and depth buffers. */
static void RADEONDRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index)
{
#if 0
    /* FIXME: This routine needs to have acceleration turned on */
    ScreenPtr     pScreen = pWin->drawable.pScreen;
    ScrnInfoPtr   pScrn   = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info    = RADEONPTR(pScrn);
    BoxPtr        pbox;
    int           nbox;
    int           depth;

    /* FIXME: Use accel when CP 2D code is written */
    if (info->CP2D) return;

    /* FIXME: This should be based on the __GLXvisualConfig info */
    switch (pScrn->bitsPerPixel) {
    case  8: depth = 0x000000ff; break;
    case 16: depth = 0x0000ffff; break;
    case 24: depth = 0x00ffffff; break;
    case 32: depth = 0xffffffff; break;
    default: depth = 0x00000000; break;
    }

    /* FIXME: Copy XAAPaintWindow() and use REGION_TRANSLATE() */
    /* FIXME: Only initialize the back and depth buffers for contexts
       that request them */

    pbox = REGION_RECTS(prgn);
    nbox = REGION_NUM_RECTS(prgn);

    (*info->accel->SetupForSolidFill)(pScrn, 0, GXcopy, -1);
    for (; nbox; nbox--, pbox++) {
	(*info->accel->SubsequentSolidFillRect)(pScrn,
						pbox->x1 + info->fbX,
						pbox->y1 + info->fbY,
						pbox->x2 - pbox->x1,
						pbox->y2 - pbox->y1);
	(*info->accel->SubsequentSolidFillRect)(pScrn,
						pbox->x1 + info->backX,
						pbox->y1 + info->backY,
						pbox->x2 - pbox->x1,
						pbox->y2 - pbox->y1);
    }

    (*info->accel->SetupForSolidFill)(pScrn, depth, GXcopy, -1);
    for (; nbox; nbox--, pbox++)
	(*info->accel->SubsequentSolidFillRect)(pScrn,
						pbox->x1 + info->depthX,
						pbox->y1 + info->depthY,
						pbox->x2 - pbox->x1,
						pbox->y2 - pbox->y1);

    info->accel->NeedToSync = TRUE;
#endif
}

/* Copy the back and depth buffers when the X server moves a window. */
static void RADEONDRIMoveBuffers(WindowPtr pWin, DDXPointRec ptOldOrg,
				 RegionPtr prgnSrc, CARD32 index)
{
#if 0
    ScreenPtr     pScreen = pWin->drawable.pScreen;
    ScrnInfoPtr   pScrn   = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info    = RADEONPTR(pScrn);

    /* FIXME: This routine needs to have acceleration turned on */
    /* FIXME: Copy XAACopyWindow() and use REGION_TRANSLATE() */
    /* FIXME: Only initialize the back and depth buffers for contexts
       that request them */

    /* FIXME: Use accel when CP 2D code is written */
    if (info->CP2D) return;
#endif
}

/* Initialize the AGP state.  Request memory for use in AGP space, and
   initialize the Radeon registers to point to that memory. */
static Bool RADEONDRIAgpInit(RADEONInfoPtr info, ScreenPtr pScreen)
{
    unsigned char *RADEONMMIO = info->MMIO;
    unsigned long mode;
    unsigned int  vendor, device;
    int           ret;
    unsigned long cntl;
    int           s, l;
    int           flags;

    if (drmAgpAcquire(info->drmFD) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] AGP not available\n");
	return FALSE;
    }

				/* Modify the mode if the default mode is
                                   not appropriate for this particular
                                   combination of graphics card and AGP
                                   chipset. */

    mode   = drmAgpGetMode(info->drmFD);	/* Default mode */
    vendor = drmAgpVendorId(info->drmFD);
    device = drmAgpDeviceId(info->drmFD);

    mode &= ~RADEON_AGP_MODE_MASK;
    switch (info->agpMode) {
    case 2:          mode |= RADEON_AGP_2X_MODE;
    case 1: default: mode |= RADEON_AGP_1X_MODE;
    }

    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Mode 0x%08lx [AGP 0x%04x/0x%04x; Card 0x%04x/0x%04x]\n",
	       mode, vendor, device,
	       info->PciInfo->vendor,
	       info->PciInfo->chipType);

    if (drmAgpEnable(info->drmFD, mode) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] AGP not enabled\n");
	drmAgpRelease(info->drmFD);
	return FALSE;
    }

    info->agpOffset = 0;

    if ((ret = drmAgpAlloc(info->drmFD, info->agpSize*1024*1024, 0, NULL,
			   &info->agpMemHandle)) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] Out of memory (%d)\n", ret);
	drmAgpRelease(info->drmFD);
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] %d kB allocated with handle 0x%08x\n",
	       info->agpSize*1024, info->agpMemHandle);

    if (drmAgpBind(info->drmFD,
		   info->agpMemHandle, info->agpOffset) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] Could not bind\n");
	drmAgpFree(info->drmFD, info->agpMemHandle);
	drmAgpRelease(info->drmFD);
	return FALSE;
    }

				/* Initialize the CP ring buffer data */
    info->ringStart       = info->agpOffset;
    info->ringMapSize     = info->ringSize*1024*1024 + 4096;
    info->ringSizeLog2QW  = RADEONMinBits(info->ringSize*1024*1024/8)-1;

    info->ringReadOffset  = info->ringStart + info->ringMapSize;
    info->ringReadMapSize = 4096;

				/* Reserve space for the vertex buffer */
    info->vbStart         = (info->ringReadOffset +
			     info->ringReadMapSize);
    info->vbMapSize       = info->vbSize*1024*1024;

				/* Reserve space for the indirect buffer */
    info->indStart        = info->vbStart + info->vbMapSize;
    info->indMapSize      = info->indSize*1024*1024;

				/* Reserve the rest for AGP textures */
    info->agpTexStart     = info->indStart + info->indMapSize;
    s = (info->agpSize*1024*1024 - info->agpTexStart);
    l = RADEONMinBits((s-1) / RADEON_NR_TEX_REGIONS);
    if (l < RADEON_LOG_TEX_GRANULARITY) l = RADEON_LOG_TEX_GRANULARITY;
    info->agpTexMapSize   = (s >> l) << l;
    info->log2AGPTexGran  = l;

    if (info->CPSecure) flags = DRM_READ_ONLY;
    else                flags = 0;

    if (drmAddMap(info->drmFD, info->ringStart, info->ringMapSize,
		  DRM_AGP, flags, &info->ringHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add ring mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] ring handle = 0x%08lx\n", info->ringHandle);

    if (drmMap(info->drmFD, info->ringHandle, info->ringMapSize,
	       (drmAddressPtr)&info->ring) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] Could not map ring\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Ring mapped at 0x%08lx\n",
	       (unsigned long)info->ring);

    if (drmAddMap(info->drmFD,
		  info->ringReadOffset, info->ringReadMapSize,
		  DRM_AGP, flags, &info->ringReadPtrHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add ring read ptr mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] ring read ptr handle = 0x%08lx\n",
	       info->ringReadPtrHandle);

    if (drmMap(info->drmFD,
	       info->ringReadPtrHandle, info->ringReadMapSize,
	       (drmAddressPtr)&info->ringReadPtr) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not map ring read ptr\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Ring read ptr mapped at 0x%08lx\n",
	       (unsigned long)info->ringReadPtr);

    if (drmAddMap(info->drmFD, info->vbStart, info->vbMapSize,
		  DRM_AGP, 0, &info->vbHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add vertex buffers mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] vertex buffers handle = 0x%08lx\n", info->vbHandle);

    if (drmMap(info->drmFD, info->vbHandle, info->vbMapSize,
	       (drmAddressPtr)&info->vb) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not map vertex buffers\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Vertex buffers mapped at 0x%08lx\n",
	       (unsigned long)info->vb);

    if (drmAddMap(info->drmFD, info->indStart, info->indMapSize,
		  DRM_AGP, flags, &info->indHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add indirect buffers mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] indirect buffers handle = 0x%08lx\n", info->indHandle);

    if (drmMap(info->drmFD, info->indHandle, info->indMapSize,
	       (drmAddressPtr)&info->ind) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not map indirect buffers\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Indirect buffers mapped at 0x%08lx\n",
	       (unsigned long)info->ind);

    if (drmAddMap(info->drmFD, info->agpTexStart, info->agpTexMapSize,
		  DRM_AGP, 0, &info->agpTexHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add AGP texture map mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] AGP texture map handle = 0x%08lx\n",
	       info->agpTexHandle);

    if (drmMap(info->drmFD, info->agpTexHandle, info->agpTexMapSize,
	       (drmAddressPtr)&info->agpTex) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not map AGP texture map\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] AGP Texture map mapped at 0x%08lx\n",
	       (unsigned long)info->agpTex);

				/* Initialize Radeon's AGP registers */
    cntl  = INREG(RADEON_AGP_CNTL);
    cntl &= ~RADEON_AGP_APER_SIZE_MASK;
    switch (info->agpSize) {
    case 256: cntl |= RADEON_AGP_APER_SIZE_256MB; break;
    case 128: cntl |= RADEON_AGP_APER_SIZE_128MB; break;
    case  64: cntl |= RADEON_AGP_APER_SIZE_64MB;  break;
    case  32: cntl |= RADEON_AGP_APER_SIZE_32MB;  break;
    case  16: cntl |= RADEON_AGP_APER_SIZE_16MB;  break;
    case   8: cntl |= RADEON_AGP_APER_SIZE_8MB;   break;
    case   4: cntl |= RADEON_AGP_APER_SIZE_4MB;   break;
    default:
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Illegal aperture size %d kB\n",
		   info->agpSize*1024);
	return FALSE;
    }
    /* Ring buffer is at AGP offset 0 */
    OUTREG(RADEON_AGP_BASE, info->ringHandle);
    OUTREG(RADEON_AGP_CNTL, cntl);

    return TRUE;
}

/* Fake the vertex buffers for PCI cards. */
static Bool RADEONDRIPciInit(RADEONInfoPtr info, ScreenPtr pScreen)
{
    info->vbStart   = 0;
    info->vbMapSize = info->vbSize*1024*1024;

    return TRUE;
}

/* Add a map for the MMIO registers that will be accessed by any
   DRI-based clients. */
static Bool RADEONDRIMapInit(RADEONInfoPtr info, ScreenPtr pScreen)
{
    int flags;

    if (info->CPSecure) flags = DRM_READ_ONLY;
    else                flags = 0;

				/* Map registers */
    info->registerSize = RADEON_MMIOSIZE;
    if (drmAddMap(info->drmFD, info->MMIOAddr, info->registerSize,
		  DRM_REGISTERS, flags, &info->registerHandle) < 0) {
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[drm] register handle = 0x%08lx\n", info->registerHandle);

    return TRUE;
}

/* Initialize the ring buffer state for use in the X server and any
   DRI-based clients. */
static void RADEONDRICPInitRingBuffer(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
#if 0
    unsigned long addr;
#endif

    /* FIXME: When we use the CP for the X server, we should move this
       function (and the support functions above) to radeon_accel.c */

    /* FIXME: "VM Space" means from the start of the frame buffer???? */
				/* The manual (p. 2) says this address is
                                   in "VM space".  This means it's an
                                   offset from the start of AGP space. */
#if 1
    OUTREG(RADEON_CP_RB_BASE, info->ringStart | 0x04000000);
#else
    OUTREG(RADEON_CP_RB_BASE, info->ringStart | 0x02000000);
#endif

    /* FIXME: Initialize the indirect buffer base */
    /* OUTREG(RADEON_CP_IB_BASE, info->indStart | 0x04000000); */

				/* Set the write pointer delay */
    OUTREG(RADEON_CP_RB_WPTR_DELAY, 0);

				/* RB_RPTR_ADDR is a physical address.
                                   FIXME: This should be in the SAREA. */
    *(volatile long unsigned *)(info->ringReadPtr) = 0;
    OUTREG(RADEON_CP_RB_RPTR_ADDR, (info->ringReadPtrHandle));

				/* Initialize the ring buffer's read and
                                   write pointers */
    OUTREG(RADEON_CP_RB_WPTR, 0);
    OUTREG(RADEON_CP_RB_RPTR, 0);

				/* Set ring buffer size */
    /* FIXME: What should RB_BLKSZ, BUF_SWAP, MAX_FETCH be set to? */
    OUTREG(RADEON_CP_RB_CNTL, info->ringSizeLog2QW);

#if 0
				/* Set watermark control */
    OUTREG(RADEON_PM4_BUFFER_WM_CNTL,
	   ((RADEON_WATERMARK_L/4) << RADEON_WMA_SHIFT)
	   | ((RADEON_WATERMARK_M/4) << RADEON_WMB_SHIFT)
	   | ((RADEON_WATERMARK_N/4) << RADEON_WMC_SHIFT)
	   | ((RADEON_WATERMARK_K/64) << RADEON_WB_WM_SHIFT));
#endif

#if 0
    addr = INREG(RADEON_PM4_BUFFER_ADDR);/* Force read.  Why?  Because it's
                                           in the examples... */
#endif

#if 0
    RADEONCPWaitForIdle(pScrn);
#endif

				/* Turn off PCI GART */
    OUTREGP(RADEON_AIC_CNTL, 0, ~RADEON_PCIGART_TRANSLATE_EN);

				/* Turn on bus mastering */
    info->BusCntl &= ~RADEON_BUS_MASTER_DIS;
    OUTREGP(RADEON_BUS_CNTL, 0, ~RADEON_BUS_MASTER_DIS);
}

/* Initialize the kernel data structures. */
static int RADEONDRIKernelInit(RADEONInfoPtr info, ScreenPtr pScreen)
{
#if 0
    drmRadeonInit drmInfo;

    drmInfo.sarea_priv_offset   = sizeof(XF86DRISAREARec);
    drmInfo.is_pci              = info->IsPCI;
    drmInfo.cp_mode             = info->CPMode;
    drmInfo.cp_fifo_size        = info->CPFifoSize;
    drmInfo.cp_secure           = info->CPSecure;
    drmInfo.ring_size           = info->ringSize*1024*1024;
    drmInfo.usec_timeout        = info->CPusecTimeout;

    drmInfo.fb_offset           = info->LinearAddr;
    drmInfo.agp_ring_offset     = info->ringHandle;
    drmInfo.agp_read_ptr_offset = info->ringReadPtrHandle;
    drmInfo.agp_vertbufs_offset = info->vbHandle;
    drmInfo.agp_indbufs_offset  = info->indHandle;
    drmInfo.agp_textures_offset = info->agpTexHandle;
    drmInfo.mmio_offset         = info->registerHandle;

    if (drmRadeonInitCP(info->drmFD, &drmInfo) < 0) return FALSE;
#endif

    return TRUE;
}

/* Add a map for the vertex buffers that will be accessed by any
   DRI-based clients. */
static Bool RADEONDRIBufInit(RADEONInfoPtr info, ScreenPtr pScreen)
{
				/* Initialize vertex buffers */
    if ((info->vbNumBufs = drmAddBufs(info->drmFD,
				      info->vbMapSize/info->vbBufSize,
				      info->vbBufSize,
				      DRM_AGP_BUFFER,
				      info->vbStart)) <= 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[drm] Could not create vertex buffers list\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[drm] Added %d %d byte vertex buffers\n",
	       info->vbNumBufs, info->vbBufSize);

    if (drmMarkBufs(info->drmFD, 0.133333, 0.266666)) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[drm] Failed to mark vertex buffers list\n");
	return FALSE;
    }

    if (!(info->vbBufs = drmMapBufs(info->drmFD))) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[drm] Failed to map vertex buffers list\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[drm] Mapped %d vertex buffers\n",
	       info->vbBufs->count);

    return TRUE;
}

/* Load the microcode for the CP */
static void RADEONDRILoadMicrocode(ScrnInfoPtr pScrn)
{
    unsigned char *RADEONMMIO       = RADEONPTR(pScrn)->MMIO;
    int           i;
    unsigned long RADEONMicrocode[][2] = {
	/* CP microcode (from ATI) */
	{ 0x21007000, 0000000000 },          
	{ 0x20007000, 0000000000 },          
	{ 0x000000b4, 0x00000004 },          
	{ 0x000000b8, 0x00000004 },          
	{ 0x6f5b4d4c, 0000000000 },         
	{ 0x4c4c427f, 0000000000 },          
	{ 0x5b568a92, 0000000000 },          
	{ 0x4ca09c6d, 0000000000 },          
	{ 0xad4c4c4c, 0000000000 },          
	{ 0x4ce1af3d, 0000000000 },          
	{ 0xd8afafaf, 0000000000 },          
	{ 0xd64c4cdc, 0000000000 },          
	{ 0x4cd10d10, 0000000000 },          
	{ 0x000f0000, 0x00000016 },          
	{ 0x362f242d, 0000000000 },          
	{ 0x00000012, 0x00000004 },          
	{ 0x000f0000, 0x00000016 },          
	{ 0x362f282d, 0000000000 },          
	{ 0x000380e7, 0x00000002 },          
	{ 0x04002c97, 0x00000002 },          
	{ 0x000f0001, 0x00000016 },          
	{ 0x333a3730, 0000000000 },          
	{ 0x000077ef, 0x00000002 },          
	{ 0x00061000, 0x00000002 },          
	{ 0x00000021, 0x0000001a },          
	{ 0x00004000, 0x0000001e },          
	{ 0x00061000, 0x00000002 },          
	{ 0x00000021, 0x0000001a },          
	{ 0x00004000, 0x0000001e },          
	{ 0x00061000, 0x00000002 },          
	{ 0x00000021, 0x0000001a },          
	{ 0x00004000, 0x0000001e },          
	{ 0x00000017, 0x00000004 },          
	{ 0x0003802b, 0x00000002 },          
	{ 0x040067e0, 0x00000002 },          
	{ 0x00000017, 0x00000004 },          
	{ 0x000077e0, 0x00000002 },          
	{ 0x00065000, 0x00000002 },          
	{ 0x000037e1, 0x00000002 },          
	{ 0x040067e1, 0x00000006 },          
	{ 0x000077e0, 0x00000002 },          
	{ 0x000077e1, 0x00000002 },          
	{ 0x000077e1, 0x00000006 },          
	{ 0xffffffff, 0000000000 },          
	{ 0x10000000, 0000000000 },          
	{ 0x0003802b, 0x00000002 },          
	{ 0x040067e0, 0x00000006 },          
	{ 0x00007675, 0x00000002 },          
	{ 0x00007676, 0x00000002 },          
	{ 0x00007677, 0x00000002 },          
	{ 0x00007678, 0x00000006 },          
	{ 0x0003802c, 0x00000002 },          
	{ 0x04002676, 0x00000002 },          
	{ 0x00007677, 0x00000002 },          
	{ 0x00007678, 0x00000006 },          
	{ 0x0000002f, 0x00000018 },          
	{ 0x0000002f, 0x00000018 },          
	{ 0000000000, 0x00000006 },          
	{ 0x00000030, 0x00000018 },          
	{ 0x00000030, 0x00000018 },          
	{ 0000000000, 0x00000006 },          
	{ 0x01605000, 0x00000002 },          
	{ 0x00065000, 0x00000002 },          
	{ 0x00098000, 0x00000002 },          
	{ 0x00061000, 0x00000002 },          
	{ 0x64c0603e, 0x00000004 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x00080000, 0x00000016 },          
	{ 0000000000, 0000000000 },          
	{ 0x0400251d, 0x00000002 },          
	{ 0x00007580, 0x00000002 },          
	{ 0x00067581, 0x00000002 },          
	{ 0x04002580, 0x00000002 },          
	{ 0x00067581, 0x00000002 },          
	{ 0x00000049, 0x00000004 },          
	{ 0x00005000, 0000000000 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x00061000, 0x00000002 },          
	{ 0x0000750e, 0x00000002 },          
	{ 0x00019000, 0x00000002 },          
	{ 0x00011055, 0x00000014 },          
	{ 0x00000055, 0x00000012 },          
	{ 0x0400250f, 0x00000002 },          
	{ 0x0000504f, 0x00000004 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x00007565, 0x00000002 },          
	{ 0x00007566, 0x00000002 },          
	{ 0x00000058, 0x00000004 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x01e655b4, 0x00000002 },          
	{ 0x4401b0e4, 0x00000002 },          
	{ 0x01c110e4, 0x00000002 },          
	{ 0x26667066, 0x00000018 },          
	{ 0x040c2565, 0x00000002 },          
	{ 0x00000066, 0x00000018 },          
	{ 0x04002564, 0x00000002 },          
	{ 0x00007566, 0x00000002 },          
	{ 0x0000005d, 0x00000004 },          
	{ 0x00401069, 0x00000008 },          
	{ 0x00101000, 0x00000002 },          
	{ 0x000d80ff, 0x00000002 },          
	{ 0x0080006c, 0x00000008 },          
	{ 0x000f9000, 0x00000002 },          
	{ 0x000e00ff, 0x00000002 },          
	{ 0000000000, 0x00000006 },          
	{ 0x0000008f, 0x00000018 },          
	{ 0x0000005b, 0x00000004 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x00007576, 0x00000002 },          
	{ 0x00065000, 0x00000002 },          
	{ 0x00009000, 0x00000002 },          
	{ 0x00041000, 0x00000002 },          
	{ 0x0c00350e, 0x00000002 },          
	{ 0x00049000, 0x00000002 },          
	{ 0x00051000, 0x00000002 },          
	{ 0x01e785f8, 0x00000002 },          
	{ 0x00200000, 0x00000002 },          
	{ 0x0060007e, 0x0000000c },          
	{ 0x00007563, 0x00000002 },          
	{ 0x006075f0, 0x00000021 },          
	{ 0x20007073, 0x00000004 },          
	{ 0x00005073, 0x00000004 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x00007576, 0x00000002 },          
	{ 0x00007577, 0x00000002 },          
	{ 0x0000750e, 0x00000002 },          
	{ 0x0000750f, 0x00000002 },          
	{ 0x00a05000, 0x00000002 },          
	{ 0x00600083, 0x0000000c },          
	{ 0x006075f0, 0x00000021 },          
	{ 0x000075f8, 0x00000002 },          
	{ 0x00000083, 0x00000004 },          
	{ 0x000a750e, 0x00000002 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x0020750f, 0x00000002 },          
	{ 0x00600086, 0x00000004 },          
	{ 0x00007570, 0x00000002 },          
	{ 0x00007571, 0x00000002 },          
	{ 0x00007572, 0x00000006 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x00005000, 0x00000002 },          
	{ 0x00a05000, 0x00000002 },          
	{ 0x00007568, 0x00000002 },          
	{ 0x00061000, 0x00000002 },          
	{ 0x00000095, 0x0000000c },          
	{ 0x00058000, 0x00000002 },          
	{ 0x0c607562, 0x00000002 },          
	{ 0x00000097, 0x00000004 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x00600096, 0x00000004 },          
	{ 0x400070e5, 0000000000 },          
	{ 0x000380e6, 0x00000002 },          
	{ 0x040025c5, 0x00000002 },          
	{ 0x000380e5, 0x00000002 },          
	{ 0x000000a8, 0x0000001c },          
	{ 0x000650aa, 0x00000018 },          
	{ 0x040025bb, 0x00000002 },          
	{ 0x000610ab, 0x00000018 },          
	{ 0x040075bc, 0000000000 },          
	{ 0x000075bb, 0x00000002 },          
	{ 0x000075bc, 0000000000 },          
	{ 0x00090000, 0x00000006 },          
	{ 0x00090000, 0x00000002 },          
	{ 0x000d8002, 0x00000006 },          
	{ 0x00007832, 0x00000002 },          
	{ 0x00005000, 0x00000002 },          
	{ 0x000380e7, 0x00000002 },          
	{ 0x04002c97, 0x00000002 },          
	{ 0x00007820, 0x00000002 },          
	{ 0x00007821, 0x00000002 },          
	{ 0x00007800, 0000000000 },          
	{ 0x01200000, 0x00000002 },          
	{ 0x20077000, 0x00000002 },          
	{ 0x01200000, 0x00000002 },          
	{ 0x20007000, 0x00000002 },          
	{ 0x00061000, 0x00000002 },          
	{ 0x0120751b, 0x00000002 },          
	{ 0x8040750a, 0x00000002 },          
	{ 0x8040750b, 0x00000002 },          
	{ 0x00110000, 0x00000002 },          
	{ 0x000380e5, 0x00000002 },          
	{ 0x000000c6, 0x0000001c },          
	{ 0x000610ab, 0x00000018 },          
	{ 0x844075bd, 0x00000002 },          
	{ 0x000610aa, 0x00000018 },          
	{ 0x840075bb, 0x00000002 },          
	{ 0x000610ab, 0x00000018 },          
	{ 0x844075bc, 0x00000002 },          
	{ 0x000000c9, 0x00000004 },          
	{ 0x804075bd, 0x00000002 },          
	{ 0x800075bb, 0x00000002 },          
	{ 0x804075bc, 0x00000002 },          
	{ 0x00108000, 0x00000002 },          
	{ 0x01400000, 0x00000002 },          
	{ 0x006000cd, 0x0000000c },          
	{ 0x20c07000, 0x00000020 },          
	{ 0x000000cf, 0x00000012 },          
	{ 0x00800000, 0x00000006 },          
	{ 0x0080751d, 0x00000006 },          
	{ 0000000000, 0000000000 },          
	{ 0x0000775c, 0x00000002 },          
	{ 0x00a05000, 0x00000002 },          
	{ 0x00661000, 0x00000002 },          
	{ 0x0460275d, 0x00000020 },          
	{ 0x00004000, 0000000000 },          
	{ 0x01e00830, 0x00000002 },          
	{ 0x21007000, 0000000000 },          
	{ 0x6464614d, 0000000000 },          
	{ 0x69687420, 0000000000 },          
	{ 0x00000073, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0x00005000, 0x00000002 },          
	{ 0x000380d0, 0x00000002 },          
	{ 0x040025e0, 0x00000002 },          
	{ 0x000075e1, 0000000000 },          
	{ 0x00000001, 0000000000 },          
	{ 0x000380e0, 0x00000002 },          
	{ 0x04002394, 0x00000002 },          
	{ 0x00005000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0x00000008, 0000000000 },          
	{ 0x00000004, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },         
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },         
	{ 0000000000, 0000000000 },         
	{ 0000000000, 0000000000 },         
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },         
	{ 0000000000, 0000000000 },          
	{ 0000000000, 0000000000 },          
    };

    RADEONWaitForIdle(pScrn);

    OUTREG(RADEON_CP_ME_RAM_ADDR, 0);
    for (i = 0; i < 256; i += 1) {
        OUTREG(RADEON_CP_ME_RAM_DATAH, RADEONMicrocode[i][1]);
        OUTREG(RADEON_CP_ME_RAM_DATAL, RADEONMicrocode[i][0]);
    }
}

/* Initialize the CP state, and start the CP (if used by the X server) */
static void RADEONDRICPInit(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

#if 0
				/* CPMode is initialized in radeon_driver.c */
    switch (info->CPMode) {
    case RADEON_PM4_NONPM4:                 info->CCEFifoSize = 0;   break;
    case RADEON_PM4_192PIO:                 info->CCEFifoSize = 192; break;
    case RADEON_PM4_192BM:                  info->CCEFifoSize = 192; break;
    case RADEON_PM4_128PIO_64INDBM:         info->CCEFifoSize = 128; break;
    case RADEON_PM4_128BM_64INDBM:          info->CCEFifoSize = 128; break;
    case RADEON_PM4_64PIO_128INDBM:         info->CCEFifoSize = 64;  break;
    case RADEON_PM4_64BM_128INDBM:          info->CCEFifoSize = 64;  break;
    case RADEON_PM4_64PIO_64VCBM_64INDBM:   info->CCEFifoSize = 64;  break;
    case RADEON_PM4_64BM_64VCBM_64INDBM:    info->CCEFifoSize = 64;  break;
    case RADEON_PM4_64PIO_64VCPIO_64INDPIO: info->CCEFifoSize = 64;  break;
    }
#endif

    if (info->CP2D) {
				/* Make sure the CP is on for the X server */
	RADEONCPStart(pScrn);
    } else {
				/* Make sure the CP is off for the X server */
	OUTREG(RADEON_CP_ME_CNTL, 0);
	OUTREG(RADEON_CP_CSQ_CNTL, RADEON_CSQ_PRIDIS_INDDIS);
    }
}

/* Initialize the screen-specific data structures for the DRI and the
   Radeon.  This is the main entry point to the device-specific
   initialization code.  It calls device-independent DRI functions to
   create the DRI data structures and initialize the DRI state. */
Bool RADEONDRIScreenInit(ScreenPtr pScreen)
{
    ScrnInfoPtr   pScrn   = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info    = RADEONPTR(pScrn);
    DRIInfoPtr    pDRIInfo;
    RADEONDRIPtr  pRADEONDRI;
    int           major, minor, patch;
    drmVersionPtr version;
    
    /* Check that the GLX, DRI, and DRM modules have been loaded by testing
     * for known symbols in each module. */
    if (!xf86LoaderCheckSymbol("GlxSetVisualConfigs")) return FALSE;
    if (!xf86LoaderCheckSymbol("DRIScreenInit"))       return FALSE;
    if (!xf86LoaderCheckSymbol("drmAvailable"))        return FALSE;
    if (!xf86LoaderCheckSymbol("DRIQueryVersion")) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
                 "RADEONDRIScreenInit failed (libdri.a too old)\n");
      return FALSE;
    }

    /* Check the DRI version */
    DRIQueryVersion(&major, &minor, &patch);
    if (major != 3 || minor != 0 || patch < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "RADEONDRIScreenInit failed "
		   "(DRI version = %d.%d.%d, expected 3.0.x).  "
		   "Disabling DRI.\n",
		   major, minor, patch);
	return FALSE;
    }

    switch (info->CurrentLayout.pixel_code) {
    case 8:
	/* These modes are not supported (yet). */
    case 15:
    case 24:
	return FALSE;

	/* Only 16 and 32 color depths are supports currently. */
    case 16:
    case 32:
	break;
    }

    /* Create the DRI data structure, and fill it in before calling the
       DRIScreenInit(). */
    if (!(pDRIInfo = DRICreateInfoRec())) return FALSE;

    info->pDRIInfo                       = pDRIInfo;
    pDRIInfo->drmDriverName              = RADEON_NAME;
    pDRIInfo->clientDriverName           = RADEON_NAME;
    pDRIInfo->busIdString                = xalloc(64);
    sprintf(pDRIInfo->busIdString,
	    "PCI:%d:%d:%d",
	    info->PciInfo->bus,
	    info->PciInfo->device,
	    info->PciInfo->func);
    pDRIInfo->ddxDriverMajorVersion      = ATI2_VERSION_MAJOR;
    pDRIInfo->ddxDriverMinorVersion      = ATI2_VERSION_MINOR;
    pDRIInfo->ddxDriverPatchVersion      = ATI2_VERSION_PATCH;
    pDRIInfo->frameBufferPhysicalAddress = info->LinearAddr;
    pDRIInfo->frameBufferSize            = info->FbMapSize;
    pDRIInfo->frameBufferStride          = (pScrn->displayWidth *
					    info->CurrentLayout.pixel_bytes);
    pDRIInfo->ddxDrawableTableEntry      = RADEON_MAX_DRAWABLES;
    pDRIInfo->maxDrawableTableEntry      = (SAREA_MAX_DRAWABLES
					    < RADEON_MAX_DRAWABLES
					    ? SAREA_MAX_DRAWABLES
					    : RADEON_MAX_DRAWABLES);

#ifdef NOT_DONE
    /* FIXME: Need to extend DRI protocol to pass this size back to
     * client for SAREA mapping that includes a device private record
     */
    pDRIInfo->SAREASize =
	((sizeof(XF86DRISAREARec) + 0xfff) & 0x1000); /* round to page */
    /* + shared memory device private rec */
#else
    /* For now the mapping works by using a fixed size defined
     * in the SAREA header
     */
    if (sizeof(XF86DRISAREARec)+sizeof(RADEONSAREAPriv)>SAREA_MAX) {
	ErrorF("Data does not fit in SAREA\n");
	return FALSE;
    }
    pDRIInfo->SAREASize = SAREA_MAX;
#endif

    if (!(pRADEONDRI = (RADEONDRIPtr)xnfcalloc(sizeof(RADEONDRIRec),1))) {
	DRIDestroyInfoRec(info->pDRIInfo);
	info->pDRIInfo = NULL;
	return FALSE;
    }
    pDRIInfo->devPrivate     = pRADEONDRI;
    pDRIInfo->devPrivateSize = sizeof(RADEONDRIRec);
    pDRIInfo->contextSize    = sizeof(RADEONDRIContextRec);

    pDRIInfo->CreateContext  = RADEONCreateContext;
    pDRIInfo->DestroyContext = RADEONDestroyContext;
    pDRIInfo->SwapContext    = RADEONDRISwapContext;
    pDRIInfo->InitBuffers    = RADEONDRIInitBuffers;
    pDRIInfo->MoveBuffers    = RADEONDRIMoveBuffers;
    pDRIInfo->bufferRequests = DRI_ALL_WINDOWS;

    if (!DRIScreenInit(pScreen, pDRIInfo, &info->drmFD)) {
	xfree(pDRIInfo->devPrivate);
	pDRIInfo->devPrivate = NULL;
	DRIDestroyInfoRec(pDRIInfo);
	pDRIInfo = NULL;
	return FALSE;
    }

    /* Check the radeon DRM version */
    version = drmGetVersion(info->drmFD);
    if (version) {
	if (version->version_major != 1 ||
	    version->version_minor != 0 ||
	    version->version_patchlevel < 0) {
            /* incompatible drm version */
            xf86DrvMsg(pScreen->myNum, X_ERROR,
                       "RADEONDRIScreenInit failed "
		       "(DRM version = %d.%d.%d, expected 1.0.x).  "
		       "Disabling DRI.\n",
                       version->version_major,
                       version->version_minor,
                       version->version_patchlevel);
            drmFreeVersion(version);
            RADEONDRICloseScreen(pScreen);
            return FALSE;
	}
	drmFreeVersion(version);
    }

				/* Initialize AGP */
    if (!info->IsPCI && !RADEONDRIAgpInit(info, pScreen)) {
	RADEONDRICloseScreen(pScreen);
	return FALSE;
    }
				/* Initialize PCI */
    if (info->IsPCI && !RADEONDRIPciInit(info, pScreen)) {
	RADEONDRICloseScreen(pScreen);
	return FALSE;
    }

				/* DRIScreenInit doesn't add all the
                                   common mappings.  Add additional
                                   mappings here. */
    if (!RADEONDRIMapInit(info, pScreen)) {
	RADEONDRICloseScreen(pScreen);
	return FALSE;
    }

				/* Initialize the ring buffer */
    if (!info->IsPCI) RADEONDRICPInitRingBuffer(pScrn);

				/* Initialize the kernel data structures */
    if (!RADEONDRIKernelInit(info, pScreen)) {
	RADEONDRICloseScreen(pScreen);
	return FALSE;
    }

				/* Initialize vertex buffers list */
    if (!info->IsPCI && !RADEONDRIBufInit(info, pScreen)) {
	RADEONDRICloseScreen(pScreen);
	return FALSE;
    }

				/* FIXME: When are these mappings unmapped? */

    if (!RADEONInitVisualConfigs(pScreen)) {
	RADEONDRICloseScreen(pScreen);
	return FALSE;
    }
    xf86DrvMsg(pScrn->scrnIndex, X_INFO, "Visual configs initialized\n");

				/* Load the CP Microcode */
    RADEONDRILoadMicrocode(pScrn);

				/* Reset the Graphics Engine */
    RADEONEngineReset(pScrn);

    return TRUE;
}

/* Finish initializing the device-dependent DRI state, and call
   DRIFinishScreenInit() to complete the device-independent DRI
   initialization. */
Bool RADEONDRIFinishScreenInit(ScreenPtr pScreen)
{
    ScrnInfoPtr        pScrn = xf86Screens[pScreen->myNum];
    RADEONInfoPtr      info  = RADEONPTR(pScrn);
    RADEONSAREAPrivPtr pSAREAPriv;
    RADEONDRIPtr       pRADEONDRI;

    /* Init and start the CP */
    RADEONDRICPInit(pScrn);

    pSAREAPriv = (RADEONSAREAPrivPtr)DRIGetSAREAPrivate(pScreen);
    memset(pSAREAPriv, 0, sizeof(*pSAREAPriv));

    info->pDRIInfo->driverSwapMethod = DRI_HIDE_X_CONTEXT;
    /* info->pDRIInfo->driverSwapMethod = DRI_SERVER_SWAP; */

    pRADEONDRI                 = (RADEONDRIPtr)info->pDRIInfo->devPrivate;
    pRADEONDRI->registerHandle = info->registerHandle;
    pRADEONDRI->registerSize   = info->registerSize;

    pRADEONDRI->ringHandle     = info->ringHandle;
    pRADEONDRI->ringMapSize    = info->ringMapSize;
    pRADEONDRI->ringSize       = info->ringSize*1024*1024;

    pRADEONDRI->ringReadPtrHandle = info->ringReadPtrHandle;
    pRADEONDRI->ringReadMapSize   = info->ringReadMapSize;

    pRADEONDRI->vbHandle       = info->vbHandle;
    pRADEONDRI->vbMapSize      = info->vbMapSize;
    pRADEONDRI->vbOffset       = info->vbStart;
    pRADEONDRI->vbBufSize      = info->vbBufSize;

    pRADEONDRI->indHandle      = info->indHandle;
    pRADEONDRI->indMapSize     = info->indMapSize;

    pRADEONDRI->agpTexHandle   = info->agpTexHandle;
    pRADEONDRI->agpTexMapSize  = info->agpTexMapSize;
    pRADEONDRI->log2AGPTexGran = info->log2AGPTexGran;
    pRADEONDRI->agpTexOffset   = info->agpTexStart;

    pRADEONDRI->deviceID       = info->Chipset;
    pRADEONDRI->width          = pScrn->virtualX;
    pRADEONDRI->height         = pScrn->virtualY;
    pRADEONDRI->depth          = pScrn->depth;
    pRADEONDRI->bpp            = pScrn->bitsPerPixel;

    pRADEONDRI->fbX            = info->fbX;
    pRADEONDRI->fbY            = info->fbY;
    pRADEONDRI->backX          = info->backX;
    pRADEONDRI->backY          = info->backY;
    pRADEONDRI->depthX         = info->depthX;
    pRADEONDRI->depthY         = info->depthY;
    pRADEONDRI->textureX       = info->textureX;
    pRADEONDRI->textureY       = info->textureY;
    pRADEONDRI->textureSize    = info->textureSize;
    pRADEONDRI->log2TexGran    = info->log2TexGran;

    pRADEONDRI->IsPCI          = info->IsPCI;

    pRADEONDRI->CPMode         = info->CPMode;
    pRADEONDRI->CPFifoSize     = info->CPFifoSize;

    xf86DrvMsg(pScrn->scrnIndex, X_INFO, "0x%08lx %d\n",
	       pRADEONDRI->registerHandle, pRADEONDRI->registerSize);
    return DRIFinishScreenInit(pScreen);
}

/* The screen is being closed, so clean up any state and free any
   resources used by the DRI. */
void RADEONDRICloseScreen(ScreenPtr pScreen)
{
    ScrnInfoPtr   pScrn = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info  = RADEONPTR(pScrn);

				/* Stop the CP if it is still in use */
    if (info->CP2D) RADEONCPStop(pScrn);

				/* De-allocate vertex buffers */
    if (info->vbBufs) {
	drmUnmapBufs(info->vbBufs);
	info->vbBufs = NULL;
    }

#if 0
				/* De-allocate all kernel resources */
    drmRadeonCleanupCP(info->drmFD);
#endif

				/* De-allocate all AGP resources */
    if (info->agpTex) {
	drmUnmap(info->agpTex, info->agpTexMapSize);
	info->agpTex = NULL;
    }
    if (info->ind) {
	drmUnmap(info->ind, info->indMapSize);
	info->ind = NULL;
    }
    if (info->vb) {
	drmUnmap(info->vb, info->vbMapSize);
	info->vb = NULL;
    }
    if (info->ringReadPtr) {
	drmUnmap(info->ringReadPtr, info->ringReadMapSize);
	info->ringReadPtr = NULL;
    }
    if (info->ring) {
	drmUnmap(info->ring, info->ringMapSize);
	info->ring = NULL;
    }
    if (info->agpMemHandle) {
	drmAgpUnbind(info->drmFD, info->agpMemHandle);
	drmAgpFree(info->drmFD, info->agpMemHandle);
	info->agpMemHandle = 0;
	drmAgpRelease(info->drmFD);
    }

				/* De-allocate all DRI resources */
    DRICloseScreen(pScreen);

				/* De-allocate all DRI data structures */
    if (info->pDRIInfo) {
	if (info->pDRIInfo->devPrivate) {
	    xfree(info->pDRIInfo->devPrivate);
	    info->pDRIInfo->devPrivate = NULL;
	}
	DRIDestroyInfoRec(info->pDRIInfo);
	info->pDRIInfo = NULL;
    }
    if (info->pVisualConfigs) {
	xfree(info->pVisualConfigs);
	info->pVisualConfigs = NULL;
    }
    if (info->pVisualConfigsPriv) {
	xfree(info->pVisualConfigsPriv);
	info->pVisualConfigsPriv = NULL;
    }
}
