/* $XFree86$ */
/**************************************************************************

Copyright 1999 ATI Technologies Inc. and Precision Insight, Inc.,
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
 *   Rickard E. Faith <faith@precisioninsight.com>
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */


#include "xf86.h"
#include "xf86_OSproc.h"
#include "xf86_ansic.h"
#include "xf86Priv.h"

#include "xf86PciInfo.h"
#include "xf86Pci.h"
#define PSZ 8
#include "cfb.h"
#undef PSZ
#include "cfb16.h"
#include "cfb32.h"

#include "miline.h"

#include "GL/glxtokens.h"

#include "r128.h"
#include "r128_dri.h"
#include "r128_dripriv.h"

static char R128KernelDriverName[] = "r128";
static char R128ClientDriverName[] = "r128";

static Bool R128InitVisualConfigs(ScreenPtr pScreen);
static Bool R128CreateContext(ScreenPtr pScreen, VisualPtr visual, 
			      drmContext hwContext, void *pVisualConfigPriv,
			      DRIContextType contextStore);
static void R128DestroyContext(ScreenPtr pScreen, drmContext hwContext,
			       DRIContextType contextStore);
static void R128DRISwapContext(ScreenPtr pScreen, DRISyncType syncType, 
			       DRIContextType readContextType, 
			       void *readContextStore,
			       DRIContextType writeContextType, 
			       void *writeContextStore);
static void R128DRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index);
static void R128DRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
			       RegionPtr prgnSrc, CARD32 index);

static Bool R128InitVisualConfigs(ScreenPtr pScreen)
{
    ScrnInfoPtr       pScrn            = xf86Screens[pScreen->myNum];
    R128Ptr           pR128            = R128PTR(pScrn);
    int               numConfigs       = 0;
    __GLXvisualConfig *pConfigs        = 0;
    R128ConfigPrivPtr pR128Configs     = 0;
    R128ConfigPrivPtr *pR128ConfigPtrs = 0;
    int               i;
    
    switch (pScrn->bitsPerPixel) {
    case 8:
    case 24:
    case 32:
	break;
    case 16:
#if 0
	numConfigs = 4;
#else
	numConfigs = 1;
#endif
	
	if (!(pConfigs = (__GLXvisualConfig*)xnfcalloc(
	    sizeof(__GLXvisualConfig),
	    numConfigs))) {
	    return FALSE;
	}
	if (!(pR128Configs = (R128ConfigPrivPtr)xnfcalloc(
	    sizeof(R128ConfigPrivRec),
	    numConfigs))) {
	    xfree(pConfigs);
	    return FALSE;
	}
	if (!(pR128ConfigPtrs = (R128ConfigPrivPtr*)xnfcalloc(
	    sizeof(R128ConfigPrivPtr),
	    numConfigs))) {
	    xfree(pConfigs);
	    xfree(pR128Configs);
	    return FALSE;
	}
	for (i=0; i<numConfigs; i++) 
	    pR128ConfigPtrs[i] = &pR128Configs[i];
	
	pConfigs[0].vid              = -1;
	pConfigs[0].class            = -1;
	pConfigs[0].rgba             = TRUE;
	pConfigs[0].redSize          = 5;
	pConfigs[0].greenSize        = 6;
	pConfigs[0].blueSize         = 5;
	pConfigs[0].redMask          = 0x0000F800;
	pConfigs[0].greenMask        = 0x000007E0;
	pConfigs[0].blueMask         = 0x0000001F;
	pConfigs[0].alphaMask        = 0;
	pConfigs[0].accumRedSize     = 0;
	pConfigs[0].accumGreenSize   = 0;
	pConfigs[0].accumBlueSize    = 0;
	pConfigs[0].accumAlphaSize   = 0;
	pConfigs[0].doubleBuffer     = TRUE;
	pConfigs[0].stereo           = FALSE;
	pConfigs[0].bufferSize       = 16;
	pConfigs[0].depthSize        = 16;
	pConfigs[0].stencilSize      = 8;
	pConfigs[0].auxBuffers       = 0;
	pConfigs[0].level            = 0;
	pConfigs[0].visualRating     = 0;
	pConfigs[0].transparentPixel = 0;
	pConfigs[0].transparentRed   = 0;
	pConfigs[0].transparentGreen = 0;
	pConfigs[0].transparentBlue  = 0;
	pConfigs[0].transparentAlpha = 0;
	pConfigs[0].transparentIndex = 0;
	break;
    }
    
    pR128->numVisualConfigs   = numConfigs;
    pR128->pVisualConfigs     = pConfigs;
    pR128->pVisualConfigsPriv = pR128Configs;
    GlxSetVisualConfigs(numConfigs, pConfigs, (void**)pR128ConfigPtrs);
    return TRUE;
}

Bool R128DRIScreenInit(ScreenPtr pScreen)
{
    ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
    R128Ptr pR128 = R128PTR(pScrn);
    DRIInfoPtr pDRIInfo;
    R128DRIPtr pR128DRI;
    
    pDRIInfo = DRICreateInfoRec();
    if (!pDRIInfo) return FALSE;
    pR128->pDRIInfo = pDRIInfo;
    
    pDRIInfo->drmDriverName = R128KernelDriverName;
    pDRIInfo->clientDriverName = R128ClientDriverName;
    pDRIInfo->busIdString = xalloc(64);
    sprintf(pDRIInfo->busIdString, "PCI:%d:%d:%d",
	    ((pciConfigPtr)pR128->PciInfo->thisCard)->busnum,
	    ((pciConfigPtr)pR128->PciInfo->thisCard)->devnum,
	    ((pciConfigPtr)pR128->PciInfo->thisCard)->funcnum);
    pDRIInfo->ddxDriverMajorVersion = 0;
    pDRIInfo->ddxDriverMinorVersion = 1;
    pDRIInfo->ddxDriverPatchVersion = 0;
    pDRIInfo->frameBufferPhysicalAddress = pR128->LinearAddr;
    pDRIInfo->frameBufferSize = pR128->FbMapSize;
    pDRIInfo->frameBufferStride = pR128->stride;
    pDRIInfo->ddxDrawableTableEntry = R128_MAX_DRAWABLES;
    
    if (SAREA_MAX_DRAWABLES < R128_MAX_DRAWABLES)
	pDRIInfo->maxDrawableTableEntry = SAREA_MAX_DRAWABLES;
    else
	pDRIInfo->maxDrawableTableEntry = R128_MAX_DRAWABLES;
    
#ifdef NOT_DONE
    /* FIXME need to extend DRI protocol to pass this size back to client 
     * for SAREA mapping that includes a device private record
     */
    pDRIInfo->SAREASize = 
	((sizeof(XF86DRISAREARec) + 0xfff) & 0x1000); /* round to page */
    /* + shared memory device private rec */
#else
    /* For now the mapping works by using a fixed size defined
     * in the SAREA header
     */
    if (sizeof(XF86DRISAREARec)+sizeof(R128SAREAPriv)>SAREA_MAX) {
	ErrorF("Data does not fit in SAREA\n");
	return FALSE;
    }
    pDRIInfo->SAREASize = SAREA_MAX;
#endif
    
    if (!(pR128DRI = (R128DRIPtr)xnfcalloc(sizeof(R128DRIRec),1))) {
	DRIDestroyInfoRec(pR128->pDRIInfo);
	pR128->pDRIInfo=0;
	return FALSE;
    }
    pDRIInfo->devPrivate = pR128DRI;
    pDRIInfo->devPrivateSize = sizeof(R128DRIRec);
    pDRIInfo->contextSize = sizeof(R128DRIContextRec);
    
    pDRIInfo->CreateContext = R128CreateContext;
    pDRIInfo->DestroyContext = R128DestroyContext;
    pDRIInfo->SwapContext = R128DRISwapContext;
    pDRIInfo->InitBuffers = R128DRIInitBuffers;
    pDRIInfo->MoveBuffers = R128DRIMoveBuffers;
    pDRIInfo->bufferRequests = DRI_ALL_WINDOWS;
    
    if (!DRIScreenInit(pScreen, pDRIInfo, &pR128->drmSubFD)) {
	xfree(pDRIInfo->devPrivate);
	pDRIInfo->devPrivate=0;
	DRIDestroyInfoRec(pR128->pDRIInfo);
	pR128->pDRIInfo=0;
	return FALSE;
    }
    
    pR128DRI->regsSize=R128IOMAPSIZE;
    if (drmAddMap(pR128->drmSubFD, (drmHandle)pR128->MMIOAddr, 
		  pR128DRI->regsSize, DRM_REGISTERS, 0, &pR128DRI->regs)<0) {
	DRICloseScreen(pScreen);
	return FALSE;
    }
    xf86DrvMsg(pScreen->myNum, X_INFO, "[drm] Registers = 0x%08lx\n",
	       pR128DRI->regs);
    
    if (!(R128InitVisualConfigs(pScreen))) {
	DRICloseScreen(pScreen);
	return FALSE;
    }
    xf86DrvMsg(pScrn->scrnIndex, X_INFO, "visual configs initialized\n" );
    
    return TRUE;
}

void R128DRICloseScreen(ScreenPtr pScreen)
{
    ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
    R128Ptr pR128 = R128PTR(pScrn);
    
    DRICloseScreen(pScreen);
    
    if (pR128->pDRIInfo) {
	if (pR128->pDRIInfo->devPrivate) {
	    xfree(pR128->pDRIInfo->devPrivate);
	    pR128->pDRIInfo->devPrivate=0;
	}
	DRIDestroyInfoRec(pR128->pDRIInfo);
	pR128->pDRIInfo=0;
    }
    if (pR128->pVisualConfigs) xfree(pR128->pVisualConfigs);
    if (pR128->pVisualConfigsPriv) xfree(pR128->pVisualConfigsPriv);
}

static Bool R128CreateContext(ScreenPtr pScreen, VisualPtr visual, 
			      drmContext hwContext, void *pVisualConfigPriv,
			      DRIContextType contextStore)
{
    ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
    R128Ptr pR128 = R128PTR(pScrn);
    R128ConfigPrivPtr pR128Config = (R128ConfigPrivPtr)pVisualConfigPriv;
    R128DRIContextPtr ctx;
    
    ctx=(R128DRIContextPtr)contextStore;
    return TRUE;
}

static void R128DestroyContext(ScreenPtr pScreen, drmContext hwContext, 
			       DRIContextType contextStore)
{
    R128DRIContextPtr ctx;
    ctx=(R128DRIContextPtr)contextStore;
}

Bool R128DRIFinishScreenInit(ScreenPtr pScreen)
{
    ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
    R128Ptr pR128 = R128PTR(pScrn);
    R128DRIPtr pR128DRI;
    int size;
    
    pR128->pDRIInfo->driverSwapMethod = DRI_HIDE_X_CONTEXT;
    /* pR128->pDRIInfo->driverSwapMethod = DRI_SERVER_SWAP; */
    
    pR128DRI=(R128DRIPtr)pR128->pDRIInfo->devPrivate;
    pR128DRI->deviceID=pR128->PciInfo->chipType;
    pR128DRI->width=pScrn->virtualX;
    pR128DRI->height=pScrn->virtualY;
    pR128DRI->mem=pScrn->videoRam*1024;
    pR128DRI->cpp=pR128->cpp;
    pR128DRI->stride=pR128->stride;
#ifdef PROP_3DFX
    R128FillPrivateDRI(pR128, pR128DRI);
#endif
    pR128DRI->textureOffset=pR128->texOffset;
    pR128DRI->textureSize=pR128->texSize;
    pR128DRI->fbOffset=pR128->fbOffset;
    pR128DRI->backOffset=pR128->backOffset=(pR128->lowMemLoc+4095)&~0xFFF;
    size=2*pScrn->virtualX*pScrn->virtualY;
    pR128DRI->depthOffset=pR128->depthOffset
	=(pR128DRI->backOffset+size+4095)&~0xFFF;
    
    return DRIFinishScreenInit(pScreen);
}

static void R128DRISwapContext(ScreenPtr pScreen, DRISyncType syncType, 
			       DRIContextType oldContextType, void *oldContext,
			       DRIContextType newContextType, void *newContext)
{
    if ((syncType==DRI_3D_SYNC) && (oldContextType==DRI_2D_CONTEXT) &&
	(newContextType==DRI_2D_CONTEXT)) { /* Entering from Wakeup */
	R128SwapContextPrivate(pScreen);
    }
    if ((syncType==DRI_2D_SYNC) && (oldContextType==DRI_NO_CONTEXT) &&
	(newContextType==DRI_2D_CONTEXT)) { /* Exiting from Block Handler */
	R128LostContext(pScreen);
    }
}

static void R128DRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index)
{
    ScreenPtr pScreen = pWin->drawable.pScreen;
    ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
    R128Ptr pR128 = R128PTR(pScrn);
    BoxPtr pbox;
    int nbox;
    
    /* It looks nicer if these start out black */
    pbox = REGION_RECTS(prgn);
    nbox = REGION_NUM_RECTS(prgn);
    
    R128SetupForSolidFill(pScrn, 0, GXcopy, -1);
    while (nbox--) {
	R128SelectBuffer(pR128, R128_BACK);
	R128SubsequentSolidFillRect(pScrn, pbox->x1, pbox->y1, 
				    pbox->x2-pbox->x1, pbox->y2-pbox->y1);
	R128SelectBuffer(pR128, R128_DEPTH);
	R128SubsequentSolidFillRect(pScrn, pbox->x1, pbox->y1, 
				    pbox->x2-pbox->x1, pbox->y2-pbox->y1);
	pbox++;
    }
    R128SelectBuffer(pR128, R128_FRONT);
    
    pR128->AccelInfoRec->NeedToSync = TRUE;
}

/*
  This routine is a modified form of XAADoBitBlt with the calls to
  ScreenToScreenBitBlt built in. My routine has the prgnSrc as source
  instead of destination. My origin is upside down so the ydir cases
  are reversed.
*/
static void R128DRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
			       RegionPtr prgnSrc, CARD32 index)
{
    ScreenPtr pScreen = pParent->drawable.pScreen;
    ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
    R128Ptr pR128 = R128PTR(pScrn);
    int nbox;
    BoxPtr pbox, pboxTmp, pboxNext, pboxBase, pboxNew1, pboxNew2;
    DDXPointPtr pptTmp, pptNew1, pptNew2;
    int xdir, ydir;
    int dx, dy, w, h;
    DDXPointPtr pptSrc;
    
    pbox = REGION_RECTS(prgnSrc);
    nbox = REGION_NUM_RECTS(prgnSrc);
    pboxNew1 = 0;
    pptNew1 = 0;
    pboxNew2 = 0;
    pboxNew2 = 0;
    pptSrc = &ptOldOrg;
    
    dx = pParent->drawable.x - ptOldOrg.x;
    dy = pParent->drawable.y - ptOldOrg.y;
    
    /* If the copy will overlap in Y, reverse the order */
    if (dy>0) {
	ydir = -1;
	
	if (nbox>1) {
	    /* Keep ordering in each band, reverse order of bands */
	    pboxNew1 = (BoxPtr)ALLOCATE_LOCAL(sizeof(BoxRec)*nbox);
	    if (!pboxNew1) return;
	    pptNew1 = (DDXPointPtr)ALLOCATE_LOCAL(sizeof(DDXPointRec)*nbox);
	    if (!pptNew1) {
		DEALLOCATE_LOCAL(pboxNew1);
		return;
	    }
	    pboxBase = pboxNext = pbox+nbox-1;
	    while (pboxBase >= pbox) {
		while ((pboxNext >= pbox) && (pboxBase->y1 == pboxNext->y1))
		    pboxNext--;
		pboxTmp = pboxNext+1;
		pptTmp = pptSrc + (pboxTmp - pbox);
		while (pboxTmp <= pboxBase) {
		    *pboxNew1++ = *pboxTmp++;
		    *pptNew1++ = *pptTmp++;
		}
		pboxBase = pboxNext;
	    }
	    pboxNew1 -= nbox;
	    pbox = pboxNew1;
	    pptNew1 -= nbox;
	    pptSrc = pptNew1;
	}
    } else {
	/* No changes required */
	ydir = 1;
    }
    
    /* If the regions will overlap in X, reverse the order */
    if (dx>0) {
	xdir = -1;
	
	if (nbox > 1) {
	    /*reverse orderof rects in each band */
	    pboxNew2 = (BoxPtr)ALLOCATE_LOCAL(sizeof(BoxRec)*nbox);
	    pptNew2 = (DDXPointPtr)ALLOCATE_LOCAL(sizeof(DDXPointRec)*nbox);
	    if (!pboxNew2 || !pptNew2) {
		if (pptNew2) DEALLOCATE_LOCAL(pptNew2);
		if (pboxNew2) DEALLOCATE_LOCAL(pboxNew2);
		if (pboxNew1) {
		    DEALLOCATE_LOCAL(pptNew1);
		    DEALLOCATE_LOCAL(pboxNew1);
		}
		return;
	    }
	    pboxBase = pboxNext = pbox;
	    while (pboxBase < pbox+nbox) {
		while ((pboxNext < pbox+nbox)
		       && (pboxNext->y1 == pboxBase->y1))
		    pboxNext++;
		pboxTmp = pboxNext;
		pptTmp = pptSrc + (pboxTmp - pbox);
		while (pboxTmp != pboxBase) {
		    *pboxNew2++ = *--pboxTmp;
		    *pptNew2++ = *--pptTmp;
		}
		pboxBase = pboxNext;
	    }
	    pboxNew2 -= nbox;
	    pbox = pboxNew2;
	    pptNew2 -= nbox;
	    pptSrc = pptNew2;
	}
    } else {
	/* No changes are needed */
	xdir = 1;
    }
    
    R128SetupForScreenToScreenCopy(pScrn, xdir, ydir, GXcopy, -1, -1);
    while (nbox--) {
	w=pbox->x2-pbox->x1+1;
	h=pbox->y2-pbox->y1+1;
	R128SelectBuffer(pR128, R128_BACK);
	R128SubsequentScreenToScreenCopy(pScrn, pbox->x1, pbox->y1, 
					 pbox->x1+dx, pbox->y1+dy, w, h);
	R128SelectBuffer(pR128, R128_DEPTH);
	R128SubsequentScreenToScreenCopy(pScrn, pbox->x1, pbox->y1, 
					 pbox->x1+dx, pbox->y1+dy, w, h);
	pbox++;
    }
    R128SelectBuffer(pR128, R128_FRONT);
    
    if (pboxNew2) {
	DEALLOCATE_LOCAL(pptNew2);
	DEALLOCATE_LOCAL(pboxNew2);
    }
    if (pboxNew1) {
	DEALLOCATE_LOCAL(pptNew1);
	DEALLOCATE_LOCAL(pboxNew1);
    }
    
    pR128->AccelInfoRec->NeedToSync = TRUE;
}
