/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/tdfx/tdfx_dga.c,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#include "xf86.h"
#include "xf86_OSproc.h"
#include "xf86_ansic.h"
#include "dgaproc.h"
#include "xaa.h"
#include "xaalocal.h"

#include "tdfx.h"

static Bool TDFX_OpenFramebuffer(ScrnInfoPtr, char **, unsigned char **, 
				 int *, int *, int *);
static Bool TDFX_SetMode(ScrnInfoPtr, DGAModePtr);
static int  TDFX_GetViewport(ScrnInfoPtr);
static void TDFX_SetViewport(ScrnInfoPtr, int, int, int);
static void TDFX_FillRect(ScrnInfoPtr, int, int, int, int, unsigned long);
static void TDFX_BlitRect(ScrnInfoPtr, int, int, int, int, int, int);
static void TDFX_BlitTransRect(ScrnInfoPtr, int, int, int, int, int, int, 
			       unsigned long);


static
DGAFunctionRec TDFX_DGAFuncs = {
  TDFX_OpenFramebuffer,
  0,
  TDFX_SetMode,
  TDFX_SetViewport,
  TDFX_GetViewport,
  0, /* Sync function must be filled in later */
  TDFX_FillRect,
  TDFX_BlitRect,
  TDFX_BlitTransRect
};

static DGAModePtr
TDFXSetupDGAMode(ScrnInfoPtr pScrn, DGAModePtr modes, int *num, 
		 int bitsPerPixel, int depth, Bool pixmap,
		 unsigned long red, unsigned long green, unsigned long blue,
		 short visualClass) {
  DisplayModePtr firstMode, pMode;
  TDFXPtr pTDFX = TDFXPTR(pScrn);
  DGAModePtr mode, newmodes;
  int Bpp = bitsPerPixel >> 3;

  pMode = firstMode = pScrn->modes;

  do {
    if (!(newmodes = xrealloc(modes, (*num+1)*sizeof(DGAModeRec))))
      break;
    
    modes = newmodes;
    mode = modes+*num;

    mode->mode = pMode;
    mode->flags = DGA_CONCURRENT_ACCESS;

    if (pixmap) mode->flags |= DGA_PIXMAP_AVAILABLE;
    if (!pTDFX->NoAccel)
      mode->flags |= DGA_FILL_RECT | DGA_BLIT_RECT;
    if (pMode->Flags & V_DBLSCAN)
      mode->flags |= DGA_DOUBLESCAN;
    if (pMode->Flags & V_INTERLACE)
      mode->flags |= DGA_INTERLACED;
    mode->byteOrder = pScrn->imageByteOrder;
    mode->depth = depth;
    mode->bitsPerPixel = bitsPerPixel;
    mode->red_mask = red;
    mode->green_mask = green;
    mode->blue_mask = blue;
    mode->visualClass = visualClass;
    mode->viewportWidth = pMode->HDisplay;
    mode->viewportHeight = pMode->VDisplay;
    mode->xViewportStep = 1;
    mode->yViewportStep = 1;
    mode->viewportFlags = DGA_FLIP_RETRACE;
    mode->offset = pTDFX->fbOffset;
    mode->address = pTDFX->FbBase;
    mode->imageWidth=pMode->HDisplay;
    mode->bytesPerScanline = mode->imageWidth*Bpp;
    mode->imageHeight=pTDFX->FbMapSize/mode->bytesPerScanline;
    if (mode->imageHeight>2046) mode->imageHeight=2046;
    mode->pixmapWidth=mode->imageHeight;
    mode->pixmapHeight=mode->viewportHeight;
    mode->maxViewportX = mode->imageWidth - mode->viewportWidth;
    mode->maxViewportY = mode->imageHeight - mode->viewportHeight;

    (*num)++;
    
    pMode = pMode->next;
  } while (pMode != firstMode);

  return modes;
}


Bool
TDFXDGAInit(ScreenPtr pScreen)
{
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  TDFXPtr pTDFX;
  DGAModePtr modes = 0;
  int num = 0;

  pTDFX = TDFXPTR(pScrn);

  /* 8bpp Pseudo Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 8, 8,
			   (pScrn->bitsPerPixel==8),
			   0, 0, 0, PseudoColor);

#if 0
  /* 15bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 15,
			   (pScrn->bitsPerPixel==16),
			   0x7c00, 0x03e0, 0x001f, TrueColor);

  /* 15bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 15,
			   (pScrn->bitsPerPixel==16),
			   0x7c00, 0x03e0, 0x001f, DirectColor);
#endif

  /* 16bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 16,
			   (pScrn->bitsPerPixel==16),
			   0xf800, 0x07e0, 0x001f, TrueColor);

  /* 16bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 15,
			   (pScrn->bitsPerPixel==16),
			   0xf800, 0x07e0, 0x001f, DirectColor);

  /* 24bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 24, 24,
			   (pScrn->bitsPerPixel==24),
			   0xff0000, 0x00ff00, 0x0000ff, TrueColor);

  /* 24bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 24, 24,
			   (pScrn->bitsPerPixel==24),
			   0xff0000, 0x00ff00, 0x0000ff, DirectColor);

  /* 32bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 32, 24,
			   (pScrn->bitsPerPixel==24),
			   0xff0000, 0x00ff00, 0x0000ff, TrueColor);

  /* 32bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 32, 24,
			   (pScrn->bitsPerPixel==24),
			   0xff0000, 0x00ff00, 0x0000ff, DirectColor);

  pTDFX->numDGAModes = num;
  pTDFX->DGAModes = modes;

  TDFX_DGAFuncs.Sync=pTDFX->sync;
  return DGAInit(pScreen, &TDFX_DGAFuncs, modes, num);
}


static Bool
TDFX_SetMode(ScrnInfoPtr pScrn, DGAModePtr pMode)
{
   static int OldDisplayWidth[MAXSCREENS];
   int index = pScrn->pScreen->myNum;

   TDFXPtr pTDFX = TDFXPTR(pScrn);

   if (!pMode) { /* restore the original mode */
     /* put the ScreenParameters back */
     pScrn->displayWidth = OldDisplayWidth[index];
     TDFXSwitchMode(index, pScrn->currentMode, 0);
     TDFXAdjustFrame(index, pScrn->frameX0, pScrn->frameY0, 0);
     pTDFX->DGAactive = FALSE;
   } else {
     if (!pTDFX->DGAactive) {  /* save the old parameters */
       OldDisplayWidth[index] = pScrn->displayWidth;
       
       pTDFX->DGAactive = TRUE;
     }

     pScrn->displayWidth = pMode->bytesPerScanline / pTDFX->cpp;

     TDFXSwitchMode(index, pMode->mode, 0);
   }
   
   return TRUE;
}

static int  
TDFX_GetViewport(ScrnInfoPtr pScrn)
{
    TDFXPtr pTDFX = TDFXPTR(pScrn);

    return pTDFX->DGAViewportStatus;
}

static void 
TDFX_SetViewport(ScrnInfoPtr pScrn, int x, int y, int flags)
{
   TDFXPtr pTDFX = TDFXPTR(pScrn);

   TDFXAdjustFrame(pScrn->pScreen->myNum, x, y, flags);
   pTDFX->DGAViewportStatus = 0;  /* TDFXAdjustFrame loops until finished */
}

static void 
TDFX_FillRect(ScrnInfoPtr pScrn, int x, int y, int w, int h, 
	      unsigned long color)
{
  TDFXPtr pTDFX = TDFXPTR(pScrn);

  if (!pTDFX->AccelInfoRec) return;

  (*pTDFX->AccelInfoRec->SetupForSolidFill)(pScrn, color, GXcopy, ~0);
  (*pTDFX->AccelInfoRec->SubsequentSolidFillRect)(pScrn, x, y, w, h);
  SET_SYNC_FLAG(pTDFX->AccelInfoRec);
}

static void 
TDFX_BlitRect(ScrnInfoPtr pScrn, int srcx, int srcy, int w, int h, 
	      int dstx, int dsty)
{
  TDFXPtr pTDFX = TDFXPTR(pScrn);
  int xdir = ((srcx < dstx) && (srcy == dsty)) ? -1 : 1;
  int ydir = (srcy < dsty) ? -1 : 1;

  if (!pTDFX->AccelInfoRec) return;

  (*pTDFX->AccelInfoRec->SetupForScreenToScreenCopy)(pScrn, xdir, ydir, 
						     GXcopy, ~0, -1);
  (*pTDFX->AccelInfoRec->SubsequentScreenToScreenCopy)(pScrn, srcx, srcy, 
						       dstx, dsty, w, h);
  SET_SYNC_FLAG(pTDFX->AccelInfoRec);
}


static void 
TDFX_BlitTransRect(
   ScrnInfoPtr pScrn, 
   int srcx, int srcy, 
   int w, int h, 
   int dstx, int dsty,
   unsigned long color
){
  TDFXPtr pTDFX = TDFXPTR(pScrn);
  int xdir = ((srcx < dstx) && (srcy == dsty)) ? -1 : 1;
  int ydir = (srcy < dsty) ? -1 : 1;

  if (!pTDFX->AccelInfoRec) return;

  (*pTDFX->AccelInfoRec->SetupForScreenToScreenCopy)(pScrn, xdir, ydir, 
						     GXcopy, ~0, color);
  (*pTDFX->AccelInfoRec->SubsequentScreenToScreenCopy)(pScrn, srcx, srcy, 
						       dstx, dsty, w, h);
  SET_SYNC_FLAG(pTDFX->AccelInfoRec);
}


static Bool 
TDFX_OpenFramebuffer(
   ScrnInfoPtr pScrn, 
   char **name,
   unsigned char **mem,
   int *size,
   int *offset,
   int *flags
){
    TDFXPtr pTDFX = TDFXPTR(pScrn);

    *name = NULL; 		/* no special device */
    *mem = (unsigned char*)pTDFX->LinearAddr;
    *size = pTDFX->FbMapSize;
    *offset = 0;
    *flags = DGA_NEED_ROOT;

    return TRUE;
}

