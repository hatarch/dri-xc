/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/mga/mga_dri.c,v 1.3 1999/09/27 06:29:57 dawes Exp $ */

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

#include "mga.h"
#include "mga_dri.h"
#include "mga_dripriv.h"

static char MGAKernelDriverName[] = "mga";
static char MGAClientDriverName[] = "mga";

static Bool MGAInitVisualConfigs(ScreenPtr pScreen);
static Bool MGACreateContext(ScreenPtr pScreen, VisualPtr visual, 
			      drmContext hwContext, void *pVisualConfigPriv,
			      DRIContextType contextStore);
static void MGADestroyContext(ScreenPtr pScreen, drmContext hwContext,
			       DRIContextType contextStore);
static void MGADRISwapContext(ScreenPtr pScreen, DRISyncType syncType, 
			       DRIContextType readContextType, 
			       void *readContextStore,
			       DRIContextType writeContextType, 
			       void *writeContextStore);
static void MGADRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index);
static void MGADRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
			       RegionPtr prgnSrc, CARD32 index);

static Bool
MGAInitVisualConfigs(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);
  int numConfigs = 0;
  __GLXvisualConfig *pConfigs = 0;
  MGAConfigPrivPtr pMGAConfigs = 0;
  MGAConfigPrivPtr *pMGAConfigPtrs = 0;
  int i;

  switch (pScrn->bitsPerPixel) {
  case 8:
  case 24:
  case 32:
    break;
  case 16:
    numConfigs = 4;

    if (!(pConfigs = (__GLXvisualConfig*)xnfcalloc(sizeof(__GLXvisualConfig),
						   numConfigs))) {
      return FALSE;
    }
    if (!(pMGAConfigs = (MGAConfigPrivPtr)xnfcalloc(sizeof(MGAConfigPrivRec),
						     numConfigs))) {
      xfree(pConfigs);
      return FALSE;
    }
    if (!(pMGAConfigPtrs = (MGAConfigPrivPtr*)xnfcalloc(sizeof(MGAConfigPrivPtr),
							 numConfigs))) {
      xfree(pConfigs);
      xfree(pMGAConfigs);
      return FALSE;
    }
    for (i=0; i<numConfigs; i++) 
      pMGAConfigPtrs[i] = &pMGAConfigs[i];

    /* config 0: db=FALSE, depth=0
       config 1: db=FALSE, depth=16
       config 2: db=TRUE, depth=0;
       config 3: db=TRUE, depth=16
    */
    pConfigs[0].vid = -1;
    pConfigs[0].class = -1;
    pConfigs[0].rgba = TRUE;
    pConfigs[0].redSize = 8;
    pConfigs[0].greenSize = 8;
    pConfigs[0].blueSize = 8;
    pConfigs[0].redMask =   0x00FF0000;
    pConfigs[0].greenMask = 0x0000FF00;
    pConfigs[0].blueMask =  0x000000FF;
    pConfigs[0].alphaMask = 0;
    pConfigs[0].accumRedSize = 0;
    pConfigs[0].accumGreenSize = 0;
    pConfigs[0].accumBlueSize = 0;
    pConfigs[0].accumAlphaSize = 0;
    pConfigs[0].doubleBuffer = FALSE;
    pConfigs[0].stereo = FALSE;
    pConfigs[0].bufferSize = 16;
    pConfigs[0].depthSize = 0;
    pConfigs[0].stencilSize = 0;
    pConfigs[0].auxBuffers = 0;
    pConfigs[0].level = 0;
    pConfigs[0].visualRating = 0;
    pConfigs[0].transparentPixel = 0;
    pConfigs[0].transparentRed = 0;
    pConfigs[0].transparentGreen = 0;
    pConfigs[0].transparentBlue = 0;
    pConfigs[0].transparentAlpha = 0;
    pConfigs[0].transparentIndex = 0;

    pConfigs[1].vid = -1;
    pConfigs[1].class = -1;
    pConfigs[1].rgba = TRUE;
    pConfigs[1].redSize = 8;
    pConfigs[1].greenSize = 8;
    pConfigs[1].blueSize = 8;
    pConfigs[1].redMask = 0x00FF0000;
    pConfigs[1].greenMask = 0x0000FF00;
    pConfigs[1].blueMask = 0x000000FF;
    pConfigs[1].alphaMask = 0;
    pConfigs[1].accumRedSize = 0;
    pConfigs[1].accumGreenSize = 0;
    pConfigs[1].accumBlueSize = 0;
    pConfigs[1].accumAlphaSize = 0;
    pConfigs[1].doubleBuffer = FALSE;
    pConfigs[1].stereo = FALSE;
    pConfigs[1].bufferSize = 16;
    pConfigs[1].depthSize = 16;
    pConfigs[1].stencilSize = 0;
    pConfigs[1].auxBuffers = 0;
    pConfigs[1].level = 0;
    pConfigs[1].visualRating = 0;
    pConfigs[1].transparentPixel = 0;
    pConfigs[1].transparentRed = 0;
    pConfigs[1].transparentGreen = 0;
    pConfigs[1].transparentBlue = 0;
    pConfigs[1].transparentAlpha = 0;
    pConfigs[1].transparentIndex = 0;

    pConfigs[2].vid = -1;
    pConfigs[2].class = -1;
    pConfigs[2].rgba = TRUE;
    pConfigs[2].redSize = 8;
    pConfigs[2].greenSize = 8;
    pConfigs[2].blueSize = 8;
    pConfigs[2].redMask = 0x00FF0000;
    pConfigs[2].greenMask = 0x0000FF00;
    pConfigs[2].blueMask = 0x000000FF;
    pConfigs[2].alphaMask = 0;
    pConfigs[2].accumRedSize = 0;
    pConfigs[2].accumGreenSize = 0;
    pConfigs[2].accumBlueSize = 0;
    pConfigs[2].accumAlphaSize = 0;
    pConfigs[2].doubleBuffer = TRUE;
    pConfigs[2].stereo = FALSE;
    pConfigs[2].bufferSize = 16;
    pConfigs[2].depthSize = 0;
    pConfigs[2].stencilSize = 0;
    pConfigs[2].auxBuffers = 0;
    pConfigs[2].level = 0;
    pConfigs[2].visualRating = 0;
    pConfigs[2].transparentPixel = 0;
    pConfigs[2].transparentRed = 0;
    pConfigs[2].transparentGreen = 0;
    pConfigs[2].transparentBlue = 0;
    pConfigs[2].transparentAlpha = 0;
    pConfigs[2].transparentIndex = 0;

    pConfigs[3].vid = -1;
    pConfigs[3].class = -1;
    pConfigs[3].rgba = TRUE;
    pConfigs[3].redSize = 8;
    pConfigs[3].greenSize = 8;
    pConfigs[3].blueSize = 8;
    pConfigs[3].redMask = 0x00FF0000;
    pConfigs[3].greenMask = 0x0000FF00;
    pConfigs[3].blueMask = 0x000000FF;
    pConfigs[3].alphaMask = 0;
    pConfigs[3].accumRedSize = 0;
    pConfigs[3].accumGreenSize = 0;
    pConfigs[3].accumBlueSize = 0;
    pConfigs[3].accumAlphaSize = 0;
    pConfigs[3].doubleBuffer = TRUE;
    pConfigs[3].stereo = FALSE;
    pConfigs[3].bufferSize = 16;
    pConfigs[3].depthSize = 16;
    pConfigs[3].stencilSize = 0;
    pConfigs[3].auxBuffers = 0;
    pConfigs[3].level = 0;
    pConfigs[3].visualRating = 0;
    pConfigs[3].transparentPixel = 0;
    pConfigs[3].transparentRed = 0;
    pConfigs[3].transparentGreen = 0;
    pConfigs[3].transparentBlue = 0;
    pConfigs[3].transparentAlpha = 0;
    pConfigs[3].transparentIndex = 0;
    break;
  }
  pMGA->numVisualConfigs = numConfigs;
  pMGA->pVisualConfigs = pConfigs;
  pMGA->pVisualConfigsPriv = pMGAConfigs;
  GlxSetVisualConfigs(numConfigs, pConfigs, (void**)pMGAConfigPtrs);
  return TRUE;
}

Bool MGADRIScreenInit(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);
  DRIInfoPtr pDRIInfo;
  MGADRIPtr pMGADRI;

  pDRIInfo = DRICreateInfoRec();
  if (!pDRIInfo) return FALSE;
  pMGA->pDRIInfo = pDRIInfo;

  pDRIInfo->drmDriverName = MGAKernelDriverName;
  pDRIInfo->clientDriverName = MGAClientDriverName;
  pDRIInfo->busIdString = xalloc(64);
  sprintf(pDRIInfo->busIdString, "PCI:%d:%d:%d",
	  ((pciConfigPtr)pMGA->PciInfo->thisCard)->busnum,
	  ((pciConfigPtr)pMGA->PciInfo->thisCard)->devnum,
	  ((pciConfigPtr)pMGA->PciInfo->thisCard)->funcnum);
  pDRIInfo->ddxDriverMajorVersion = 0;
  pDRIInfo->ddxDriverMinorVersion = 1;
  pDRIInfo->ddxDriverPatchVersion = 0;
  pDRIInfo->frameBufferPhysicalAddress = pMGA->LinearAddr;
  pDRIInfo->frameBufferSize = pMGA->FbMapSize;
  pDRIInfo->frameBufferStride = pMGA->stride;
  pDRIInfo->ddxDrawableTableEntry = MGA_MAX_DRAWABLES;

  if (SAREA_MAX_DRAWABLES < MGA_MAX_DRAWABLES)
    pDRIInfo->maxDrawableTableEntry = SAREA_MAX_DRAWABLES;
  else
    pDRIInfo->maxDrawableTableEntry = MGA_MAX_DRAWABLES;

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
  if (sizeof(XF86DRISAREARec)+sizeof(MGASAREAPriv)>SAREA_MAX) {
    ErrorF("Data does not fit in SAREA\n");
    return FALSE;
  }
  pDRIInfo->SAREASize = SAREA_MAX;
#endif

  if (!(pMGADRI = (MGADRIPtr)xnfcalloc(sizeof(MGADRIRec),1))) {
    DRIDestroyInfoRec(pMGA->pDRIInfo);
    pMGA->pDRIInfo=0;
    return FALSE;
  }
  pDRIInfo->devPrivate = pMGADRI;
  pDRIInfo->devPrivateSize = sizeof(MGADRIRec);
  pDRIInfo->contextSize = sizeof(MGADRIContextRec);

  pDRIInfo->CreateContext = MGACreateContext;
  pDRIInfo->DestroyContext = MGADestroyContext;
  pDRIInfo->SwapContext = MGADRISwapContext;
  pDRIInfo->InitBuffers = MGADRIInitBuffers;
  pDRIInfo->MoveBuffers = MGADRIMoveBuffers;
  pDRIInfo->bufferRequests = DRI_ALL_WINDOWS;

  if (!DRIScreenInit(pScreen, pDRIInfo, &pMGA->drmSubFD)) {
    xfree(pDRIInfo->devPrivate);
    pDRIInfo->devPrivate=0;
    DRIDestroyInfoRec(pMGA->pDRIInfo);
    pMGA->pDRIInfo=0;
    return FALSE;
  }

  pMGADRI->regsSize=MGAIOMAPSIZE;
  if (drmAddMap(pMGA->drmSubFD, (drmHandle)pMGA->IOBase, 
		pMGADRI->regsSize, DRM_REGISTERS, 0, &pMGADRI->regs)<0) {
    DRICloseScreen(pScreen);
    return FALSE;
  }
  xf86DrvMsg(pScreen->myNum, X_INFO, "[drm] Registers = 0x%08lx\n",
	     pMGADRI->regs);

  if (drmAddMap(pMGA->drmSubFD, (drmHandle)pMGA->ILOADBase,
		pMGADRI->iloadSize, DRM_REGISTERS, 0, &pMGADRI->iload)<0) {
     DRICloseScreen(pScreen);
     return FALSE;
  }
  xf86DrvMsg(pScreen->myNum, X_INFO, "[drm] ILOAD = 0x%08lx\n",
	     pMGADRI->iload);
		

  if (!(MGAInitVisualConfigs(pScreen))) {
    DRICloseScreen(pScreen);
    return FALSE;
  }
  xf86DrvMsg(pScrn->scrnIndex, X_INFO, "visual configs initialized\n" );

  return TRUE;
}

void
MGADRICloseScreen(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);

  DRICloseScreen(pScreen);

  if (pMGA->pDRIInfo) {
    if (pMGA->pDRIInfo->devPrivate) {
      xfree(pMGA->pDRIInfo->devPrivate);
      pMGA->pDRIInfo->devPrivate=0;
    }
    DRIDestroyInfoRec(pMGA->pDRIInfo);
    pMGA->pDRIInfo=0;
  }
  if (pMGA->pVisualConfigs) xfree(pMGA->pVisualConfigs);
  if (pMGA->pVisualConfigsPriv) xfree(pMGA->pVisualConfigsPriv);
}

static Bool
MGACreateContext(ScreenPtr pScreen, VisualPtr visual, 
		  drmContext hwContext, void *pVisualConfigPriv,
		  DRIContextType contextStore)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);
  MGAConfigPrivPtr pMGAConfig = (MGAConfigPrivPtr)pVisualConfigPriv;
  MGADRIContextPtr ctx;

  ctx=(MGADRIContextPtr)contextStore;
  return TRUE;
}

static void
MGADestroyContext(ScreenPtr pScreen, drmContext hwContext, 
		   DRIContextType contextStore)
{
  MGADRIContextPtr ctx;
  ctx=(MGADRIContextPtr)contextStore;
}

Bool
MGADRIFinishScreenInit(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);
  MGADRIPtr pMGADRI;
  int size;

  pMGA->pDRIInfo->driverSwapMethod = DRI_HIDE_X_CONTEXT;
  /* pMGA->pDRIInfo->driverSwapMethod = DRI_SERVER_SWAP; */

  pMGADRI=(MGADRIPtr)pMGA->pDRIInfo->devPrivate;
  pMGADRI->deviceID=pMGA->PciInfo->chipType;
  pMGADRI->width=pScrn->virtualX;
  pMGADRI->height=pScrn->virtualY;
  pMGADRI->mem=pScrn->videoRam*1024;
  pMGADRI->cpp=pMGA->cpp;
  pMGADRI->stride=pMGA->stride;
#ifdef PROP_3DFX
  MGAFillPrivateDRI(pMGA, pMGADRI);
#endif
  pMGADRI->textureOffset=pMGA->texOffset;
  pMGADRI->textureSize=pMGA->texSize;
  pMGADRI->fbOffset=pMGA->fbOffset;
  pMGADRI->backOffset=pMGA->backOffset=(pMGA->lowMemLoc+4095)&~0xFFF;
  size=2*pScrn->virtualX*pScrn->virtualY;
  pMGADRI->depthOffset=pMGA->depthOffset=(pMGADRI->backOffset+size+4095)&~0xFFF;

  return DRIFinishScreenInit(pScreen);
}

static void
MGADRISwapContext(ScreenPtr pScreen, DRISyncType syncType, 
		   DRIContextType oldContextType, void *oldContext,
		   DRIContextType newContextType, void *newContext)
{
  if ((syncType==DRI_3D_SYNC) && (oldContextType==DRI_2D_CONTEXT) &&
      (newContextType==DRI_2D_CONTEXT)) { /* Entering from Wakeup */
    MGASwapContextPrivate(pScreen);
  }
  if ((syncType==DRI_2D_SYNC) && (oldContextType==DRI_NO_CONTEXT) &&
      (newContextType==DRI_2D_CONTEXT)) { /* Exiting from Block Handler */
    MGALostContext(pScreen);
  }
}

static void
MGADRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index)
{
  ScreenPtr pScreen = pWin->drawable.pScreen;
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);
  BoxPtr pbox;
  int nbox;

  /* It looks nicer if these start out black */
  pbox = REGION_RECTS(prgn);
  nbox = REGION_NUM_RECTS(prgn);

  MGASetupForSolidFill(pScrn, 0, GXcopy, -1);
  while (nbox--) {
    MGASelectBuffer(pMGA, MGA_BACK);
    MGASubsequentSolidFillRect(pScrn, pbox->x1, pbox->y1, 
				pbox->x2-pbox->x1, pbox->y2-pbox->y1);
    MGASelectBuffer(pMGA, MGA_DEPTH);
    MGASubsequentSolidFillRect(pScrn, pbox->x1, pbox->y1, 
				pbox->x2-pbox->x1, pbox->y2-pbox->y1);
    pbox++;
  }
  MGASelectBuffer(pMGA, MGA_FRONT);

  pMGA->AccelInfoRec->NeedToSync = TRUE;
}

/*
  This routine is a modified form of XAADoBitBlt with the calls to
  ScreenToScreenBitBlt built in. My routine has the prgnSrc as source
  instead of destination. My origin is upside down so the ydir cases
  are reversed.
*/
static void
MGADRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
		   RegionPtr prgnSrc, CARD32 index)
{
  ScreenPtr pScreen = pParent->drawable.pScreen;
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);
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
	while ((pboxNext < pbox+nbox) && (pboxNext->y1 == pboxBase->y1))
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

  MGASetupForScreenToScreenCopy(pScrn, xdir, ydir, GXcopy, -1, -1);
  while (nbox--) {
    w=pbox->x2-pbox->x1+1;
    h=pbox->y2-pbox->y1+1;
    MGASelectBuffer(pMGA, MGA_BACK);
    MGASubsequentScreenToScreenCopy(pScrn, pbox->x1, pbox->y1, 
				     pbox->x1+dx, pbox->y1+dy, w, h);
    MGASelectBuffer(pMGA, MGA_DEPTH);
    MGASubsequentScreenToScreenCopy(pScrn, pbox->x1, pbox->y1, 
				     pbox->x1+dx, pbox->y1+dy, w, h);
    pbox++;
  }
  MGASelectBuffer(pMGA, MGA_FRONT);

  if (pboxNew2) {
    DEALLOCATE_LOCAL(pptNew2);
    DEALLOCATE_LOCAL(pboxNew2);
  }
  if (pboxNew1) {
    DEALLOCATE_LOCAL(pptNew1);
    DEALLOCATE_LOCAL(pboxNew1);
  }

  pMGA->AccelInfoRec->NeedToSync = TRUE;
}
