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

#include "mga_bios.h"
#include "mga_reg.h"
#include "mga.h"
#include "mga_macros.h"
#include "mga_dri.h"
#include "mga_dripriv.h"
#include "mga_wrap.h"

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
extern void Mga8DRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index);
extern void Mga8DRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
			       RegionPtr prgnSrc, CARD32 index);
extern void Mga16DRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index);
extern void Mga16DRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
			       RegionPtr prgnSrc, CARD32 index);
extern void Mga24DRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index);
extern void Mga24DRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
			       RegionPtr prgnSrc, CARD32 index);
extern void Mga32DRIInitBuffers(WindowPtr pWin, RegionPtr prgn, CARD32 index);
extern void Mga32DRIMoveBuffers(WindowPtr pParent, DDXPointRec ptOldOrg, 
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

static unsigned int mylog2(unsigned int n)
{
   unsigned int log2 = 0;
   while (n>1) n >>= 1, log2++;
   return log2;
}


Bool MGADRIScreenInit(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMGA = MGAPTR(pScrn);
  DRIInfoPtr pDRIInfo;
  MGADRIPtr pMGADRI;
  MGADRIServerPrivatePtr pMGADRIServer;
  int bufs, size;
   int prim_size;
   int init_offset;
   int i;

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
  pDRIInfo->frameBufferPhysicalAddress = pMGA->FbAddress;
  pDRIInfo->frameBufferSize = pMGA->FbMapSize;
  pDRIInfo->frameBufferStride = pScrn->displayWidth*(pScrn->bitsPerPixel/8);
  pDRIInfo->ddxDrawableTableEntry = MGA_MAX_DRAWABLES;

  MGADRIWrapFunctions( pScreen, pDRIInfo );

  if (SAREA_MAX_DRAWABLES < MGA_MAX_DRAWABLES)
    pDRIInfo->maxDrawableTableEntry = SAREA_MAX_DRAWABLES;
  else
    pDRIInfo->maxDrawableTableEntry = MGA_MAX_DRAWABLES;

  /* For now the mapping works by using a fixed size defined
   * in the SAREA header
   */
  if (sizeof(XF86DRISAREARec)+sizeof(drm_mga_sarea_t)>SAREA_MAX) {
    ErrorF("Data does not fit in SAREA\n");
    return FALSE;
  }
  pDRIInfo->SAREASize = SAREA_MAX;

  if (!(pMGADRI = (MGADRIPtr)xnfcalloc(sizeof(MGADRIRec),1))) {
    DRIDestroyInfoRec(pMGA->pDRIInfo);
    pMGA->pDRIInfo=0;
    ErrorF("Failed to allocate memory for private record \n");
    return FALSE;
  }
   if (!(pMGADRIServer = (MGADRIServerPrivatePtr)
	 xnfcalloc(sizeof(MGADRIServerPrivate),1))) {
    xfree(pMGADRI);
    DRIDestroyInfoRec(pMGA->pDRIInfo);
    pMGA->pDRIInfo=0;
    ErrorF("Failed to allocate memory for private record \n");
    return FALSE;
  }

  pDRIInfo->devPrivate = pMGADRI;
  pMGA->DRIServerInfo = pMGADRIServer;
  pDRIInfo->devPrivateSize = sizeof(MGADRIRec);
  pDRIInfo->contextSize = sizeof(MGADRIContextRec);

  pDRIInfo->CreateContext = MGACreateContext;
  pDRIInfo->DestroyContext = MGADestroyContext;
  pDRIInfo->SwapContext = MGADRISwapContext;
  
  switch( pScrn->bitsPerPixel ) {
   case 8:
       pDRIInfo->InitBuffers = Mga8DRIInitBuffers;
       pDRIInfo->MoveBuffers = Mga8DRIMoveBuffers;
   case 16:
       pDRIInfo->InitBuffers = Mga16DRIInitBuffers;
       pDRIInfo->MoveBuffers = Mga16DRIMoveBuffers;
   case 24:
       pDRIInfo->InitBuffers = Mga24DRIInitBuffers;
       pDRIInfo->MoveBuffers = Mga24DRIMoveBuffers;
   case 32:
       pDRIInfo->InitBuffers = Mga32DRIInitBuffers;
       pDRIInfo->MoveBuffers = Mga32DRIMoveBuffers;
  }
   
  pDRIInfo->bufferRequests = DRI_ALL_WINDOWS;

  if (!DRIScreenInit(pScreen, pDRIInfo, &pMGA->drmSubFD)) {
    xfree(pMGADRIServer);
    pMGA->DRIServerInfo = 0;
    xfree(pDRIInfo->devPrivate);
    pDRIInfo->devPrivate = 0;
    DRIDestroyInfoRec(pMGA->pDRIInfo);
    pMGA->pDRIInfo = 0;
    ErrorF("DRIScreenInit Failed\n");
    return FALSE;
  }

  pMGADRIServer->regsSize = MGAIOMAPSIZE;
  if (drmAddMap(pMGA->drmSubFD, (drmHandle)pMGA->IOAddress, 
		pMGADRIServer->regsSize, DRM_REGISTERS, 0, 
		&pMGADRIServer->regs)<0) {
    DRICloseScreen(pScreen);
    ErrorF("drmAddMap failed Register MMIO region\n");
    return FALSE;
  }
  xf86DrvMsg(pScreen->myNum, X_INFO, "[drm] Registers = 0x%08lx\n",
	     pMGADRIServer->regs);
   
  /* Agp Support */
  pMGADRIServer->agpAcquired = FALSE;
  pMGADRIServer->agpHandle = 0;
  pMGADRIServer->agpSizep = 0;
  pMGADRIServer->agp_map = 0;
   
  if(drmAgpAcquire(pMGA->drmSubFD) < 0) {
     DRICloseScreen(pScreen);
     ErrorF("drmAgpAcquire failed\n");
     return FALSE;
  }
  pMGADRIServer->agpAcquired = TRUE;

  pMGADRIServer->warp_ucode_size = mgaGetMicrocodeSize(pScreen);
   if(pMGADRIServer->warp_ucode_size == 0) {
      ErrorF("microcodeSize is zero\n");
      DRICloseScreen(pScreen);
      return FALSE;
   }
   
  pMGADRIServer->agpMode = drmAgpGetMode(pMGA->drmSubFD);
  /* Default to 1X agp mode */
  pMGADRIServer->agpMode &= ~0x00000002;
  if (drmAgpEnable(pMGA->drmSubFD, pMGADRIServer->agpMode) < 0) {
    ErrorF("drmAgpEnable failed\n");
    DRICloseScreen(pScreen);
    return FALSE;
  }
  ErrorF("drmAgpEnabled succeeded\n");

  prim_size = 65536;
  init_offset = ((prim_size + pMGADRIServer->warp_ucode_size + 
		  4096 - 1) / 4096) * 4096;
   
  pMGADRIServer->agpSizep = init_offset;
  pMGADRI->agpSize = (drmAgpSize(pMGA->drmSubFD)) - init_offset;

  pMGADRIServer->agpBase = (drmAddress) drmAgpBase(pMGA->drmSubFD);
  if (drmAddMap(pMGA->drmSubFD, 0,
		init_offset, DRM_AGP, 0, 
		&pMGADRIServer->agp_private) < 0) {
    DRICloseScreen(pScreen);
    ErrorF("drmAddMap failed on AGP aperture\n");
    return FALSE;
  }
   
  if (drmMap(pMGA->drmSubFD, (drmHandle)pMGADRIServer->agp_private,
	     init_offset, 
	     (drmAddressPtr)&pMGADRIServer->agp_map) < -1) {
    DRICloseScreen(pScreen);
    ErrorF("drmMap failed on AGP aperture\n");
    return FALSE;
  }
   
  /* Now allocate and bind a default of 8 megs */

  pMGADRIServer->agpHandle = drmAgpAlloc(pMGA->drmSubFD, 0x00800000, 0, 0);
  if(pMGADRIServer->agpHandle == 0) {
    ErrorF("drmAgpAlloc failed\n");
    DRICloseScreen(pScreen);
    return FALSE;
  }
  if(drmAgpBind(pMGA->drmSubFD, pMGADRIServer->agpHandle, 0) < 0) {
    DRICloseScreen(pScreen);
    ErrorF("drmAgpBind failed\n");
    return FALSE;
  }

  mgaInstallMicrocode(pScreen, prim_size);

   ErrorF("init_offset: %x\n", init_offset);
   ErrorF("pMGADRI->agpSize: %x\n", pMGADRI->agpSize);
	  
  if(drmAddMap(pMGA->drmSubFD, (drmHandle)init_offset,
	       pMGADRI->agpSize, DRM_AGP, 0, 
	       &pMGADRI->agp) < 0) {
     ErrorF("Failed to map public agp area\n");
     DRICloseScreen(pScreen);
     return FALSE;
  }
   ErrorF("Mapped public agp area\n");


   switch(pMGA->Chipset) {
   case PCI_CHIP_MGAG400:
      pMGADRI->chipset = MGA_CARD_TYPE_G400;
      break;
   case PCI_CHIP_MGAG200:
      pMGADRI->chipset = MGA_CARD_TYPE_G200;
      break;
   case PCI_CHIP_MGAG200_PCI:
   default:
      ErrorF("Direct rendering not supported on this card/chipset\n");
      return FALSE;
   }


  pMGADRI->width = pScrn->virtualX;
  pMGADRI->height = pScrn->virtualY;
  pMGADRI->mem = pScrn->videoRam * 1024;
  pMGADRI->cpp = pScrn->bitsPerPixel / 8;
  pMGADRI->frontPitch = pScrn->displayWidth * (pScrn->bitsPerPixel / 8);


  fprintf(stderr, "calc backoffset vY %d dW %d bPP %d\n",
	  pScrn->virtualY, pScrn->displayWidth,
	  pScrn->bitsPerPixel);

  pMGADRI->backOffset = ((pScrn->virtualY+129) * pScrn->displayWidth *
			 (pScrn->bitsPerPixel / 8) + 4095) & ~0xFFF;


  fprintf(stderr, "calced backoffset: 0x%x\n",
	  pMGADRI->backOffset);


  size = 2 * pScrn->virtualX * pScrn->virtualY;
  pMGADRI->depthOffset = (pMGADRI->backOffset + size + 4095) & ~0xFFF;
  pMGADRI->textureOffset = pMGADRI->depthOffset + size;
/*    pMGADRI->depthOffset = (pMGADRI->frontOffset + size/2 + 4095) & ~0xFFF; */

  /*
   * The rest of the framebuffer is for textures except for the
   * memory for the hardware cursor. 
   */
  pMGADRI->textureSize = pMGA->FbUsableSize - pMGADRI->textureOffset;
  pMGADRI->frontOffset = 0; /* pMGA->YDstOrg * (pScrn->bitsPerPixel / 8) */
  pMGADRI->mAccess = pMGA->MAccess;

  i = mylog2(pMGADRI->textureSize / MGA_NR_TEX_REGIONS);
  if (i < MGA_LOG_MIN_TEX_REGION_SIZE)
      i = MGA_LOG_MIN_TEX_REGION_SIZE;
  
  pMGADRI->logTextureGranularity = i;
  pMGADRI->textureSize = (pMGADRI->textureSize >> i) << i; /* truncate */

  ErrorF( "texture granularity: 0x%x size: 0x%x\n", 
	  (1<<i), pMGADRI->textureSize );


  /* Calculate similar constants for AGP texture space
   */
  i = mylog2(pMGADRI->agpSize / MGA_NR_TEX_REGIONS);
  if (i < MGA_LOG_MIN_TEX_REGION_SIZE)
      i = MGA_LOG_MIN_TEX_REGION_SIZE;
  
  pMGADRI->logAgpTextureGranularity = i;
  pMGADRI->agpTextureSize = (pMGADRI->agpSize >> i) << i; 

  ErrorF( "agp texture granularity: 0x%x size: 0x%x\n", 
	  (1<<i), pMGADRI->agpTextureSize );



  /* Here is where we need to do initialization of the dma engine */
     if((bufs = drmAddBufs(pMGA->drmSubFD,
			MGA_DMA_BUF_NR,
			MGA_DMA_BUF_SZ,
			DRM_AGP_BUFFER,
			init_offset)) <= 0) {
    xf86DrvMsg(pScrn->scrnIndex, X_INFO,
	       "[drm] failure adding %d %d byte DMA buffers\n",
	       MGA_DMA_BUF_NR,
	       MGA_DMA_BUF_SZ);
    DRICloseScreen(pScreen);
    return FALSE;
  }
   
  xf86DrvMsg(pScrn->scrnIndex, X_INFO,
	     "[drm] added %d %d byte DMA buffers\n",
	     bufs, MGA_DMA_BUF_SZ);


  if((mgadrmInitDma(pScrn, prim_size)) != TRUE) {
    ErrorF("Failed to initialize dma engine\n");
    DRICloseScreen(pScreen);
    return FALSE;
  }
   
  ErrorF("Initialized Dma Engine\n");
   
  if (!pMGADRIServer->irq) {
    pMGADRIServer->irq = drmGetInterruptFromBusID(pMGA->drmSubFD,
					    ((pciConfigPtr)pMGA->PciInfo
					     ->thisCard)->busnum,
					    ((pciConfigPtr)pMGA->PciInfo
					     ->thisCard)->devnum,
					    ((pciConfigPtr)pMGA->PciInfo
					     ->thisCard)->funcnum);
     drmCtlInstHandler(pMGA->drmSubFD, pMGADRIServer->irq);
  }

  xf86DrvMsg(pScrn->scrnIndex, X_INFO,
	     "[drm] dma control initialized, using IRQ %d\n",
	     pMGADRIServer->irq);
   
   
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
  MGADRIServerPrivatePtr pMGADRIServer = pMGA->DRIServerInfo;

  mgadrmCleanupDma(pScrn);

  if(pMGADRIServer->agp_map) {  
     ErrorF("Unmapped agp region\n");
     drmUnmap(pMGADRIServer->agp_map, pMGADRIServer->agpSizep);
     pMGADRIServer->agp_map = 0;
  }
  if(pMGADRIServer->agpHandle) {
     ErrorF("Freeing agp memory\n");
     drmAgpFree(pMGA->drmSubFD, pMGADRIServer->agpHandle);
     pMGADRIServer->agpHandle = 0;
     pMGADRIServer->agpSizep = 0;
  }
  if(pMGADRIServer->agpAcquired == TRUE) {
     ErrorF("releasing agp module\n");
     drmAgpRelease(pMGA->drmSubFD);
     pMGADRIServer->agpAcquired = FALSE;
  }

  DRICloseScreen(pScreen);

  if (pMGA->pDRIInfo) {
    if (pMGA->pDRIInfo->devPrivate) {
      xfree(pMGA->pDRIInfo->devPrivate);
      pMGA->pDRIInfo->devPrivate = 0;
    }
    DRIDestroyInfoRec(pMGA->pDRIInfo);
    pMGA->pDRIInfo = 0;
  }
  if(pMGA->DRIServerInfo) {
     xfree(pMGA->DRIServerInfo);
     pMGA->DRIServerInfo = 0;
  }
  if (pMGA->pVisualConfigs) {
    xfree(pMGA->pVisualConfigs);
  }
  if (pMGA->pVisualConfigsPriv) { 
    xfree(pMGA->pVisualConfigsPriv);
  }
}

static Bool
MGACreateContext(ScreenPtr pScreen, VisualPtr visual, 
		  drmContext hwContext, void *pVisualConfigPriv,
		  DRIContextType contextStore)
{
  MGADRIContextPtr ctx;

  ctx = (MGADRIContextPtr)contextStore;
  return TRUE;
}

static void
MGADestroyContext(ScreenPtr pScreen, drmContext hwContext, 
		   DRIContextType contextStore)
{
  MGADRIContextPtr ctx;
  ctx = (MGADRIContextPtr)contextStore;
}

Bool
MGADRIFinishScreenInit(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  drm_mga_sarea_t *sPriv = (drm_mga_sarea_t *)DRIGetSAREAPrivate(pScreen);
  MGAPtr pMGA = MGAPTR(pScrn);

  pMGA->pDRIInfo->driverSwapMethod = DRI_HIDE_X_CONTEXT;

  xf86memset( sPriv, 0, sizeof(sPriv) );

  return DRIFinishScreenInit(pScreen);
}

void MGASwapContext(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  MGAPtr pMga = MGAPTR(pScrn);
  MGAFBLayout *pLayout = &pMga->CurrentLayout;

   /* The reason this works is b/c the client handles
    * context switching not the server.
    */

  DRIUnlockLockQueiscent(pScreen);

  pMga->AccelInfoRec->NeedToSync = TRUE;
#if 0
   MGAStormSync(pScreen);
#endif
  WAITFIFO(12);
  OUTREG(MGAREG_MACCESS, pMga->MAccess);
  OUTREG(MGAREG_PITCH, pLayout->displayWidth);
  OUTREG(MGAREG_YDSTORG, pMga->YDstOrg);
  OUTREG(MGAREG_PLNWT, pMga->PlaneMask);
  OUTREG(MGAREG_BCOL, pMga->BgColor);
  OUTREG(MGAREG_FCOL, pMga->FgColor);
  OUTREG(MGAREG_SRCORG, pMga->SrcOrg);
  OUTREG(MGAREG_DSTORG, pMga->DstOrg);
  OUTREG(MGAREG_OPMODE, MGAOPM_DMA_BLIT);
  OUTREG(MGAREG_CXBNDRY, 0xFFFF0000); /* (maxX << 16) | minX */
  OUTREG(MGAREG_YTOP, 0x00000000);    /* minPixelPointer */
  OUTREG(MGAREG_YBOT, 0x007FFFFF);    /* maxPixelPointer */ 
  pMga->AccelFlags &= ~CLIPPER_ON;
}

void MGALostContext(ScreenPtr pScreen)
{
/* This will eventually have to figure out if the
 * dma engine needs to sync to get things going again
 */
#if 0
   ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
   MGAPtr pMga = MGAPTR(pScrn);
   MGAFBLayout *pLayout = &pMga->CurrentLayout;
   
   MGAStormSync(pScreen);
#endif
}

static void
MGADRISwapContext(ScreenPtr pScreen, DRISyncType syncType, 
		   DRIContextType oldContextType, void *oldContext,
		   DRIContextType newContextType, void *newContext)
{
  if ((syncType == DRI_3D_SYNC) && (oldContextType == DRI_2D_CONTEXT) &&
      (newContextType == DRI_2D_CONTEXT)) { /* Entering from Wakeup */
    MGASwapContext(pScreen);
  }
  if ((syncType == DRI_2D_SYNC) && (oldContextType == DRI_NO_CONTEXT) &&
      (newContextType == DRI_2D_CONTEXT)) { /* Exiting from Block Handler */
    MGALostContext(pScreen);
  }
}

void 
MGASelectBuffer(ScrnInfoPtr pScrn, int which)
{
   MGAPtr pMga = MGAPTR(pScrn);
   MGADRIPtr pMGADRI = (MGADRIPtr)pMga->pDRIInfo->devPrivate;

   switch (which) {
   case MGA_BACK:
      OUTREG(MGAREG_DSTORG, pMGADRI->backOffset);
      OUTREG(MGAREG_SRCORG, pMGADRI->backOffset);
      break;
   case MGA_DEPTH:
      OUTREG(MGAREG_DSTORG, pMGADRI->depthOffset);
      OUTREG(MGAREG_SRCORG, pMGADRI->depthOffset);
      break;
   default:
   case MGA_FRONT:
      OUTREG(MGAREG_DSTORG, pMGADRI->frontOffset);
      OUTREG(MGAREG_SRCORG, pMGADRI->frontOffset);
      break;
   }
}
