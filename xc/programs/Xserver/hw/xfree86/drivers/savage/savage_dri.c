/* $XFree86:  $ */

/*
Copyright (C) 1994-2000 The XFree86 Project, Inc.  All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY, FIT-
NESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
XFREE86 PROJECT BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

Except as contained in this notice, the name of the XFree86 Project shall not
be used in advertising or otherwise to promote the sale, use or other dealings
in this Software without prior written authorization from the XFree86 Project.
*/



/* Driver data structures */

#include "savage_driver.h"
#include "savage_dri.h"
#include "savage_regs.h"
#include "savage_sarea.h"

/* X and server generic header files */

#include "xf86.h"
#include "windowstr.h"
#include "xf86PciInfo.h"


/* FIXME: gives me conflicting types  #include "shadow.h" */

/* GLX/DRI/DRM definitions */

#define _XF86DRI_SERVER_
#include "GL/glxtokens.h"
#include "sarea.h"


/* Initialize the visual configs that are supported by the hardware.
 * These are combined with the visual configs that the indirect
 * rendering core supports, and the intersection is exported to the
 * client.
 */
static Bool SAVAGEInitVisualConfigs( ScreenPtr pScreen )
{
    ScrnInfoPtr          pScrn             = xf86Screens[pScreen->myNum];
    SavagePtr            psav              = SAVPTR(pScrn);
    int                  numConfigs        = 0;
    __GLXvisualConfig   *pConfigs          = 0;
    SAVAGEConfigPrivPtr  pSAVAGEConfigs    = 0;
    SAVAGEConfigPrivPtr *pSAVAGEConfigPtrs = 0;
    int                  i, accum, stencil;

    switch ( pScrn->bitsPerPixel ) {
    case 8:  /* 8bpp mode is not support */
    case 15: /* FIXME */
    case 24: /* FIXME */
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[dri] SAVAGEInitVisualConfigs failed "
		   "(depth %d not supported).  "
		   "Disabling DRI.\n", pScrn->bitsPerPixel );
	return FALSE;

#define SAVAGE_USE_ACCUM   0
#define SAVAGE_USE_STENCIL 0
    
    case 16:
	numConfigs = 1;
	if (SAVAGE_USE_ACCUM)   numConfigs *= 2;
	if (SAVAGE_USE_STENCIL) numConfigs *= 2;

	if (!(pConfigs
	      = (__GLXvisualConfig *)xcalloc(sizeof(__GLXvisualConfig),
					     numConfigs))) {
	    return FALSE;
	}
	if (!(pSAVAGEConfigs
	      = (SAVAGEConfigPrivPtr)xcalloc(sizeof(SAVAGEConfigPrivRec),
					     numConfigs))) {
	    xfree(pConfigs);
	    return FALSE;
	}
	if (!(pSAVAGEConfigPtrs
	      = (SAVAGEConfigPrivPtr *)xcalloc(sizeof(SAVAGEConfigPrivPtr),
					       numConfigs))) {
	    xfree(pConfigs);
	    xfree(pSAVAGEConfigs);
	    return FALSE;
	}

	i = 0;
	for (accum = 0; accum <= SAVAGE_USE_ACCUM; accum++) {
	    for (stencil = 0; stencil <= SAVAGE_USE_STENCIL; stencil++) {
		pSAVAGEConfigPtrs[i] = &pSAVAGEConfigs[i];

		pConfigs[i].vid                = (VisualID)(-1);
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
		pConfigs[i].doubleBuffer       = !psav->noBackBuffer;
		pConfigs[i].stereo             = FALSE;
		pConfigs[i].bufferSize         = 16;
		pConfigs[i].depthSize          = 16;
		if (stencil)
		    pConfigs[i].stencilSize    = 8;
		else
		    pConfigs[i].stencilSize    = 0;
		pConfigs[i].auxBuffers         = 0;
		pConfigs[i].level              = 0;
		if (accum) {
		   pConfigs[i].visualRating    = GLX_SLOW_VISUAL_EXT;
		} else {
		   pConfigs[i].visualRating    = GLX_NONE_EXT;
		}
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
	if (SAVAGE_USE_ACCUM)   numConfigs *= 2;
	if (SAVAGE_USE_STENCIL) numConfigs *= 2;

	if (!(pConfigs
	      = (__GLXvisualConfig *)xcalloc(sizeof(__GLXvisualConfig),
					     numConfigs))) {
	    return FALSE;
	}
	if (!(pSAVAGEConfigs
	      = (SAVAGEConfigPrivPtr)xcalloc(sizeof(SAVAGEConfigPrivRec),
					     numConfigs))) {
	    xfree(pConfigs);
	    return FALSE;
	}
	if (!(pSAVAGEConfigPtrs
	      = (SAVAGEConfigPrivPtr *)xcalloc(sizeof(SAVAGEConfigPrivPtr),
					       numConfigs))) {
	    xfree(pConfigs);
	    xfree(pSAVAGEConfigs);
	    return FALSE;
	}

	i = 0;
	for (accum = 0; accum <= SAVAGE_USE_ACCUM; accum++) {
	    for (stencil = 0; stencil <= SAVAGE_USE_STENCIL; stencil++) {
		pSAVAGEConfigPtrs[i] = &pSAVAGEConfigs[i];

		pConfigs[i].vid                = (VisualID)(-1);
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
		pConfigs[i].doubleBuffer       = !psav->noBackBuffer;
		pConfigs[i].stereo             = FALSE;
		pConfigs[i].bufferSize         = 24;
		if (stencil) {
		    pConfigs[i].depthSize      = 24;
		    pConfigs[i].stencilSize    = 8;
		} else {
		    pConfigs[i].depthSize      = 24;
		    pConfigs[i].stencilSize    = 0;
		}
		pConfigs[i].auxBuffers         = 0;
		pConfigs[i].level              = 0;
		if (accum) {
		   pConfigs[i].visualRating    = GLX_SLOW_VISUAL_EXT;
		} else {
		   pConfigs[i].visualRating    = GLX_NONE_EXT;
		}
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

    psav->numVisualConfigs   = numConfigs;
    psav->pVisualConfigs     = pConfigs;
    psav->pVisualConfigsPriv = pSAVAGEConfigs;
    GlxSetVisualConfigs(numConfigs, pConfigs, (void**)pSAVAGEConfigPtrs);
    return TRUE;
}

/* Create the Savage-specific context information */
static Bool SAVAGECreateContext(ScreenPtr pScreen, VisualPtr visual,
				drmContext hwContext, void *pVisualConfigPriv,
				DRIContextType contextStore)
{
   /* Nothing yet */
    return TRUE;
}

/* Destroy the Savage-specific context information */
static void SAVAGEDestroyContext(ScreenPtr pScreen, drmContext hwContext,
				 DRIContextType contextStore)
{
   /* Nothing yet */
}

/* Called when the X server is woken up to allow the last client's
 * context to be saved and the X server's context to be loaded.
 */
static void SAVAGEEnterServer(ScreenPtr pScreen)
{
}

/* Called when the X server goes to sleep to allow the X server's
 * context to be saved and the last client's context to be loaded.  
 */
static void SAVAGELeaveServer(ScreenPtr pScreen)
{
}

/* Contexts can be swapped by the X server if necessary.  This callback
 * is currently only used to perform any functions necessary when
 * entering or leaving the X server, and in the future might not be
 * necessary.
 */
static void SAVAGEDRISwapContext(ScreenPtr pScreen, DRISyncType syncType,
				 DRIContextType oldContextType,
				 void *oldContext,
				 DRIContextType newContextType,
				 void *newContext)
{
    if ((syncType==DRI_3D_SYNC) && (oldContextType==DRI_2D_CONTEXT) &&
	(newContextType==DRI_2D_CONTEXT)) { /* Entering from Wakeup */
	SAVAGEEnterServer(pScreen);
    }

    if ((syncType==DRI_2D_SYNC) && (oldContextType==DRI_NO_CONTEXT) &&
	(newContextType==DRI_2D_CONTEXT)) { /* Exiting from Block Handler */
	SAVAGELeaveServer(pScreen);
    }
}

/* Initialize the AGP state.  Request memory for use in AGP space, and
 * initialize the Savage registers to point to that memory.
 */
static Bool SAVAGEDRIAgpInit(SavagePtr psav, ScreenPtr pScreen)
{
#if 0
    unsigned char *SAVAGEMMIO = psav->MMIO;
    unsigned long  mode;
    unsigned int   vendor, device;
    int            ret;
    int            s, l;

    if (drmAgpAcquire(psav->drmFD) < 0) {
	xf86DrvMsg(pScreen->myNum, X_WARNING, "[agp] AGP not available\n");
	return FALSE;
    }

    mode   = drmAgpGetMode(psav->drmFD);	/* Default mode */
    vendor = drmAgpVendorId(psav->drmFD);
    device = drmAgpDeviceId(psav->drmFD);

    mode &= ~SAVAGE_AGP_MODE_MASK;
    switch (psav->agpMode) {
    case 4:          mode |= SAVAGE_AGP_4X_MODE;
    case 2:          mode |= SAVAGE_AGP_2X_MODE;
    case 1: default: mode |= SAVAGE_AGP_1X_MODE;
    }

    if (psav->agpFastWrite) mode |= SAVAGE_AGP_FW_MODE;
    
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Mode 0x%08lx [AGP 0x%04x/0x%04x; Card 0x%04x/0x%04x]\n",
	       mode, vendor, device,
	       psav->PciInfo->vendor,
	       psav->PciInfo->chipType);

    if (drmAgpEnable(psav->drmFD, mode) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] AGP not enabled\n");
	drmAgpRelease(psav->drmFD);
	return FALSE;
    }

    psav->agpOffset = 0;

    if ((ret = drmAgpAlloc(psav->drmFD, psav->agpSize*1024*1024, 0, NULL,
			   &psav->agpMemHandle)) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] Out of memory (%d)\n", ret);
	drmAgpRelease(psav->drmFD);
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] %d kB allocated with handle 0x%08x\n",
	       psav->agpSize*1024, psav->agpMemHandle);

    if (drmAgpBind(psav->drmFD,
		   psav->agpMemHandle, psav->agpOffset) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] Could not bind\n");
	drmAgpFree(psav->drmFD, psav->agpMemHandle);
	drmAgpRelease(psav->drmFD);
	return FALSE;
    }


				/* Initialize the CP ring buffer data */
    psav->ringStart       = psav->agpOffset;
    psav->ringMapSize     = psav->ringSize*1024*1024 + DRM_PAGE_SIZE;
    psav->ringSizeLog2QW  = SAVAGEMinBits(psav->ringSize*1024*1024/8)-1;

    psav->ringReadOffset  = psav->ringStart + psav->ringMapSize;
    psav->ringReadMapSize = DRM_PAGE_SIZE;

				/* Reserve space for vertex/indirect buffers */
    psav->bufStart        = psav->ringReadOffset + psav->ringReadMapSize;
    psav->bufMapSize      = psav->bufSize*1024*1024;

				/* Reserve the rest for AGP textures */
    psav->agpTexStart     = psav->bufStart + psav->bufMapSize;
    s = (psav->agpSize*1024*1024 - psav->agpTexStart);
    l = SAVAGEMinBits((s-1) / SAVAGE_NR_TEX_REGIONS);
    if (l < SAVAGE_LOG_TEX_GRANULARITY) l = SAVAGE_LOG_TEX_GRANULARITY;
    psav->agpTexMapSize   = (s >> l) << l;
    psav->log2AGPTexGran  = l;

    if (drmAddMap(psav->drmFD, psav->ringStart, psav->ringMapSize,
		  DRM_AGP, DRM_READ_ONLY, &psav->ringHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add ring mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] ring handle = 0x%08lx\n", psav->ringHandle);

    if (drmMap(psav->drmFD, psav->ringHandle, psav->ringMapSize,
	       (drmAddressPtr)&psav->ring) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] Could not map ring\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Ring mapped at 0x%08lx\n",
	       (unsigned long)psav->ring);

    if (drmAddMap(psav->drmFD, psav->ringReadOffset, psav->ringReadMapSize,
		  DRM_AGP, DRM_READ_ONLY, &psav->ringReadPtrHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add ring read ptr mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] ring read ptr handle = 0x%08lx\n",
	       psav->ringReadPtrHandle);

    if (drmMap(psav->drmFD, psav->ringReadPtrHandle, psav->ringReadMapSize,
	       (drmAddressPtr)&psav->ringReadPtr) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not map ring read ptr\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Ring read ptr mapped at 0x%08lx\n",
	       (unsigned long)psav->ringReadPtr);

    if (drmAddMap(psav->drmFD, psav->bufStart, psav->bufMapSize,
		  DRM_AGP, 0, &psav->bufHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add vertex/indirect buffers mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] vertex/indirect buffers handle = 0x%08lx\n",
	       psav->bufHandle);

    if (drmMap(psav->drmFD, psav->bufHandle, psav->bufMapSize,
	       (drmAddressPtr)&psav->buf) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not map vertex/indirect buffers\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] Vertex/indirect buffers mapped at 0x%08lx\n",
	       (unsigned long)psav->buf);

    if (drmAddMap(psav->drmFD, psav->agpTexStart, psav->agpTexMapSize,
		  DRM_AGP, 0, &psav->agpTexHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not add AGP texture map mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] AGP texture map handle = 0x%08lx\n",
	       psav->agpTexHandle);

    if (drmMap(psav->drmFD, psav->agpTexHandle, psav->agpTexMapSize,
	       (drmAddressPtr)&psav->agpTex) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[agp] Could not map AGP texture map\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[agp] AGP Texture map mapped at 0x%08lx\n",
	       (unsigned long)psav->agpTex);

				/* Initialize Radeon's AGP registers */
    /* Ring buffer is at AGP offset 0 */
    OUTREG(SAVAGE_AGP_BASE, psav->ringHandle);
#endif

    return TRUE;
}

/* Request memory for use in PCI space, and initialize the Savage 
 * registers to point to that memory.
 */
static Bool SAVAGEDRIPciInit(SavagePtr psav, ScreenPtr pScreen)
{
#if 0
    int  ret;
    int  flags;

    psav->agpOffset = 0;

    ret = drmScatterGatherAlloc(psav->drmFD, psav->agpSize*1024*1024,
				&psav->pciMemHandle);
    if (ret < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[pci] Out of memory (%d)\n", ret);
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] %d kB allocated with handle 0x%08x\n",
	       psav->agpSize*1024, psav->pciMemHandle);

				/* Initialize the CCE ring buffer data */
    psav->ringStart       = psav->agpOffset;
    psav->ringMapSize     = psav->ringSize*1024*1024 + DRM_PAGE_SIZE;
    psav->ringSizeLog2QW  = SAVAGEMinBits(psav->ringSize*1024*1024/8)-1;

    psav->ringReadOffset  = psav->ringStart + psav->ringMapSize;
    psav->ringReadMapSize = DRM_PAGE_SIZE;

				/* Reserve space for vertex/indirect buffers */
    psav->bufStart        = psav->ringReadOffset + psav->ringReadMapSize;
    psav->bufMapSize      = psav->bufSize*1024*1024;

    flags = DRM_READ_ONLY | DRM_LOCKED | DRM_KERNEL;

    if (drmAddMap(psav->drmFD, psav->ringStart, psav->ringMapSize,
		  DRM_SCATTER_GATHER, flags, &psav->ringHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[pci] Could not add ring mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] ring handle = 0x%08lx\n", psav->ringHandle);

    if (drmMap(psav->drmFD, psav->ringHandle, psav->ringMapSize,
	       (drmAddressPtr)&psav->ring) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[pci] Could not map ring\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] Ring mapped at 0x%08lx\n",
	       (unsigned long)psav->ring);
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] Ring contents 0x%08lx\n",
	       *(unsigned long *)psav->ring);

    if (drmAddMap(psav->drmFD, psav->ringReadOffset, psav->ringReadMapSize,
		  DRM_SCATTER_GATHER, flags, &psav->ringReadPtrHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[pci] Could not add ring read ptr mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] ring read ptr handle = 0x%08lx\n",
	       psav->ringReadPtrHandle);

    if (drmMap(psav->drmFD, psav->ringReadPtrHandle, psav->ringReadMapSize,
	       (drmAddressPtr)&psav->ringReadPtr) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[pci] Could not map ring read ptr\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] Ring read ptr mapped at 0x%08lx\n",
	       (unsigned long)psav->ringReadPtr);
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] Ring read ptr contents 0x%08lx\n",
	       *(unsigned long *)psav->ringReadPtr);

    if (drmAddMap(psav->drmFD, psav->bufStart, psav->bufMapSize,
		  DRM_SCATTER_GATHER, 0, &psav->bufHandle) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[pci] Could not add vertex/indirect buffers mapping\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] vertex/indirect buffers handle = 0x%08lx\n",
	       psav->bufHandle);

    if (drmMap(psav->drmFD, psav->bufHandle, psav->bufMapSize,
	       (drmAddressPtr)&psav->buf) < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[pci] Could not map vertex/indirect buffers\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] Vertex/indirect buffers mapped at 0x%08lx\n",
	       (unsigned long)psav->buf);
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[pci] Vertex/indirect buffers contents 0x%08lx\n",
	       *(unsigned long *)psav->buf);
#endif

    return TRUE;
}

/* Add a map for the MMIO registers that will be accessed by any
 * DRI-based clients.
 */
static Bool SAVAGEDRIMapInit(SavagePtr psav, ScreenPtr pScreen)
{
				/* Map registers */
    psav->registerSize = SAVAGE_NEWMMIO_REGSIZE;
    if (drmAddMap(psav->drmFD, psav->MMIOAddr, psav->registerSize,
		  DRM_REGISTERS, DRM_READ_ONLY, &psav->registerHandle) < 0) {
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[drm] register handle = 0x%08lx\n", psav->registerHandle);

    return TRUE;
}

/* Initialize the kernel data structures */
static int SAVAGEDRIKernelInit(SavagePtr psav, ScreenPtr pScreen)
{
    ScrnInfoPtr    pScrn = xf86Screens[pScreen->myNum];
    int            cpp   = ( pScrn->bitsPerPixel + 1 ) / 8;
    drmSavageInit  drmInfo;

    memset(&drmInfo, 0, sizeof(drmSavageInit));

    /* FIXME: adjust this to Savage
    if (psav->ChipFamily == CHIP_FAMILY_R200)
       drmInfo.func             = DRM_SAVAGE_INIT_R200_CP;
    else
    */
       drmInfo.func             = DRM_SAVAGE_INIT;
    
    drmInfo.sarea_priv_offset   = sizeof(XF86DRISAREARec);
    drmInfo.is_pci              = psav->IsPCI;
    /* FIXME: drmInfo.cp_mode             = psav->CPMode; */
    drmInfo.agp_size            = psav->agpSize*1024*1024;
    /* FIXME: we do not support ringbuffer right now */
    /* drmInfo.ring_size           = psav->ringSize*1024*1024; */
    drmInfo.usec_timeout        = 0; /* FIXME: psav->CPusecTimeout; */

    drmInfo.fb_bpp              = pScrn->bitsPerPixel;
    drmInfo.depth_bpp           = pScrn->bitsPerPixel;

    drmInfo.front_offset        = psav->frontOffset;
    drmInfo.front_pitch         = psav->frontPitch * cpp;
    drmInfo.back_offset         = psav->backOffset;
    drmInfo.back_pitch          = psav->backPitch * cpp;
    drmInfo.depth_offset        = psav->depthOffset;
    drmInfo.depth_pitch         = psav->depthPitch * cpp;

    /* FIXME: we do not support framebuffer right now */
    /* drmInfo.fb_offset           = psav->LinearAddr; */
    drmInfo.mmio_offset         = psav->registerHandle;
    /* FIXME:   drmInfo.ring_offset         = psav->ringHandle; */
    /* FIXME:   drmInfo.ring_rptr_offset    = psav->ringReadPtrHandle; */
    /* FIXME:   drmInfo.buffers_offset      = psav->bufHandle; */
    drmInfo.agp_textures_offset = psav->agpTexHandle;

    if (drmCommandWrite(psav->drmFD, DRM_SAVAGE_INIT,
			&drmInfo, sizeof(drmSavageInit)) < 0)
	return FALSE;

    /* DRM_SAVAGE_CP_INIT does an engine reset, which resets some engine
     * registers back to their default values, so we need to restore
     * those engine register here.
     */
    /* FIXME:    SAVAGEEngineRestore(pScrn); */

    return TRUE;
}

static void SAVAGEDRIAgpHeapInit(SavagePtr psav, ScreenPtr pScreen)
{
  /* FIXME: we do not provide a heap right now */
#if 0
    drmSavageMemInitHeap drmHeap;

    /* Start up the simple memory manager for agp space */
    if (psav->drmMinor >= 6) {
	drmHeap.region = SAVAGE_MEM_REGION_AGP;
	drmHeap.start  = 0;
	drmHeap.size   = psav->agpTexMapSize;
    
	if (drmCommandWrite(psav->drmFD, DRM_SAVAGE_INIT_HEAP,
			    &drmHeap, sizeof(drmHeap))) {
	    xf86DrvMsg(pScreen->myNum, X_ERROR,
		       "[drm] Failed to initialized agp heap manager\n");
	} else {
	    xf86DrvMsg(pScreen->myNum, X_INFO,
		       "[drm] Initialized kernel agp heap manager, %d\n",
		       psav->agpTexMapSize);
	}
    } else {
	xf86DrvMsg(pScreen->myNum, X_INFO,
		   "[drm] Kernel module too old (1.%d) for agp heap manager\n",
		   psav->drmMinor);
    }
#endif
}

/* Add a map for the vertex buffers that will be accessed by any
 * DRI-based clients.
 */
static Bool SAVAGEDRIBufInit(SavagePtr psav, ScreenPtr pScreen)
{
  /* FIXME: we do not support vertex buffers right now */
#if 0
				/* Initialize vertex buffers */
    if (psav->IsPCI) {
#if !defined(PCIGART_ENABLED)
	return TRUE;
#else
	psav->bufNumBufs = drmAddBufs(psav->drmFD,
				      psav->bufMapSize / SAVAGE_BUFFER_SIZE,
				      SAVAGE_BUFFER_SIZE,
				      DRM_SG_BUFFER,
				      psav->bufStart);
#endif
    } else {
	psav->bufNumBufs = drmAddBufs(psav->drmFD,
				      psav->bufMapSize / SAVAGE_BUFFER_SIZE,
				      SAVAGE_BUFFER_SIZE,
				      DRM_AGP_BUFFER,
				      psav->bufStart);
    }
    if (psav->bufNumBufs <= 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[drm] Could not create vertex/indirect buffers list\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[drm] Added %d %d byte vertex/indirect buffers\n",
	       psav->bufNumBufs, SAVAGE_BUFFER_SIZE);

    if (!(psav->buffers = drmMapBufs(psav->drmFD))) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[drm] Failed to map vertex/indirect buffers list\n");
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO,
	       "[drm] Mapped %d vertex/indirect buffers\n",
	       psav->buffers->count);
#endif
    return TRUE;
}

/* Initialize the state of the back and depth buffers */
static void SAVAGEDRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 indx)
{
   /* NOOP.  There's no need for the 2d driver to be clearing buffers
    * for the 3d client.  It knows how to do that on its own.
    * I hope that this is also true for Savage.
    */
}

static void SAVAGEDRIIrqInit(SavagePtr psav, ScreenPtr pScreen)
{
  /* FIXME: we do not support IRQ right now */
#if 0
    ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];

    if (!psav->irq) {
	psav->irq = drmGetInterruptFromBusID(
	    psav->drmFD,
	    ((pciConfigPtr)psav->PciInfo->thisCard)->busnum,
	    ((pciConfigPtr)psav->PciInfo->thisCard)->devnum,
	    ((pciConfigPtr)psav->PciInfo->thisCard)->funcnum);

	if ((drmCtlInstHandler(psav->drmFD, psav->irq)) != 0) {
	    xf86DrvMsg(pScrn->scrnIndex, X_INFO,
		       "[drm] failure adding irq handler, "
		       "there is a device already using that irq\n"
		       "[drm] falling back to irq-free operation\n");
	    psav->irq = 0;
	} else {
	    unsigned char *SAVAGEMMIO = psav->MMIO;
	    psav->gen_int_cntl = INREG( SAVAGE_GEN_INT_CNTL );
	}
    }

    if (psav->irq)
	xf86DrvMsg(pScrn->scrnIndex, X_INFO,
		   "[drm] dma control initialized, using IRQ %d\n",
		   psav->irq);
#endif
}


/* Initialize the CP state, and start the CP (if used by the X server) */
static void SAVAGEDRICPInit(ScrnInfoPtr pScrn)
{
  /* FIXME: we do not support busmustering right now */
#if 0
    SavagePtr  psav = SAVPTR(pScrn);

				/* Turn on bus mastering */
    psav->BusCntl &= ~SAVAGE_BUS_MASTER_DIS;

				/* Make sure the CP is on for the X server */
    SAVAGECP_START(pScrn, psav);
    SAVAGESelectBuffer(pScrn, SAVAGE_FRONT);
#endif
}

/* Fullscreen hooks.  The DRI fullscreen mode can probably be removed as
 * it adds little or nothing above the mechanism below (and isn't widely
 * used).
 */
static Bool SAVAGEDRIOpenFullScreen(ScreenPtr pScreen)
{
    return TRUE;
}

static Bool SAVAGEDRICloseFullScreen(ScreenPtr pScreen)
{
    return TRUE;
}

/* The screen is being closed, so clean up any state and free any
 * resources used by the DRI.
 */
void SAVAGEDRICloseScreen(ScreenPtr pScreen)
{
    ScrnInfoPtr    pScrn = xf86Screens[pScreen->myNum];
    SavagePtr  psav  = SAVPTR(pScrn);
    drmSavageInit  drmInfo;
    /* FIXME: we do no support ringbuffer right now RING_LOCALS; */

				/* Stop the CP */
    /* FIXME: adjust this to savage conditions */
#if 0
    if (psav->directRenderingEnabled) {
	/* If we've generated any CP commands, we must flush them to the
	 * kernel module now.
	 */
	if (psav->CPInUse) {
	    SAVAGE_FLUSH_CACHE();
	    SAVAGE_WAIT_UNTIL_IDLE();
	    SAVAGECPReleaseIndirect(pScrn);

	    psav->CPInUse = FALSE;
	}
	SAVAGECP_STOP(pScrn, psav);
    }
#endif

    /* FIXME: we do not support IRQ right now */
#if 0
    if (psav->irq) {
	drmCtlUninstHandler(psav->drmFD);
	psav->irq = 0;
    }
#endif

    /* FIXME: we do not support vertex buffers right now */
#if 0
				/* De-allocate vertex buffers */
    if (psav->buffers) {
	drmUnmapBufs(psav->buffers);
	psav->buffers = NULL;
    }
#endif

				/* De-allocate all kernel resources */
    memset(&drmInfo, 0, sizeof(drmSavageInit));
    drmInfo.func = DRM_SAVAGE_CLEANUP_BCI;
    drmCommandWrite(psav->drmFD, DRM_SAVAGE_INIT,
		    &drmInfo, sizeof(drmSavageInit));

				/* De-allocate all AGP resources */
    if (psav->agpTex) {
	drmUnmap(psav->agpTex, psav->agpTexMapSize);
	psav->agpTex = NULL;
    }
    /* FIXME: we have no buffers right now */
#if 0
    if (psav->buf) {
	drmUnmap(psav->buf, psav->bufMapSize);
	psav->buf = NULL;
    }
#endif

    /* FIXME: we do not support ringbuffer right now */
#if 0
    if (psav->ringReadPtr) {
	drmUnmap(psav->ringReadPtr, psav->ringReadMapSize);
	psav->ringReadPtr = NULL;
    }
    if (psav->ring) {
	drmUnmap(psav->ring, psav->ringMapSize);
	psav->ring = NULL;
    }
#endif

    if (psav->agpMemHandle) {
	drmAgpUnbind(psav->drmFD, psav->agpMemHandle);
	drmAgpFree(psav->drmFD, psav->agpMemHandle);
	psav->agpMemHandle = 0;
	drmAgpRelease(psav->drmFD);
    }
    if (psav->pciMemHandle) {
	drmScatterGatherFree(psav->drmFD, psav->pciMemHandle);
	psav->pciMemHandle = 0;
    }

				/* De-allocate all DRI resources */
    DRICloseScreen(pScreen);

				/* De-allocate all DRI data structures */
    if (psav->pDRIInfo) {
	if (psav->pDRIInfo->devPrivate) {
	    xfree(psav->pDRIInfo->devPrivate);
	    psav->pDRIInfo->devPrivate = NULL;
	}
	DRIDestroyInfoRec(psav->pDRIInfo);
	psav->pDRIInfo = NULL;
    }
    if (psav->pVisualConfigs) {
	xfree(psav->pVisualConfigs);
	psav->pVisualConfigs = NULL;
    }
    if (psav->pVisualConfigsPriv) {
	xfree(psav->pVisualConfigsPriv);
	psav->pVisualConfigsPriv = NULL;
    }
}

/* Initialize the screen-specific data structures for the DRI and the
 * Savage.  This is the main entry point to the device-specific
 * initialization code.  It calls device-independent DRI functions to
 * create the DRI data structures and initialize the DRI state.
 */
Bool SAVAGEDRIScreenInit(ScreenPtr pScreen)
{
    ScrnInfoPtr    pScrn   = xf86Screens[pScreen->myNum];
    SavagePtr  psav    = SAVPTR(pScrn);
    DRIInfoPtr     pDRIInfo;
    SAVAGEDRIPtr   pSAVAGEDRI;
    int            major, minor, patch;
    drmVersionPtr  version;

    /* Check that the GLX, DRI, and DRM modules have been loaded by testing
     * for known symbols in each module.
     */
    if (!xf86LoaderCheckSymbol("GlxSetVisualConfigs")) return FALSE;
    if (!xf86LoaderCheckSymbol("DRIScreenInit"))       return FALSE;
    if (!xf86LoaderCheckSymbol("drmAvailable"))        return FALSE;
    if (!xf86LoaderCheckSymbol("DRIQueryVersion")) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[dri] SAVAGEDRIScreenInit failed (libdri.a too old)\n");
      return FALSE;
    }

    /* Check the DRI version */
    DRIQueryVersion(&major, &minor, &patch);
    if (major != 4 || minor < 0) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[dri] SAVAGEDRIScreenInit failed because of a version "
		   "mismatch.\n"
		   "[dri] libDRI version is %d.%d.%d but version 4.0.x is "
		   "needed.\n"
		   "[dri] Disabling DRI.\n",
		   major, minor, patch);
	return FALSE;
    }

    switch (pScrn->bitsPerPixel) {
    case 8:
    case 15:
    case 24:
	/* These modes are not supported (yet). */
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[dri] SAVAGEInitVisualConfigs failed "
		   "(depth %d not supported).  "
		   "Disabling DRI.\n", pScrn->bitsPerPixel);
	return FALSE;

	/* Only 16 and 32 color depths are supports currently. */
    case 16:
    case 32:
	break;
    }

    /* Create the DRI data structure, and fill it in before calling the
     * DRIScreenInit().
     */
    if (!(pDRIInfo = DRICreateInfoRec())) return FALSE;

    psav->pDRIInfo                       = pDRIInfo;
    pDRIInfo->drmDriverName              = SAVAGE_DRIVER_NAME;

    /* FIXME: adjust this to Savage conditions
    if (psav->ChipFamily == CHIP_FAMILY_R200)
       pDRIInfo->clientDriverName        = R200_DRIVER_NAME;
    else 
      */
    
    pDRIInfo->clientDriverName        = SAVAGE_DRIVER_NAME;

    pDRIInfo->busIdString                = xalloc(64);
    sprintf(pDRIInfo->busIdString,
	    "PCI:%d:%d:%d",
	    psav->PciInfo->bus,
	    psav->PciInfo->device,
	    psav->PciInfo->func);
    pDRIInfo->ddxDriverMajorVersion      = SAVAGE_VERSION_MAJOR;
    pDRIInfo->ddxDriverMinorVersion      = SAVAGE_VERSION_MINOR;
    pDRIInfo->ddxDriverPatchVersion      = SAVAGE_VERSION_PATCH;
    /* FIXME: we do not support framebuffer right now
    pDRIInfo->frameBufferPhysicalAddress = psav->LinearAddr;
    pDRIInfo->frameBufferSize            = psav->FbMapSize;
    pDRIInfo->frameBufferStride          = (pScrn->displayWidth *
					    psav->CurrentLayout.pixel_bytes);
    */
    /* FIXME: this is not used yet
    pDRIInfo->ddxDrawableTableEntry      = SAVAGE_MAX_DRAWABLES;
    pDRIInfo->maxDrawableTableEntry      = (SAREA_MAX_DRAWABLES
					    < SAVAGE_MAX_DRAWABLES
					    ? SAREA_MAX_DRAWABLES
					    : SAVAGE_MAX_DRAWABLES);
    */ 
#ifdef PER_CONTEXT_SAREA
    /* This is only here for testing per-context SAREAs.  When used, the
       magic number below would be properly defined in a header file. */
    psav->perctx_sarea_size = 64 * 1024;
#endif

#ifdef NOT_DONE
    /* FIXME: Need to extend DRI protocol to pass this size back to
     * client for SAREA mapping that includes a device private record
     */
    pDRIInfo->SAREASize = ((sizeof(XF86DRISAREARec) + 0xfff)
			   & 0x1000); /* round to page */
    /* + shared memory device private rec */
#else
    /* For now the mapping works by using a fixed size defined
     * in the SAREA header
     */
    if (sizeof(XF86DRISAREARec)+sizeof(SAVAGESAREAPriv) > SAREA_MAX) {
	ErrorF("Data does not fit in SAREA\n");
	return FALSE;
    }
    pDRIInfo->SAREASize = SAREA_MAX;
#endif

    if (!(pSAVAGEDRI = (SAVAGEDRIPtr)xcalloc(sizeof(SAVAGEDRIRec),1))) {
	DRIDestroyInfoRec(psav->pDRIInfo);
	psav->pDRIInfo = NULL;
	return FALSE;
    }
    pDRIInfo->devPrivate     = pSAVAGEDRI;
    pDRIInfo->devPrivateSize = sizeof(SAVAGEDRIRec);
    pDRIInfo->contextSize    = sizeof(SAVAGEDRIContextRec);

    pDRIInfo->CreateContext  = SAVAGECreateContext;
    pDRIInfo->DestroyContext = SAVAGEDestroyContext;
    pDRIInfo->SwapContext    = SAVAGEDRISwapContext;
    pDRIInfo->InitBuffers    = SAVAGEDRIInitBuffers;
    pDRIInfo->MoveBuffers    = NULL; /* FIXME: SAVAGEDRIMoveBuffers; */
    pDRIInfo->bufferRequests = DRI_ALL_WINDOWS;
    pDRIInfo->OpenFullScreen = SAVAGEDRIOpenFullScreen;
    pDRIInfo->CloseFullScreen = SAVAGEDRICloseFullScreen;
    pDRIInfo->TransitionTo2d = NULL; /* FIXME: SAVAGEDRITransitionTo2d; */
    pDRIInfo->TransitionTo3d = NULL; /* FIXME: SAVAGEDRITransitionTo3d; */
    pDRIInfo->TransitionSingleToMulti3D = /* FIXME: SAVAGEDRITransitionSingleToMulti3d; */
      pDRIInfo->TransitionMultiToSingle3D = NULL; /* FIXME: SAVAGEDRITransitionMultiToSingle3d; */

    pDRIInfo->createDummyCtx     = TRUE;
    pDRIInfo->createDummyCtxPriv = FALSE;

    if (!DRIScreenInit(pScreen, pDRIInfo, &psav->drmFD)) {
	xf86DrvMsg(pScreen->myNum, X_ERROR,
		   "[dri] DRIScreenInit failed.  Disabling DRI.\n");
	xfree(pDRIInfo->devPrivate);
	pDRIInfo->devPrivate = NULL;
	DRIDestroyInfoRec(pDRIInfo);
	pDRIInfo = NULL;
	return FALSE;
    }

    /* FIXME: since there is no DRM yet, we do not need any version checks */
#if 0
    /* Check the DRM lib version.
     * drmGetLibVersion was not supported in version 1.0, so check for
     * symbol first to avoid possible crash or hang.
     */
    if (xf86LoaderCheckSymbol("drmGetLibVersion")) {
	version = drmGetLibVersion(psav->drmFD);
    } else {
	/* drmlib version 1.0.0 didn't have the drmGetLibVersion
	 * entry point.  Fake it by allocating a version record
	 * via drmGetVersion and changing it to version 1.0.0.
	 */
	version = drmGetVersion(psav->drmFD);
	version->version_major      = 1;
	version->version_minor      = 0;
	version->version_patchlevel = 0;
    }

    if (version) {
	if (version->version_major != 1 ||
	    version->version_minor < 1) {
	    /* incompatible drm library version */
	    xf86DrvMsg(pScreen->myNum, X_ERROR,
		       "[dri] SAVAGEDRIScreenInit failed because of a "
		       "version mismatch.\n"
		       "[dri] libdrm.a module version is %d.%d.%d but "
		       "version 1.1.x is needed.\n"
		       "[dri] Disabling DRI.\n",
		       version->version_major,
		       version->version_minor,
		       version->version_patchlevel);
	    drmFreeVersion(version);
	    SAVAGEDRICloseScreen(pScreen);
	    return FALSE;
	}
	drmFreeVersion(version);
    }

    /* Check the radeon DRM version */
    version = drmGetVersion(psav->drmFD);
    if (version) {
	int req_minor, req_patch;

   	if (psav->ChipFamily == CHIP_FAMILY_R200) {
	    req_minor = 5;
	    req_patch = 0;	
	} else {
#if X_BYTE_ORDER == X_LITTLE_ENDIAN
	    req_minor = 1;
	    req_patch = 0;
#else
	    req_minor = 2;
	    req_patch = 1;	     
#endif
	}

	if (version->version_major != 1 ||
	    version->version_minor < req_minor ||
	    (version->version_minor == req_minor && 
	     version->version_patchlevel < req_patch)) {
	    /* Incompatible drm version */
	    xf86DrvMsg(pScreen->myNum, X_ERROR,
		       "[dri] SAVAGEDRIScreenInit failed because of a version "
		       "mismatch.\n"
		       "[dri] radeon.o kernel module version is %d.%d.%d "
		       "but version 1.%d.%d or newer is needed.\n"
		       "[dri] Disabling DRI.\n",
		       version->version_major,
		       version->version_minor,
		       version->version_patchlevel,
		       req_minor,
		       req_patch);
	    drmFreeVersion(version);
	    SAVAGEDRICloseScreen(pScreen);
	    return FALSE;
	}

	if (version->version_minor < 3) {
	    xf86DrvMsg(pScreen->myNum, X_WARNING,
		       "[dri] Some DRI features disabled because of version "
		       "mismatch.\n"
		       "[dri] radeon.o kernel module version is %d.%d.%d but "
		       "1.3.1 or later is preferred.\n",
		       version->version_major,
		       version->version_minor,
		       version->version_patchlevel);
	}
	psav->drmMinor = version->version_minor;
	drmFreeVersion(version);
    }
#endif

#if !defined(PCIGART_ENABLED)
				/* Initialize AGP */
    if (!psav->IsPCI && !SAVAGEDRIAgpInit(psav, pScreen)) {
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }

				/* Initialize PCI */
    if (psav->IsPCI) {
	xf86DrvMsg(pScreen->myNum, X_ERROR, "[dri] PCI cards not yet "
		   "supported.  Disabling DRI.\n");
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }
#else
				/* Initialize AGP */
    if (!psav->IsPCI && !SAVAGEDRIAgpInit(psav, pScreen)) {
	psav->IsPCI = TRUE;
	xf86DrvMsg(pScreen->myNum, X_WARNING,
		   "[agp] AGP failed to initialize "
		   "-- falling back to PCI mode.\n");
	xf86DrvMsg(pScreen->myNum, X_WARNING,
		   "[agp] Make sure you have the agpgart kernel module "
		   "loaded.\n");
    }

				/* Initialize PCI */
    if (psav->IsPCI && !SAVAGEDRIPciInit(psav, pScreen)) {
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }
#endif

				/* DRIScreenInit doesn't add all the
				 * common mappings.  Add additional
				 * mappings here.
				 */
    if (!SAVAGEDRIMapInit(psav, pScreen)) {
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }

				/* FIXME: When are these mappings unmapped? */

    if (!SAVAGEInitVisualConfigs(pScreen)) {
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }
    xf86DrvMsg(pScrn->scrnIndex, X_INFO, "[dri] Visual configs initialized\n");

    return TRUE;
}

/* Finish initializing the device-dependent DRI state, and call
 * DRIFinishScreenInit() to complete the device-independent DRI
 * initialization.
 */
Bool SAVAGEDRIFinishScreenInit(ScreenPtr pScreen)
{
    ScrnInfoPtr         pScrn = xf86Screens[pScreen->myNum];
    SavagePtr       psav  = SAVPTR(pScrn);
    SAVAGESAREAPrivPtr  pSAREAPriv;
    SAVAGEDRIPtr        pSAVAGEDRI;

    psav->pDRIInfo->driverSwapMethod = DRI_HIDE_X_CONTEXT;
    /* psav->pDRIInfo->driverSwapMethod = DRI_SERVER_SWAP; */

    /* NOTE: DRIFinishScreenInit must be called before *DRIKernelInit
     * because *DRIKernelInit requires that the hardware lock is held by
     * the X server, and the first time the hardware lock is grabbed is
     * in DRIFinishScreenInit.
     */
    if (!DRIFinishScreenInit(pScreen)) {
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }

    /* Initialize the kernel data structures */
    if (!SAVAGEDRIKernelInit(psav, pScreen)) {
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }

    /* Initialize the vertex buffers list */
    if (!SAVAGEDRIBufInit(psav, pScreen)) {
	SAVAGEDRICloseScreen(pScreen);
	return FALSE;
    }

    /* Initialize IRQ */
    SAVAGEDRIIrqInit(psav, pScreen);

    /* Initialize kernel agp memory manager */
    SAVAGEDRIAgpHeapInit(psav, pScreen);

    /* Initialize and start the CP if required */
    SAVAGEDRICPInit(pScrn);

    /* Initialize the SAREA private data structure */
    pSAREAPriv = (SAVAGESAREAPrivPtr)DRIGetSAREAPrivate(pScreen);
    memset(pSAREAPriv, 0, sizeof(*pSAREAPriv));

    pSAVAGEDRI                    = (SAVAGEDRIPtr)psav->pDRIInfo->devPrivate;

    pSAVAGEDRI->deviceID          = psav->Chipset;
    pSAVAGEDRI->width             = pScrn->virtualX;
    pSAVAGEDRI->height            = pScrn->virtualY;
    pSAVAGEDRI->depth             = pScrn->depth;
    pSAVAGEDRI->bpp               = pScrn->bitsPerPixel;

    pSAVAGEDRI->IsPCI             = psav->IsPCI;
    pSAVAGEDRI->AGPMode           = psav->agpMode;

    pSAVAGEDRI->frontOffset       = psav->frontOffset;
    pSAVAGEDRI->frontPitch        = psav->frontPitch;
    pSAVAGEDRI->backOffset        = psav->backOffset;
    pSAVAGEDRI->backPitch         = psav->backPitch;
    pSAVAGEDRI->depthOffset       = psav->depthOffset;
    pSAVAGEDRI->depthPitch        = psav->depthPitch;
    pSAVAGEDRI->textureOffset     = psav->textureOffset;
    pSAVAGEDRI->textureSize       = psav->textureSize;
    pSAVAGEDRI->log2TexGran       = psav->log2TexGran;

    pSAVAGEDRI->registerHandle    = psav->registerHandle;
    pSAVAGEDRI->registerSize      = psav->registerSize;

    /* FIXME: we do not support ringbuffer right now
    pSAVAGEDRI->statusHandle      = psav->ringReadPtrHandle;
    pSAVAGEDRI->statusSize        = psav->ringReadMapSize;
    */

    pSAVAGEDRI->agpTexHandle      = psav->agpTexHandle;
    pSAVAGEDRI->agpTexMapSize     = psav->agpTexMapSize;
    pSAVAGEDRI->log2AGPTexGran    = psav->log2AGPTexGran;
    pSAVAGEDRI->agpTexOffset      = psav->agpTexStart;

    pSAVAGEDRI->sarea_priv_offset = sizeof(XF86DRISAREARec);

#ifdef PER_CONTEXT_SAREA
    /* Set per-context SAREA size */
    pSAVAGEDRI->perctx_sarea_size = psav->perctx_sarea_size;
#endif

    /* FIXME: we do not support pageflip right now */
#if 0
    /* Have shadow run only while there is 3d active */
    if (psav->allowPageFlip /* && psav->drmMinor >= 3 */) {
	shadowSetup (pScreen);
	shadowAdd( pScreen, 0, SAVAGEDRIShadowUpdate, 0, 0, 0 );
    } else {
       psav->allowPageFlip = 0;
    }
#endif

    return TRUE;
}
