/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/tdfx/tdfx_dga.c,v 1.1 1999/08/29 12:21:03 dawes Exp $ */

#include "xf86.h"
#include "xf86_OSproc.h"
#include "xf86_ansic.h"
#include "dgaproc.h"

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

static int Widths[] = {512, 640, 768, 800, 832, 960, 1024, 1152, 1280, 1600,
		       1664, 1920, 2048};

static DGAModePtr
TDFXSetupDGAMode(ScrnInfoPtr pScrn, DGAModePtr modes, int *num, 
		 int bitsPerPixel, int depth, Bool pixmap, int secondPitch,
		 unsigned long red, unsigned long green, unsigned long blue,
		 short visualClass) {
  DisplayModePtr firstMode, pMode;
  TDFXPtr pTDFX = TDFXPTR(pScrn);
  DGAModePtr mode, newmodes;
  int size, pitch, Bpp = bitsPerPixel >> 3;

SECOND_PASS:

  pMode = firstMode = pScrn->modes;

  while (1) {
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
    mode->depth = pScrn->depth;
    mode->bitsPerPixel = pScrn->bitsPerPixel;
    mode->red_mask = red;
    mode->green_mask = green;
    mode->blue_mask = blue;
    mode->visualClass = visualClass;
    mode->viewportWidth = pMode->HDisplay;
    mode->viewportHeight = pMode->VDisplay;
    mode->xViewportStep = pTDFX->cpp;
    mode->yViewportStep = 1;
    mode->viewportFlags = DGA_FLIP_RETRACE;
    mode->offset = pTDFX->fbOffset;
    mode->address = pTDFX->FbBase;
    mode->bytesPerScanline = pTDFX->stride;
    mode->imageWidth=mode->viewportWidth;
    mode->imageHeight=mode->viewportHeight;
    mode->pixmapWidth=mode->viewportWidth;
    mode->pixmapHeight=mode->viewportHeight;

    (*num)++;
    
    pMode = pMode->next;
    if (pMode == firstMode) break;
  }
}


Bool
TDFXDGAInit(ScreenPtr pScreen)
{
#if 0
  ScrnInfoPtr pScrn = xf86Screens[pScreen->myNum];
  TDFXPtr pTDFX;
  DisplayModePtr pMode, firstMode;
  DGAModePtr modes = 0;
  int num = 0;

  pTDFX = TDFXPTR(pScrn);

  /* 8bpp Pseudo Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 8, 8,
			   (pScrn->bitsPerPixel==8),
			   (pScrn->bitsPerPixel!=8) ? 0 : pScrn->displayWidth,
			   0, 0, 0, PseudoColor);

  /* 15bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 15,
			   (pScrn->bitsPerPixel==16),
			   (pScrn->bitsPerPixel!=15) ? 0 : pScrn->displayWidth,
			   0x7c00, 0x03e0, 0x001f, TrueColor);

  /* 15bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 15,
			   (pScrn->bitsPerPixel==16),
			   (pScrn->bitsPerPixel!=15) ? 0 : pScrn->displayWidth,
			   0x7c00, 0x03e0, 0x001f, DirectColor);

  /* 16bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 16,
			   (pScrn->bitsPerPixel==16),
			   (pScrn->bitsPerPixel!=16) ? 0 : pScrn->displayWidth,
			   0xf800, 0x07e0, 0x001f, TrueColor);

  /* 16bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 16, 15,
			   (pScrn->bitsPerPixel==16),
			   (pScrn->bitsPerPixel!=15) ? 0 : pScrn->displayWidth,
			   0xf800, 0x07e0, 0x001f, DirectColor);

  /* 24bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 24, 24,
			   (pScrn->bitsPerPixel==24),
			   (pScrn->bitsPerPixel!=24) ? 0 : pScrn->displayWidth,
			   0xff0000, 0x00ff00, 0x0000ff, TrueColor);

  /* 24bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 24, 24,
			   (pScrn->bitsPerPixel==24),
			   (pScrn->bitsPerPixel!=24) ? 0 : pScrn->displayWidth,
			   0xff0000, 0x00ff00, 0x0000ff, DirectColor);

  /* 32bpp True Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 32, 24,
			   (pScrn->bitsPerPixel==24),
			   (pScrn->bitsPerPixel!=24) ? 0 : pScrn->displayWidth,
			   0xff0000, 0x00ff00, 0x0000ff, TrueColor);

  /* 32bpp Direct Color */
  modes = TDFXSetupDGAMode(pScrn, modes, &num, 32, 24,
			   (pScrn->bitsPerPixel==24),
			   (pScrn->bitsPerPixel!=24) ? 0 : pScrn->displayWidth,
			   0xff0000, 0x00ff00, 0x0000ff, DirectColor);

  pTDFX->numDGAModes = num;
  pTDFX->DGAModes = modes;

  TDFX_DGAFuncs->Sync=pTDFX->sync;
  return DGAInit(pScreen, &TDFX_DGAFuncs, modes, num);
#else
  return FALSE;
#endif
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

  if (pTDFX->AccelInfoRec) {
    (*pTDFX->AccelInfoRec->SetupForSolidFill)(pScrn, color, GXcopy, ~0);
    (*pTDFX->AccelInfoRec->SubsequentSolidFillRect)(pScrn, x, y, w, h);
  }
}

static void 
TDFX_BlitRect(ScrnInfoPtr pScrn, int srcx, int srcy, int w, int h, 
	      int dstx, int dsty)
{
  TDFXPtr pTDFX = TDFXPTR(pScrn);

  if (pTDFX->AccelInfoRec) {
    int xdir = ((srcx < dstx) && (srcy == dsty)) ? -1 : 1;
    int ydir = (srcy < dsty) ? -1 : 1;

    (*pTDFX->AccelInfoRec->SetupForScreenToScreenCopy)(pScrn, xdir, ydir, 
						       GXcopy, ~0, -1);
    (*pTDFX->AccelInfoRec->SubsequentScreenToScreenCopy)(pScrn, srcx, srcy, 
							 dstx, dsty, w, h);
  }
}


static void 
TDFX_BlitTransRect(
   ScrnInfoPtr pScrn, 
   int srcx, int srcy, 
   int w, int h, 
   int dstx, int dsty,
   unsigned long color
){
  /* this one should be separate since the XAA function would
     prohibit usage of ~0 as the key */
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
    *mem = (unsigned char*)pTDFX->FbBase;
    *size = pTDFX->FbMapSize;
    *offset = 0;
    *flags = DGA_NEED_ROOT;

    return TRUE;
}
