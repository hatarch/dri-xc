
#include "xf86.h"
#include "xf86_ansic.h"
#include "xf86_OSproc.h"
#include "xf86Pci.h"
#include "tdfx.h"
#include "vgaHW.h"
#include <assert.h>

extern void DoRestore(ScrnInfoPtr pScrn,
                      vgaRegPtr vgaReg,
                      TDFXRegPtr tdfxReg, 
                      Bool restoreFonts);
extern void TDFXEnableVGAPIO(ScrnInfoPtr pScrn, Bool state);
extern void TDFXVgaProtect(ScrnInfoPtr pScrn, Bool state);
extern void TDFXVgaRestoreMode(ScrnInfoPtr pScrn,
                               vgaRegPtr vgaReg,
                               TDFXRegPtr tdfxReg);
static void TDFXSaveStateForFullScreen(ScrnInfoPtr pScrn);
static void TDFXRestoreStateForFullScreen(ScrnInfoPtr pScrn);
/*
 * These come from the Windows SLI-AA Setup code.
 */
#define SST_PCI_RETRY_INTERVAL_VALUE 5
#define AACLKOUTDEL 0x2

Bool TDFXDisableSLI(ScrnInfoPtr pScrn)
{
  vgaHWPtr hwp;
  TDFXPtr pTDFX;
  int i;
  int v;

  hwp = VGAHWPTR(pScrn);
  pTDFX=TDFXPTR(pScrn);
  TDFXShutdownFifo(pScrn->pScreen);
  TDFXRestoreStateForFullScreen(pScrn);
  DoRestore(pScrn, &hwp->SavedReg, &pTDFX->SavedReg, TRUE);
  for (i=0; i<pTDFX->numChips; i++) {
    pTDFX->writeChipLong(pTDFX, i, SST_3D_SLICTRL, 0);

    v=pciReadLong(pTDFX->PciTag[i], CFG_INIT_ENABLE);
    pciWriteLong(pTDFX->PciTag[i], CFG_INIT_ENABLE,
		 v&~(CFG_SNOOP_MEMBASE0 | CFG_SNOOP_EN | CFG_SNOOP_MEMBASE0_EN |
		     CFG_SNOOP_MEMBASE1_EN | CFG_SNOOP_SLAVE |
		     CFG_SNOOP_FBIINIT_WR_EN | CFG_SWAP_ALGORITHM |
		     CFG_SWAP_QUICK));
    v=pciReadLong(pTDFX->PciTag[i], CFG_SLI_LFB_CTRL);
    pciWriteLong(pTDFX->PciTag[i], CFG_SLI_LFB_CTRL, 
		 v&~(CFG_SLI_LFB_CPU_WR_EN | CFG_SLI_LFB_DPTCH_WR_EN | 
		     CFG_SLI_RD_EN));
    v=pciReadLong(pTDFX->PciTag[i], CFG_AA_LFB_CTRL);
    pciWriteLong(pTDFX->PciTag[i], CFG_AA_LFB_CTRL,
		 v&~(CFG_AA_LFB_CPU_WR_EN | CFG_AA_LFB_DPTCH_WR_EN |
		     CFG_AA_LFB_RD_EN));
    v=pciReadLong(pTDFX->PciTag[i], CFG_SLI_AA_MISC);
    pciWriteLong(pTDFX->PciTag[i], CFG_SLI_AA_MISC,
		 (v&~CFG_VGA_VSYNC_OFFSET) |
		 (0 << CFG_VGA_VSYNC_OFFSET_PIXELS_SHIFT) |
		 (0 << CFG_VGA_VSYNC_OFFSET_CHARS_SHIFT) |
		 (0 << CFG_VGA_VSYNC_OFFSET_HXTRA_SHIFT));
    if (i == 0) {
      /* only write these regs for chip 0 */
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0, 0);
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1, 0);
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2, 0);
    }

    v=pTDFX->readChipLong(pTDFX, i, PCIINIT0);
    v = (v &~ (SST_PCI_DISABLE_MEM
               | SST_PCI_RETRY_INTERVAL
               | SST_PCI_DISABLE_IO));
   /*
    * Note: SST_PCI_DISABLE_IO should really be named
    *       SST_PCI_DISABLE_IO_RETRIES.
    */
    pTDFX->writeChipLong(pTDFX, i, PCIINIT0, v);
    if (i) {
      pTDFX->writeChipLong(pTDFX, i, DACMODE, 0);
      v=pTDFX->readChipLong(pTDFX, i, VIDPROCCFG);
      pTDFX->writeChipLong(pTDFX, i, VIDPROCCFG, v&~SST_VIDEO_PROCESSOR_EN);
    }
  }
  VidModeSwitchMode(pScrn->scrnIndex, pScrn->currentMode);
  TDFXInitFifo(pScrn->pScreen);
  return TRUE;
}

/*
  The BIOS initializes state on the first chip. Copy those values to the
  rest of them.
*/
static void
TDFXCopyRegs(ScrnInfoPtr pScrn)
{
  int i;
  TDFXPtr pTDFX;

  pTDFX = TDFXPTR(pScrn);
  for (i=1; i<pTDFX->numChips; i++) {
    pTDFX->writeChipLong(pTDFX, i, DRAMINIT0, 
			 pTDFX->readChipLong(pTDFX, 0, DRAMINIT0));
    pTDFX->writeChipLong(pTDFX, i, DRAMINIT1, 
			 pTDFX->readChipLong(pTDFX, 0, DRAMINIT1));
    pTDFX->writeChipLong(pTDFX, i, MISCINIT0, 
			 pTDFX->readChipLong(pTDFX, 0, MISCINIT0));
    pTDFX->writeChipLong(pTDFX, i, MISCINIT1, 
			 pTDFX->readChipLong(pTDFX, 0, MISCINIT1));
    pTDFX->writeChipLong(pTDFX, i, DRAMDATA, 0x37);
			 /* pTDFX->readChipLong(pTDFX, 0, DRAMDATA)); */
    pTDFX->writeChipLong(pTDFX, i, DRAMCOMMAND, 0x10d); 
    			/* pTDFX->readChipLong(pTDFX, 0, DRAMCOMMAND)); */
    pTDFX->writeChipLong(pTDFX, i, AGPINIT, 
			 pTDFX->readChipLong(pTDFX, 0, AGPINIT));
    pTDFX->writeChipLong(pTDFX, i, PLLCTRL0, 
			 pTDFX->readChipLong(pTDFX, 0, PLLCTRL0));
    pTDFX->writeChipLong(pTDFX, i, PLLCTRL1, 
			 pTDFX->readChipLong(pTDFX, 0, PLLCTRL1));
    pTDFX->writeChipLong(pTDFX, i, PCIINIT0, 
			 pTDFX->readChipLong(pTDFX, 0, PCIINIT0));
    pTDFX->writeChipLong(pTDFX, i, TMUGBEINIT, 
			 pTDFX->readChipLong(pTDFX, 0, TMUGBEINIT));
    pTDFX->writeChipLong(pTDFX, i, VGAINIT0, 
			 pTDFX->readChipLong(pTDFX, 0, VGAINIT0));
    pTDFX->writeChipLong(pTDFX, i, VGAINIT1, 
			 pTDFX->readChipLong(pTDFX, 0, VGAINIT1));
  }
}

/*
 * This table lists all the registers we save and restore
 * when entering and leaving full screen mode.
 */
static TDFXRegValue FullScreenSavedBaseRegs[] = {
#if	1
  PCIINIT0,
  MISCINIT0,
  MISCINIT1,
  DRAMCOMMAND,
  DRAMDATA,
  LFBMEMORYCONFIG,
  VIDPROCCFG,
#else
  STATUS,
  PCIINIT0,
  SIPMONITOR,
  LFBMEMORYCONFIG,
  MISCINIT0,
  MISCINIT1,
  DRAMINIT0,
  DRAMINIT1,
  AGPINIT,
  TMUGBEINIT,
  VGAINIT0,
  VGAINIT1,
  DRAMCOMMAND,
  DRAMDATA,
  PLLCTRL0,
  PLLCTRL1,
  PLLCTRL2,
  DACMODE,
  DACADDR,
  DACDATA,
  RGBMAXDELTA,
  VIDPROCCFG,
  HWCURPATADDR,
  HWCURLOC,
  HWCURC0,
  HWCURC1,
  VIDINFORMAT,
  VIDINSTATUS,
  VIDSERIALPARALLELPORT,
  VIDINXDECIMDELTAS,
  VIDINDECIMINITERRS,
  VIDYDECIMDELTA,
  VIDPXELBUGTHOLD,
  VIDCHROMAMIN,
  VIDCHROMAMAX,
  VIDCURRENTLINE,
  VIDSCREENSIZE,
  VIDOVERLAYSTARTCOORDS,
  VIDOVERLAYENDSCREENCOORDS,
  VIDOVERLAYDUDX,
  VIDOVERLAYDUDXOFFSETSRCWIDTH,
  VIDOVERLAYDVDY,
  VIDOVERLAYDVDYOFFSET,
  VIDDESKTOPSTARTADDR,
  VIDDESKTOPOVERLAYSTRIDE,
  VIDINADDR0,
  VIDINADDR1,
  VIDINADDR2,
  VIDINSTRIDE,
  VIDCUROVERLAYSTARTADDR,
#endif
};

static TDFXRegValue FullScreenSaved3DRegs[] = {
#if	1
  SST_3D_CLIPLEFTRIGHT,
  SST_3D_CLIPBOTTOMTOP,
  SST_3D_RENDERMODE,
  SST_3D_COLBUFFERADDR,
  SST_3D_COLBUFFERSTRIDE,
  SST_3D_AUXBUFFERADDR,
  SST_3D_AUXBUFFERSTRIDE,
  SST_3D_CLIPLEFTRIGHT1,
  SST_3D_CLIPBOTTOMTOP1,
  SST_3D_SLICTRL,
  SST_3D_AACTRL,
  SST_3D_CHIPMASK,
#else
  SST_3D_STATUS,
  SST_3D_INTRCTRL,
  SST_3D_VAX,
  SST_3D_VAY,
  SST_3D_VBX,
  SST_3D_VBY,
  SST_3D_VCX,
  SST_3D_VCX,
  SST_3D_R,
  SST_3D_G,
  SST_3D_B,
  SST_3D_Z,
  SST_3D_A,
  SST_3D_S,
  SST_3D_T,
  SST_3D_W,
  SST_3D_DRDX,
  SST_3D_DGDX,
  SST_3D_DBDX,
  SST_3D_DZDX,
  SST_3D_DADX,
  SST_3D_DSDX,
  SST_3D_DTDX,
  SST_3D_DWDX,
  SST_3D_DRDY,
  SST_3D_DGDY,
  SST_3D_DBDY,
  SST_3D_DZDY,
  SST_3D_DADY,
  SST_3D_DSDY,
  SST_3D_DTDY,
  SST_3D_DWDY,
  SST_3D_TRIANGLECMD,
  SST_3D_RESERVEDA,
  SST_3D_FVAX,
  SST_3D_FVAY,
  SST_3D_FVBX,
  SST_3D_FVBY,
  SST_3D_FVCX,
  SST_3D_FVCY,
  SST_3D_FR,
  SST_3D_FG,
  SST_3D_FB,
  SST_3D_FZ,
  SST_3D_FA,
  SST_3D_FS,
  SST_3D_FT,
  SST_3D_FW,
  SST_3D_FDRDX,
  SST_3D_FDGDX,
  SST_3D_FDBDX,
  SST_3D_FDZDX,
  SST_3D_FDADX,
  SST_3D_FDSDX,
  SST_3D_FDTDX,
  SST_3D_FDWDX,
  SST_3D_FDRDY,
  SST_3D_FDGDY,
  SST_3D_FDBDY,
  SST_3D_FDZDY,
  SST_3D_FDADY,
  SST_3D_FDSDY,
  SST_3D_FDTDY,
  SST_3D_FDWDY,
  SST_3D_FTRIANGLECMD,
  SST_3D_FBZCOLORPATH,
  SST_3D_FOGMODE,
  SST_3D_ALPHAMODE,
  SST_3D_FBZMODE,
  SST_3D_LFBMODE,
  SST_3D_NOPCMD,
  SST_3D_FASTFILLCMD,
  SST_3D_SWAPBUFFERCMD,
  SST_3D_FOGCOLOR,
  SST_3D_ZACOLOR,
  SST_3D_CHROMAKEY,
  SST_3D_CHROMARANGE,
  SST_3D_USERINTRCMD,
  SST_3D_STIPPLE,
  SST_3D_C0,
  SST_3D_C1,
  SST_3D_FBIPIXELSIN,
  SST_3D_FBICHROMAFAIL,
  SST_3D_FBIZFUNCFAIL,
  SST_3D_FBIAFUNCFAIL,
  SST_3D_FBIPIXELSOUT,
  SST_3D_FOGTABLE00,
  SST_3D_FOGTABLE01,
  SST_3D_FOGTABLE02,
  SST_3D_FOGTABLE03,
  SST_3D_FOGTABLE04,
  SST_3D_FOGTABLE05,
  SST_3D_FOGTABLE06,
  SST_3D_FOGTABLE07,
  SST_3D_FOGTABLE08,
  SST_3D_FOGTABLE09,
  SST_3D_FOGTABLE0A,
  SST_3D_FOGTABLE0B,
  SST_3D_FOGTABLE0C,
  SST_3D_FOGTABLE0D,
  SST_3D_FOGTABLE0E,
  SST_3D_FOGTABLE0F,
  SST_3D_FOGTABLE10,
  SST_3D_FOGTABLE11,
  SST_3D_FOGTABLE12,
  SST_3D_FOGTABLE13,
  SST_3D_FOGTABLE14,
  SST_3D_FOGTABLE15,
  SST_3D_FOGTABLE16,
  SST_3D_FOGTABLE17,
  SST_3D_FOGTABLE18,
  SST_3D_FOGTABLE19,
  SST_3D_FOGTABLE1A,
  SST_3D_FOGTABLE1B,
  SST_3D_FOGTABLE1C,
  SST_3D_FOGTABLE1D,
  SST_3D_FOGTABLE1E,
  SST_3D_FOGTABLE1F,
  SST_3D_RENDERMODE,
  SST_3D_COLBUFFERADDR,
  SST_3D_STENCILMODE,
  SST_3D_STENCILOP,
  SST_3D_COLBUFFERSTRIDE,
  SST_3D_AUXBUFFERADDR,
  SST_3D_AUXBUFFERSTRIDE,
  SST_3D_FBISTENCILTESTFAIL,
  SST_3D_CLIPLEFTRIGHT1,
  SST_3D_CLIPBOTTOMTOP1,
  SST_3D_COMBINEMODE,
  SST_3D_SLICTRL,
  SST_3D_AACTRL,
  SST_3D_CHIPMASK,
  SST_3D_LEFTDESKTOPBUF,
  SST_3D_RESERVEDD5,
  SST_3D_RESERVEDE0,
  SST_3D_RESERVEDE1,
  SST_3D_RESERVEDE2,
  SST_3D_RESERVEDE3,
  SST_3D_RESERVEDE4,
  SST_3D_RESERVEDE5,
  SST_3D_RESERVEDE6,
  SST_3D_RESERVEDE7,
  SST_3D_RESERVEDF0,
  SST_3D_RESERVEDF1,
  SST_3D_RESERVEDF2,
  SST_3D_SWAPBUFFERPEND,
  SST_3D_LEFTOVERLAYBUF,
  SST_3D_RIGHTOVERLAYBUF,
  SST_3D_FBISWAPHISTORY,
  SST_3D_FBITRIANGLESOUT,
  SST_3D_SSETUPMODE,
  SST_3D_SVX,
  SST_3D_SVY,
  SST_3D_SARGB,
  SST_3D_SRED,
  SST_3D_SGREEN,
  SST_3D_SBLUE,
  SST_3D_SALPHA,
  SST_3D_SVZ,
  SST_3D_SOOWFBI,
  SST_3D_SOOW0,
  SST_3D_SSOW0,
  SST_3D_STOW0,
  SST_3D_SOOW1,
  SST_3D_SSOW1,
  SST_3D_STOW1,
  SST_3D_SDRAWTRICMD,
  SST_3D_SBEGINTRICMD,
  SST_3D_RESERVEDG0,
  SST_3D_RESERVEDG1,
  SST_3D_RESERVEDG2,
  SST_3D_RESERVEDG3,
  SST_3D_RESERVEDG4,
  SST_3D_RESERVEDG5,
  SST_3D_RESERVEDH0,
  SST_3D_RESERVEDH1,
  SST_3D_RESERVEDH2,
  SST_3D_RESERVEDH3,
  SST_3D_RESERVEDH4,
  SST_3D_RESERVEDH5,
  SST_3D_RESERVEDH6,
  SST_3D_RESERVEDH7,
  SST_3D_RESERVEDI0,
  SST_3D_RESERVEDI1,
  SST_3D_RESERVEDI2,
  SST_3D_RESERVEDI3,
  SST_3D_RESERVEDI4,
  SST_3D_RESERVEDI5,
  SST_3D_RESERVEDI6,
  SST_3D_RESERVEDI7,
  SST_3D_TEXTUREMODE,
  SST_3D_TLOD,
  SST_3D_TDETAIL,
  SST_3D_TEXBASEADDR,
  SST_3D_TEXBASEADDR1,
  SST_3D_TEXBASEADDR2,
  SST_3D_TEXBASEADDR38,
  SST_3D_TREXINIT0,
  SST_3D_TREXINIT1,
  SST_3D_NCCTABLE0_0,
  SST_3D_NCCTABLE0_1,
  SST_3D_NCCTABLE0_2,
  SST_3D_NCCTABLE0_3,
  SST_3D_NCCTABLE0_4,
  SST_3D_NCCTABLE0_5
  SST_3D_NCCTABLE0_6,
  SST_3D_NCCTABLE0_7,
  SST_3D_NCCTABLE0_8,
  SST_3D_NCCTABLE0_9,
  SST_3D_NCCTABLE0_A,
  SST_3D_NCCTABLE0_B,
  SST_3D_NCCTABLE1_0,
  SST_3D_NCCTABLE1_1,
  SST_3D_NCCTABLE1_2,
  SST_3D_NCCTABLE1_3,
  SST_3D_NCCTABLE1_4,
  SST_3D_NCCTABLE1_5,
  SST_3D_NCCTABLE1_6,
  SST_3D_NCCTABLE1_7,
  SST_3D_NCCTABLE1_8,
  SST_3D_NCCTABLE1_9,
  SST_3D_NCCTABLE1_A,
  SST_3D_NCCTABLE1_B,
  SST_3D_TCHROMAKEYMIN,
  SST_3D_TCHROMAKEYMAX,
#endif
};

static void TDFXSaveStateForFullScreen(ScrnInfoPtr pScrn)
{
  TDFXPtr pTDFX;
  unsigned int idx, chipidx;

 /*
  * Make sure that the table sizes in the TDFXRegPtr are
  * what they should be.
  */
  assert((sizeof(FullScreenSaved3DRegs)/sizeof(FullScreenSaved3DRegs[0]))
         == TDFX_FULLSCREEN_SAVED_3D_STATE_SIZE);
  assert((sizeof(FullScreenSavedBaseRegs)/sizeof(FullScreenSavedBaseRegs[0]))
         == TDFX_FULLSCREEN_SAVED_BASE_STATE_SIZE);
  pTDFX = TDFXPTR(pScrn);
  for (idx = 0; idx < TDFX_FULLSCREEN_SAVED_BASE_STATE_SIZE; idx += 1) {
    for (chipidx = 0; chipidx < pTDFX->numChips; chipidx += 1) {
      pTDFX->FullScreenSavedBaseState[chipidx][idx]
        = pTDFX->readChipLong(pTDFX, 0, FullScreenSavedBaseRegs[idx]);
    }
  }
  for (idx = 0; idx < TDFX_FULLSCREEN_SAVED_3D_STATE_SIZE; idx += 1) {
    for (chipidx = 0; chipidx < pTDFX->numChips; chipidx += 1) {
      pTDFX->FullScreenSaved3DState[chipidx][idx]
        = pTDFX->readChipLong(pTDFX, 0, FullScreenSaved3DRegs[idx]);
    }
  }
}

static void TDFXRestoreStateForFullScreen(ScrnInfoPtr pScrn)
{
  TDFXPtr pTDFX;
  unsigned int idx, chipidx;

 /*
  * Make sure that the table sizes in the TDFXRegPtr are
  * what they should be.
  */
  assert((sizeof(FullScreenSaved3DRegs)/sizeof(FullScreenSaved3DRegs[0]))
         == TDFX_FULLSCREEN_SAVED_3D_STATE_SIZE);
  assert((sizeof(FullScreenSavedBaseRegs)/sizeof(FullScreenSavedBaseRegs[0]))
         == TDFX_FULLSCREEN_SAVED_BASE_STATE_SIZE);
  pTDFX = TDFXPTR(pScrn);
  for (idx = 0; idx < TDFX_FULLSCREEN_SAVED_BASE_STATE_SIZE; idx += 1) {
    for (chipidx = 0; chipidx < pTDFX->numChips; chipidx += 1) {
      pTDFX->writeChipLong(pTDFX, 0, FullScreenSavedBaseRegs[idx],
                           pTDFX->FullScreenSavedBaseState[chipidx][idx]);
    }
  }
  for (idx = 0; idx < TDFX_FULLSCREEN_SAVED_3D_STATE_SIZE; idx += 1) {
    for (chipidx = 0; chipidx < pTDFX->numChips; chipidx += 1) {
      pTDFX->writeChipLong(pTDFX, 0, FullScreenSaved3DRegs[idx],
                           pTDFX->FullScreenSaved3DState[chipidx][idx]);
    }
  }
}

Bool TDFXSetupSLI(ScrnInfoPtr pScrn)
{
  TDFXPtr pTDFX;
  int i, sliLines, sliLinesLog2, nChipsLog2, v;
  int sli_renderMask, sli_compareMask, sli_scanMask;
  int sliAnalog, dwFormat, dwClkDbl;
  Bool oldVtSema;
  Bool sliEnable;
  int aaSamples;

  pTDFX=TDFXPTR(pScrn);
 /*
  * Save the Base and 3D state.
  */
  TDFXSaveStateForFullScreen(pScrn);
  if (pTDFX->numChips <= 1) {
      return TRUE;
  }
  pTDFX->sync(pScrn);
  TDFXShutdownFifo(pScrn->pScreen);
  oldVtSema=pScrn->vtSema;
  pScrn->vtSema=TRUE;
 /*
  * Figure out the sliEnable/aaenable modes.
  *
  * It's not intuitive, but aaSamples == 0 if aa is
  * disabled.
  */
  switch (pTDFX->sliaaMode) {
  case SLIAA_Plain:
      sliEnable = FALSE;
      aaSamples = 0;
      break;
  case SLIAA_SLITwoChips:
  case SLIAA_SLIFourChips:
      sliEnable = TRUE;
      aaSamples = 0;
      break;
  case SLIAA_TwoSampleOneChips:
  case SLIAA_TwoSampleTwoChips:
  case SLIAA_TwoSampleFourChips:
      sliEnable = (pTDFX->numChips > 2);
      aaSamples = 2;
      break;
  case SLIAA_FourSampleTwoChips:
  case SLIAA_FourSampleFourChips:
      sliEnable = (pTDFX->numChips > 4);
      aaSamples = 4;
      break;
  case SLIAA_EightSampleFourChips:
      sliEnable = FALSE;
      aaSamples = 8;
      break;
  default:
     /*
      * This is a misconfiguration error.
      */
      sliEnable = FALSE;
      aaSamples = 0;
      break;
  }
 /*
  * Restore the VGA mode for all the chips, but
  * chip 0.  Chip 0 is set below.
  */
  for (i=1; i<pTDFX->numChips; i++) {
    pciWriteWord(pTDFX->PciTag[i-1], CFG_PCI_COMMAND, 0x2);
    pciWriteWord(pTDFX->PciTag[i], CFG_PCI_COMMAND, 0x3);
    TDFXEnableVGAPIO(pScrn, TRUE);
    TDFXVgaProtect(pScrn, TRUE);
    TDFXVgaRestoreMode(pScrn, &pTDFX->prevMode, &pTDFX->PrevTDFXReg);
    TDFXVgaProtect(pScrn, FALSE);
    TDFXEnableVGAPIO(pScrn, FALSE);
  }
  pScrn->vtSema=oldVtSema;
  pciWriteWord(pTDFX->PciTag[pTDFX->numChips-1], CFG_PCI_COMMAND, 0x2);
  pciWriteWord(pTDFX->PciTag[0], CFG_PCI_COMMAND, 0x3);
  TDFXCopyRegs(pScrn);
  if (pScrn->depth == 24 || pScrn->depth==32) {
    if ((aaSamples == 4) && (pTDFX->numChips>1)) {
      pTDFX->pixelFormat=GR_PIXFMT_AA_4_ARGB_8888;
    } else if (aaSamples >= 2) {
      pTDFX->pixelFormat=GR_PIXFMT_AA_2_ARGB_8888;
    } else {
      pTDFX->pixelFormat=GR_PIXFMT_ARGB_8888;
    }
  } else if (pScrn->depth == 16) {
    if ((aaSamples == 4) && (pTDFX->numChips>1)) {
      pTDFX->pixelFormat=GR_PIXFMT_AA_4_RGB_565;
    } else if (aaSamples >= 2) {
      pTDFX->pixelFormat=GR_PIXFMT_AA_2_RGB_565;
    } else {
      pTDFX->pixelFormat=GR_PIXFMT_RGB_565;
    }
  } else if (pScrn->depth == 8) {
    pTDFX->pixelFormat=GR_PIXFMT_I_8;
  }
  
  if (pScrn->currentMode->VDisplay>768) sliLinesLog2=5;
  else sliLinesLog2=4;
  sliLines=1<<sliLinesLog2;
  if (pScrn->currentMode->VDisplay*pScrn->currentMode->HDisplay>1600*1024) 
    sliAnalog=1;
  else sliAnalog=0;
  /* XXX We need to avoid SLI in double scan modes somehow */

  nChipsLog2 = pTDFX->lg2NumChips;
  for (i=0; i<pTDFX->numChips; i++) {
    dwClkDbl=pTDFX->readChipLong(pTDFX, i, VIDPROCCFG)&SST_DAC_MODE_2X;

   /*
    * 3DFX WORKHERE.
    * If we are on a VIA board we shouldn't use retry.
    * How do we find out if we are on a VIA board, anyway?
    */
    v=pTDFX->readChipLong(pTDFX, i, PCIINIT0);
    v=(v&~(SST_PCI_RETRY_INTERVAL|SST_PCI_FORCE_FB_HIGH))
        | SST_PCI_READ_WS | SST_PCI_WRITE_WS;
    pTDFX->writeChipLong(pTDFX, i, PCIINIT0, v);
    v=pTDFX->readChipLong(pTDFX, i, TMUGBEINIT);
    pTDFX->writeChipLong(pTDFX, i, TMUGBEINIT, 
			 (v&~(SST_AA_CLK_DELAY | SST_AA_CLK_INVERT)) |
			 (AACLKOUTDEL<<SST_AA_CLK_DELAY_SHIFT) | 
			 SST_AA_CLK_INVERT);

    if (pTDFX->numChips>1) {
      v=pciReadLong(pTDFX->PciTag[i], CFG_INIT_ENABLE);
      v&=~CFG_SWAP_MASTER;
      v|=CFG_SWAP_ALGORITHM|CFG_SNOOP_EN;
      if (!i) {
	v|=CFG_SWAP_MASTER;
	pciWriteLong(pTDFX->PciTag[i], CFG_INIT_ENABLE, v);
      } else {
	v=(v & ~CFG_SNOOP_MEMBASE0) | 
	  CFG_SNOOP_MEMBASE0_EN | CFG_SNOOP_MEMBASE1_EN |
	  CFG_SNOOP_SLAVE | CFG_SNOOP_FBIINIT_WR_EN |
	  (((pTDFX->MMIOAddr[0]>>22)&0x3ff)<<CFG_SNOOP_MEMBASE0_SHIFT) |
          ((pTDFX->numChips>2)? CFG_SWAP_QUICK : 0);
	pciWriteLong(pTDFX->PciTag[i], CFG_INIT_ENABLE, v);
	v=pciReadLong(pTDFX->PciTag[i], CFG_PCI_DECODE);
	v=(v & ~CFG_SNOOP_MEMBASE1) |
	  ((pTDFX->LinearAddr[0]>>22)&0x3ff)<<CFG_SNOOP_MEMBASE1_SHIFT;
	pciWriteLong(pTDFX->PciTag[i], CFG_PCI_DECODE, v);
      }
    }

   /*
    * Set up the CFG_SLI_LFB_CTRL register.
    */
    if (sliEnable && aaSamples<4) {
      if (pTDFX->numChips==4 && aaSamples==2 && sliAnalog) {
	/* Now instead of {4-way SLI, 2 sample AA} we do 2 subsamples spread
	** over 2 chips, then with each pair analog SLI'ed...
	*/

	sli_renderMask = ((pTDFX->numChips>>1)-1) << sliLinesLog2;
	sli_compareMask = (i>>1) << sliLinesLog2;
	sli_scanMask = sliLines - 1;
	v = (sli_renderMask << CFG_SLI_LFB_RENDERMASK_SHIFT) |
	  (sli_compareMask << CFG_SLI_LFB_COMPAREMASK_SHIFT) |
	  (sli_scanMask << CFG_SLI_LFB_SCANMASK_SHIFT) |
	  (nChipsLog2 << CFG_SLI_LFB_NUMCHIPS_LOG2_SHIFT) |
	  CFG_SLI_LFB_CPU_WR_EN | CFG_SLI_LFB_DPTCH_WR_EN | CFG_SLI_RD_EN;
	pciWriteLong(pTDFX->PciTag[i], CFG_SLI_LFB_CTRL, v);
#ifdef	H3VDD
       /*
        * 3DFX WORKHERE: How do I write to the 3D register base?
        */
        PCI_IO_WR(h3ChipSetup3DBase + SLICTRL,
                  ((sli_renderMask << SLICTL_3D_RENDERMASK_SHIFT) |
                   (sli_compareMask << SLICTL_3D_COMPAREMASK_SHIFT) |
                   (sli_scanMask << SLICTL_3D_SCANMASK_SHIFT) |
                   ((nChipsLog2-1) << SLICTL_3D_NUMCHIPS_LOG2_SHIFT) |
                   SLICTL_3D_EN));
#endif
      } else {
	sli_renderMask = (pTDFX->numChips-1) << sliLinesLog2;
	sli_compareMask = i << sliLinesLog2;
	sli_scanMask = sliLines - 1;
	v=(sli_renderMask << CFG_SLI_LFB_RENDERMASK_SHIFT) |
	  (sli_compareMask << CFG_SLI_LFB_COMPAREMASK_SHIFT) |
	  (sli_scanMask << CFG_SLI_LFB_SCANMASK_SHIFT) |
	  (nChipsLog2 << CFG_SLI_LFB_NUMCHIPS_LOG2_SHIFT) |
	  CFG_SLI_LFB_CPU_WR_EN | CFG_SLI_LFB_DPTCH_WR_EN | CFG_SLI_RD_EN;
	pciWriteLong(pTDFX->PciTag[i], CFG_SLI_LFB_CTRL, v);
#ifdef H3VDD
       /*
        * 3DFX WORKHERE: How do I write to the 3D register base?
        */
          PCI_IO_WR(h3ChipSetup3DBase + SLICTRL,
             ((sli_renderMask << SLICTL_3D_RENDERMASK_SHIFT) |
              (sli_compareMask << SLICTL_3D_COMPAREMASK_SHIFT) |
              (sli_scanMask << SLICTL_3D_SCANMASK_SHIFT) |
              (nChipsLog2 << SLICTL_3D_NUMCHIPS_LOG2_SHIFT) |
              SLICTL_3D_EN));
#endif
      }
    } else if (!sliEnable && aaSamples) {
      /* SLI is off and AA is on */
      sli_renderMask = 0;
      sli_compareMask = 0;
      sli_scanMask = 0;
      pciWriteLong(pTDFX->PciTag[i], CFG_SLI_LFB_CTRL,
		   (sli_renderMask << CFG_SLI_LFB_RENDERMASK_SHIFT) |
		   (sli_compareMask << CFG_SLI_LFB_COMPAREMASK_SHIFT) |
		   (sli_scanMask << CFG_SLI_LFB_SCANMASK_SHIFT) |
		   (0x0 << CFG_SLI_LFB_NUMCHIPS_LOG2_SHIFT));
#ifdef H3VDD
       /*
        * 3DFX WORKHERE: How do I write to the 3D register base?
        */
          PCI_IO_WR(h3ChipSetup3DBase + SLICTRL,
            ((sli_renderMask << SLICTL_3D_RENDERMASK_SHIFT) |
             (sli_compareMask << SLICTL_3D_COMPAREMASK_SHIFT) |
             (sli_scanMask << SLICTL_3D_SCANMASK_SHIFT) |
             (0x0 << SLICTL_3D_NUMCHIPS_LOG2_SHIFT)));
#endif
    } else {
      /* SLI is on && aaSamples=4 */
      sli_renderMask = ((pTDFX->numChips>>1)-1) << sliLinesLog2;
      sli_compareMask = (i>>1) << sliLinesLog2;
      sli_scanMask = sliLines - 1;
      v = (sli_renderMask << CFG_SLI_LFB_RENDERMASK_SHIFT) |
	(sli_compareMask << CFG_SLI_LFB_COMPAREMASK_SHIFT) |
	(sli_scanMask << CFG_SLI_LFB_SCANMASK_SHIFT) |
	((nChipsLog2-1) << CFG_SLI_LFB_NUMCHIPS_LOG2_SHIFT) |
	CFG_SLI_LFB_CPU_WR_EN | CFG_SLI_LFB_DPTCH_WR_EN | CFG_SLI_RD_EN;
      pciWriteLong(pTDFX->PciTag[i], CFG_SLI_LFB_CTRL, v);
#ifdef H3VDD
       /*
        * 3DFX WORKHERE: How do I write to the 3D register base?
        */
          PCI_IO_WR(h3ChipSetup3DBase + SLICTRL,
            ((sli_renderMask << SLICTL_3D_RENDERMASK_SHIFT) |
             (sli_compareMask << SLICTL_3D_COMPAREMASK_SHIFT) |
             (sli_scanMask << SLICTL_3D_SCANMASK_SHIFT) |
             (0x0 << SLICTL_3D_NUMCHIPS_LOG2_SHIFT)));
#endif
    }

    if (pTDFX->cpp==2) dwFormat = CFG_AA_LFB_RD_FORMAT_16BPP;
    else dwFormat = CFG_AA_LFB_RD_FORMAT_32BPP;

    if (aaSamples==4 ||
	(pTDFX->numChips == 2 && !sliEnable && aaSamples<4) ||
	(pTDFX->numChips == 4 && sliEnable && aaSamples<4 && sliAnalog) ||
	(pTDFX->numChips == 4 && !sliEnable && aaSamples==4 && sliAnalog))
      dwFormat |= CFG_AA_LFB_RD_DIVIDE_BY_4;

   /*
    * Setup the CFG_AA_LFB_CTRL and Z Aperture.
    */
    if (pTDFX->numBuffers > 1) {
        pTDFX->writeChipLong(pTDFX, i, CFG_AA_LFB_CTRL, 
                             ((pTDFX->secondaryBackOffset>>4) << CFG_AA_BASEADDR_SHIFT) |
                             CFG_AA_LFB_CPU_WR_EN | CFG_AA_LFB_DPTCH_WR_EN |
                             CFG_AA_LFB_RD_EN | dwFormat |
                             ((aaSamples==4)?CFG_AA_LFB_RD_DIVIDE_BY_4:0));
    } else {
        pciWriteLong(pTDFX->PciTag[i], CFG_AA_LFB_CTRL, 0);
    }
    pTDFX->writeChipLong(pTDFX, i, CFG_AA_ZBUFF_APERTURE,
			 ((pTDFX->depthOffset>>12)<<CFG_AA_DEPTH_BUFFER_BEG_SHIFT) |
			 ((pTDFX->bufferSize>>12)<<CFG_AA_DEPTH_BUFFER_END_SHIFT));
    /* Setup vga_vsync_offset field... */
    if (pTDFX->numChips > 1 && i && (aaSamples || sliEnable)) {
      int vsyncOffsetPixels, vsyncOffsetChars, vsyncOffsetHXtra;

      if (sliAnalog &&
	   /* Now instead of {4-way SLI, 2 sample AA} we do 2 subsamples
	   ** spread over 2 chips, then with each pair analog SLI'ed...
           */
	   !(pTDFX->numChips == 4 && sliEnable && aaSamples==2 && sliAnalog &&
	     i != 1) &&
	   /* Now instead of {2-way SLI, 4 sample AA} we do 4 subsamples
	   ** spread over 4 chips, then with each pair analog SLI'ed...
	   ** This covers the aaSample8x case also...
	   */
	   (!(pTDFX->numChips == 4 && sliEnable && aaSamples==4 && sliAnalog &&
	     i != 2 && !dwClkDbl) ||

	  /* Handle four chips, 2-way analog SLI with digital 4-sample AA... */
	  (pTDFX->numChips == 4 && sliEnable && aaSamples==4 && !sliAnalog &&
	   i == 2))) {
	/* The desired value for the hardware is actually
	** vsyncOffsetPixels = 7, vsyncOffsetChars = 3, but the
	** vga_crtc_fast module has a bug in it which causes us to
	** have to bump the vsyncOffsetChars field when using
	** vsyncOffsetPixels = 7
	*/
	vsyncOffsetPixels = 7;
	vsyncOffsetChars = 4;
	vsyncOffsetHXtra = 0;
      } else {
	/* Run slave 8 clocks ahead...
	** Desired value is vsyncOffsetPixels = 7, vsyncOffsetChars = 4
	** but workaround bug in vga_crtc_fast as explained above...
        */
	vsyncOffsetPixels = 7;
	vsyncOffsetChars = 5;
	vsyncOffsetHXtra = 0;
      }
      v=((pciReadLong(pTDFX->PciTag[i], CFG_SLI_AA_MISC) &
	  ~CFG_VGA_VSYNC_OFFSET) |
	 (vsyncOffsetPixels << CFG_VGA_VSYNC_OFFSET_PIXELS_SHIFT) |
	 (vsyncOffsetChars << CFG_VGA_VSYNC_OFFSET_CHARS_SHIFT) |
	 (vsyncOffsetHXtra << CFG_VGA_VSYNC_OFFSET_HXTRA_SHIFT));
      pciWriteLong(pTDFX->PciTag[i], CFG_SLI_AA_MISC, v);
    }

    if (pTDFX->numChips==1 && aaSamples) {
        /* OK */
      /* 1 chip 2 AA */
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		   CFG_ENHANCED_VIDEO_EN | 
		   CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		   CFG_VIDEO_OTHERMUX_SEL_PIPE<<CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT |
		   CFG_DIVIDE_VIDEO_BY_2);
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		   0x0 << CFG_SLI_RENDERMASK_FETCH_SHIFT |
		   0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT |
		   0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT |
		   0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT);
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		   0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT |
		   0xff << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT);
    } else if (pTDFX->numChips==2 && !sliEnable && aaSamples==4 &&
	       !sliAnalog) {
        /* OK */
      /* 2 chips 4 digital AA */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN | 
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE_PLUS_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_4);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (0x0 << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     (CFG_ENHANCED_VIDEO_EN |
		      CFG_ENHANCED_VIDEO_SLV |
		      CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		      (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		       CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		      CFG_DIVIDE_VIDEO_BY_1));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (0x0 << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==2 && !sliEnable && aaSamples==4 && sliAnalog) {
        /* OK */
      /* 2 chips 4 analog AA */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     (CFG_ENHANCED_VIDEO_EN |
		      CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		      (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		       CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		      CFG_DIVIDE_VIDEO_BY_4));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_DAC_HSYNC_TRISTATE |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_4);
      }
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
                   (0x0 << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
                   (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
                   (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
                   (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
                   (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
                   (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
    } else if (pTDFX->numChips==2 && sliEnable && !aaSamples && !sliAnalog) {
        /* OK */
      /* 2 chips 2 digital SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     (CFG_ENHANCED_VIDEO_EN |
		      (CFG_VIDEO_OTHERMUX_SEL_AAFIFO <<
		       CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		      (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		       CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		      CFG_DIVIDE_VIDEO_BY_1));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((i<<sliLinesLog2) <<
		      CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips>=2 && sliEnable && !aaSamples && sliAnalog) {
        /* OK */
      /* 2 or 4 chips 2/4 analog SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (((pTDFX->numChips-1)<<sliLinesLog2) << 
		      CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (((pTDFX->numChips-1)<<sliLinesLog2) << 
		      CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((i<<sliLinesLog2) <<
		      CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==2 && sliEnable && aaSamples==2 && !sliAnalog) {
        /* OK */
      /* 2 chips 2 AA 2 digital SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((0x1<<sliLinesLog2) <<
		      CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((i<<sliLinesLog2) <<
		      CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==2 && !sliEnable && aaSamples==2 && !sliAnalog) {
        /* OK */
      /* 2 chips 2 digital AA */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE_PLUS_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (0x0 << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (0x0 << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==2 && !sliEnable && aaSamples==2 && sliAnalog) {
        /* OK */
      /* 2 chips 2 analog AA */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_DAC_HSYNC_TRISTATE |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
      }
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		   (0x0 << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		   (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		   (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		   (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		   (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		   (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
    } else if (pTDFX->numChips == 2 && sliEnable && aaSamples==2 && sliAnalog) {
        /* OK */
      /* 2 chips 2 AA 2 or 4 analog SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (((pTDFX->numChips-1)<<sliLinesLog2) << 
		      CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (((pTDFX->numChips-1)<<sliLinesLog2) << 
		      CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips == 4 && sliEnable && aaSamples==2 && sliAnalog) {
        /* OK */
      /* 4 chips 2 AA 2 or 4 analog SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE_PLUS_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << 
		      CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else if (i == 1 || i == 3) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_DAC_HSYNC_TRISTATE |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((i<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (((i>>2)<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE_PLUS_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_2);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (0x1 << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x1 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x1 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x1 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==4 && sliEnable && !aaSamples && !sliAnalog) {
        /* OK */
      /* 4 chips 4 digital SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     (CFG_VIDEO_OTHERMUX_SEL_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_SLI_AAFIFO_COMPARE_INV |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((0x0<<sliLinesLog2) <<
		      CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==4 && sliEnable && aaSamples==2 && !sliAnalog) {
        /* OK */
      /* 4 chips 2 AA 4 digital SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_SLI_AAFIFO_COMPARE_INV |
		     CFG_DIVIDE_VIDEO_BY_2);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((0x0<<sliLinesLog2) << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     (0x0 << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (((pTDFX->numChips-1)<<sliLinesLog2) <<
		      CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     ((i<<sliLinesLog2) << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==4 && sliEnable && aaSamples==4 && !sliAnalog) {
        /* OK */
      /* 4 chips 4 AA 2 digital SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE_PLUS_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_4);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((0x0<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((0x0<<sliLinesLog2) << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else if (i==1 || i==3) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_DAC_HSYNC_TRISTATE |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_1);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((((i+1)>>2)<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     ((0x0<<sliLinesLog2) << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((0xff<<sliLinesLog2) << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE_PLUS_AAFIFO <<
		      CFG_VIDEO_OTHERMUX_SEL_FALSE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_4);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0xff << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    } else if (pTDFX->numChips==4 && sliEnable && aaSamples==4 && sliAnalog) {
      /* 4 chips 4 AA 2 analog SLI */
      if (!i) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_4);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((0x0<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((0x0<<sliLinesLog2) << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else if (i==1 || i==3) {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_DAC_HSYNC_TRISTATE |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_4);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((((i+1)>>2)<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((((i+1)>>2)<<sliLinesLog2) << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      } else {
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0,
		     CFG_ENHANCED_VIDEO_EN |
		     CFG_ENHANCED_VIDEO_SLV |
		     CFG_VIDEO_LOCALMUX_DESKTOP_PLUS_OVERLAY |
		     (CFG_VIDEO_OTHERMUX_SEL_PIPE <<
		      CFG_VIDEO_OTHERMUX_SEL_TRUE_SHIFT) |
		     CFG_DIVIDE_VIDEO_BY_4);
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL1,
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_COMPAREMASK_FETCH_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_RENDERMASK_CRT_SHIFT) |
		     ((0x1<<sliLinesLog2) << CFG_SLI_COMPAREMASK_CRT_SHIFT));
	pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL2,
		     (0x0 << CFG_SLI_RENDERMASK_AAFIFO_SHIFT) |
		     (0x0 << CFG_SLI_COMPAREMASK_AAFIFO_SHIFT));
      }
    }
    if ((pTDFX->numChips==4 && sliEnable && aaSamples==4 && i==3)
        || (pTDFX->numChips==4 && sliEnable && aaSamples==4
            && sliAnalog && i==3)) {
     /*
      * Make sure that last chip properly waits for data to be xfered
      * over the PCI bus before driving...
      */
      v=pciReadLong(pTDFX->PciTag[i], CFG_SLI_AA_MISC);
      pciWriteLong(pTDFX->PciTag[i], CFG_SLI_AA_MISC, 
		   v | CFG_AA_LFB_RD_SLV_WAIT);
    }
   /*
    * Deal with the problem for LFB reads where the data really needs to
    * come from 4 different chips...Since the hardware does not support
    * this, we figure out a way to only return aliased data back back...
    * This is accomplished by having the Master return its lfb data
    *
    * By turning off AA LFB reads, chips 3/4  no longer snoop lfb reads
    * at all.  Then, there is only handshaking between chips 1 & 2 so
    * the Master stays happy...
    *
    * Now instead of {2-way SLI, 4 sample AA} we do 4 subsamples
    * spread over 4 chips, then with each pair analog SLI'ed...
    * This covers the aaSample8x case also...
    */
    if((4 == pTDFX->numChips)
       && !sliEnable
       && (aaSamples >= 4)
       && sliAnalog
       && (i > 1)) {
        v = pciReadLong(pTDFX->PciTag[i],
                        CFG_AA_LFB_CTRL);
        pciWriteLong(pTDFX->PciTag[i],
                     CFG_AA_LFB_CTRL,
                     v &~ CFG_AA_LFB_RD_EN);
    }
    if (i) {
     /*
      * For the slave chips, make the video PLL lock to the Master's 
      * sync_clk_out clock output...
      */
      v=pciReadLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0);
      pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0, v|CFG_VIDPLL_SEL);
     /*
      * Power down Slave(s) RAMDAC...
      */
      v=pTDFX->readChipLong(pTDFX, i, MISCINIT1);
      pTDFX->writeChipLong(pTDFX, i, MISCINIT1, v|SST_POWERDOWN_DAC);
    } else if ((0 == i) && (4 == pTDFX->numChips)) {
       /*
        * Special case 4 way where master also needs to
        * sync from slave.
        */
        v = pciReadLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0);
        pciWriteLong(pTDFX->PciTag[i], CFG_VIDEO_CTRL0, v|CFG_VIDPLL_SEL);
    }
  }
  TDFXInitFifo(pScrn->pScreen);
  return TRUE;
}
