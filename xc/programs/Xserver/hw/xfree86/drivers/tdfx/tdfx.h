/*
   Voodoo Banshee driver version 1.0.2

   Author: Daryll Strauss

   Copyright: 1998,1999
*/
/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/tdfx/tdfx.h,v 1.10 2000/06/17 00:03:24 martin Exp $ */

#ifndef _TDFX_H_
#define _TDFX_H_

#include "xf86PciInfo.h"
#include "xf86Pci.h"
#include "tdfxdefs.h"
#include "vgaHW.h"

#ifdef XF86DRI
#include "xf86drm.h"
#include "sarea.h"
#define _XF86DRI_SERVER_
#include "xf86dri.h"
#include "dri.h"
#include "GL/glxint.h"
#include "tdfx_dri.h"
#include "tdfx_dripriv.h"
#endif

#define TDFX_VERSION 4000
#define TDFX_NAME "TDFX"
#define TDFX_DRIVER_NAME "tdfx"
#define TDFX_MAJOR_VERSION 1
#define TDFX_MINOR_VERSION 0
#define TDFX_PATCHLEVEL 0

#define MAXCHIPS 4
#define MAXLG2CHIPS 2
struct _TDFXRec;
typedef struct _TDFXRec *TDFXPtr;

#ifdef XF86DRI
/* I'm increasing this value to 480 so that I can use this space for a 
 * temporary video buffer. */
#define PIXMAP_CACHE_LINES 480
/* #define PIXMAP_CACHE_LINES 128 */
#else
#define PIXMAP_CACHE_LINES 512
#endif

#define TILE_WIDTH 128
#define TILE_HEIGHT 32

#include "tdfx_priv.h"

extern Bool TDFXInitFifo(ScreenPtr pScreen);
extern void TDFXShutdownFifo(ScreenPtr pScreen);
extern void TDFXSwapContextFifo(ScreenPtr pScreen);
extern void TDFXLostContext(ScreenPtr pScreen);
extern Bool TDFXSetupSLI(ScrnInfoPtr pScrn);
extern Bool TDFXDisableSLI(ScrnInfoPtr pScrn);
#ifdef XF86DRI
extern void FillPrivateDRI(TDFXPtr pTDFX, TDFXDRIPtr pTDFXDRI);
#endif

#if 0
/* These are not normally turned on. They are only included for debugging. */
#define TRACE 1
#define TRACEACCEL 1
#define TDFX_DEBUG_CMDS
#define TRACECURS 1
#define REGDEBUG 1
#define TRACEREG
#endif

#ifdef TRACE
#define TDFXTRACE ErrorF
#else
#define TDFXTRACE if(0) ErrorF
#endif

#ifdef TRACEACCEL
#define TDFXTRACEACCEL ErrorF
#else
#define TDFXTRACEACCEL if(0) ErrorF
#endif

#ifdef TRACECURS
#define TDFXTRACECURS ErrorF
#else
#define TDFXTRACECURS if(0) (unsigned long)
#endif

#ifdef TRACEREG
#define TDFXTRACEREG ErrorF
#else
#define TDFXTRACEREG if(0) ErrorF
#endif

#include <xaa.h>
#include <xf86Cursor.h>

typedef void (*TDFXWriteIndexedByteFunc)(TDFXPtr pTDFX, int addr, 
					 char index, char value);
typedef char (*TDFXReadIndexedByteFunc)(TDFXPtr pTDFX, int addr, 
					char index);
typedef void (*TDFXWriteWordFunc)(TDFXPtr pTDFX, int addr, int value);
typedef int (*TDFXReadWordFunc)(TDFXPtr pTDFX, int addr);
typedef void (*TDFXWriteChipIndexedByteFunc)(TDFXPtr pTDFX, int chip, 
					     int addr, char index, char value);
typedef char (*TDFXReadChipIndexedByteFunc)(TDFXPtr pTDFX, int chip, 
					    int addr, char index);
typedef void (*TDFXWriteChipWordFunc)(TDFXPtr pTDFX, int chip, 
				      int addr, int value);
typedef int (*TDFXReadChipWordFunc)(TDFXPtr pTDFX, int chip,
				    int addr);
typedef void (*TDFXSyncFunc)(ScrnInfoPtr pScrn);
typedef void (*TDFXBufferFunc)(TDFXPtr pTDFX, int which);

typedef struct {
  unsigned int vidcfg;
  unsigned int vidpll;
  unsigned int dacmode;
  unsigned int vgainit0;
  unsigned int screensize;
  unsigned int stride;
  unsigned int cursloc;
  unsigned int startaddr;
  unsigned int clip0min;
  unsigned int clip0max;
  unsigned int clip1min;
  unsigned int clip1max;
  unsigned int srcbaseaddr;
  unsigned int dstbaseaddr;
  unsigned char ExtVga[2];
  unsigned int dactable[512];
} TDFXRegRec, *TDFXRegPtr;

typedef struct TextureData_t {
  int contextid;
  void *data;
  struct TextureData_t *next;
} TextureData;

/*
 * This is the number of registers we need to save
 * when entering and restore when exiting Full Screen Mode.
 *
 * It should be the sum of the sizes of the tables
 * FullScreenSaved3DRegs and FullScreenSavedBaseRegs.
 */
#if	1
#define TDFX_FULLSCREEN_SAVED_BASE_STATE_SIZE	7
#define TDFX_FULLSCREEN_SAVED_3D_STATE_SIZE	12
#else
#define TDFX_FULLSCREEN_SAVED_BASE_STATE_SIZE	50
#define TDFX_FULLSCREEN_SAVED_3D_STATE_SIZE	225
#endif
typedef unsigned long int TDFXRegValue;

typedef enum {
    SLIAA_Plain,
    SLIAA_SLITwoChips,
    SLIAA_SLIFourChips,
    SLIAA_TwoSampleOneChips,
    SLIAA_TwoSampleTwoChips,
    SLIAA_TwoSampleFourChips,
    SLIAA_FourSampleTwoChips,
    SLIAA_FourSampleFourChips,
    SLIAA_EightSampleFourChips,
   /*
    * Note: This value *must* be last.
    */
    SLIAA_NumberModes,
} SLIAAMode;

typedef struct _TDFXRec {
  unsigned char *MMIOBase[MAXCHIPS];
  unsigned char *FbBase;
  unsigned char *myFbBase;
  unsigned int PIOBase[MAXCHIPS];
  long FbMapSize;
  int pixelFormat;
  int desktopIsTiled;
  int strideInBytes;  /* stride in bytes of physical buffer */
  int strideInTiles;  /* stride in tiles of physical */
  int stride;  /* either strideInBytes or strideInTiles of desktop */
  int mappedStride; /* Tiled Aperture Pitch */
  int lg2TileAperturePitch;
  int cpp;
  int maxClip;
  int MaxClock;
  int ChipType;
  pciVideoPtr PciInfo;
  unsigned int LinearAddr[MAXCHIPS];
  unsigned int MMIOAddr[MAXCHIPS];
  EntityInfoPtr pEnt;
  int numChips;
  int numSamples;
  int lg2NumChips;
  PCITAG PciTag[MAXCHIPS];
  int HasSGRAM;
  int PciCnt;
  int PrevDrawState;
  int DrawState;
  int Cmd;
  int DashedLineSize;
  BoxRec prevBlitDest;
  TDFXRegRec SavedReg;
  TDFXRegRec ModeReg;
  XAAInfoRecPtr AccelInfoRec;
  xf86CursorInfoPtr CursorInfoRec;
  CloseScreenProcPtr CloseScreen;
  Bool usePIO;
  Bool NoAccel;
  DGAModePtr DGAModes;
  Bool DGAactive;
  Bool initDone;
  int DGAViewportStatus;
  int cursorOffset;
 /*
  * These are the offsets of the front, back, and depth
  * buffers.  The back and depth offsets may contain more or
  * less than one buffer.
  * o If there are fewer chips than samples, the offsets
  *   contain more than one buffer.
  * o If there are more chips than samples, the offsets contain
  *   fewer than one buffer.  In this case, the offsets contain
  *   1/heightDivisor buffers.
  */
  int fbOffset;
  int fbSize;
  int fbHeight; /* includes size of pixmap cache */
  int backOffset;
  int depthOffset;
  int secondaryBackOffset;
  int secondaryDepthOffset;
  int numBuffers;
  int heightDivisor;
  int bufferSize;
  int texOffset;
  int texSize;
  TDFXWriteIndexedByteFunc writeControl;
  TDFXReadIndexedByteFunc readControl;
  TDFXWriteWordFunc writeLong;
  TDFXReadWordFunc readLong;
  TDFXWriteChipWordFunc writeChipLong;
  TDFXReadChipWordFunc readChipLong;
  TDFXSyncFunc sync;
  int syncDone;
  int scanlineWidth;
  unsigned char *scanlineColorExpandBuffers[2];
  vgaRegRec prevMode;
  PROPDATA
#ifdef XF86DRI
  Bool directRenderingEnabled;
  DRIInfoPtr pDRIInfo;
  int drmSubFD;
  int numVisualConfigs;
  __GLXvisualConfig* pVisualConfigs;
  TDFXConfigPrivPtr pVisualConfigsPriv;
  TDFXRegRec DRContextRegs;
 /*
  * This is logically duplicated in the SAREA.frame.fullscreen
  * field.  However, the fifo synchronization code depends on
  * this having the right value, adn SAREA.frame.fullscreen is
  * not set at the right time for us.
  */
  Bool isFullScreen;
#endif
  SLIAAMode sliaaMode;

  /* State for video */
  FBAreaPtr offscreenYUVBuf;
  int offscreenYUVBufWidth;
  int offscreenYUVBufHeight;
  
  /* This is a small register shadow.  I'm only shadowing 
   *   sst2dDstFmt
   *   sst2dSrcFmt
   * If a real register shadow is ever needed we should probably
   * shadow everything and make it happen automatically for every write. */
  INT32 sst2DSrcFmtShadow;
  INT32 sst2DDstFmtShadow;
 /*
  * This holds register values we save and restore when we
  * go into and out of Full Screen mode.
  */
  TDFXRegValue FullScreenSavedBaseState[MAX_CHIPS][TDFX_FULLSCREEN_SAVED_BASE_STATE_SIZE];
  TDFXRegValue FullScreenSaved3DState[MAX_CHIPS][TDFX_FULLSCREEN_SAVED_3D_STATE_SIZE];
} TDFXRec;
  
typedef struct {
  PROPSAREADATA
  int fifoOwner;
  int CtxOwner;
  int TexOwner;
} TDFXSAREAPriv;

#define TDFXPTR(p) ((TDFXPtr)((p)->driverPrivate))

#define DRAW_STATE_CLIPPING 0x1
#define DRAW_STATE_TRANSPARENT 0x2
#define DRAW_STATE_CLIP1CHANGED 0x4

#define TDFX_FRONT 0
#define TDFX_BACK 1
#define TDFX_DEPTH 2

#define TDFX2XCUTOFF 135000

#ifndef PCI_CHIP_VOODOO5
#define PCI_CHIP_VOODOO5 9
#endif

/*
 * Defining this symbol causes some register debugging
 * routines to be defined.  See tdfx_io.c.
 */
#define TDFX_REGISTER_DEBUG

#ifdef	TDFX_REGISTER_DEBUG
extern void TDFXDumpRegisters(ScrnInfoPtr pScrn, int which, Bool partial);
#define TDFX_BASE_REGDUMP	0x00000001
#define TDFX_3D_REGDUMP		0x00000002
#define TDFX_BOTH_REGDUMP	(TDFX_3D_REGDUMP|TDFX_BASE_REGDUMP)
#endif	/* defined(TDFX_REGISTER_DEBUG) */

extern void DoRestore(ScrnInfoPtr, vgaRegPtr, TDFXRegPtr, Bool);
extern void TDFXRestore(ScrnInfoPtr pScrn);
extern Bool TDFXAccelInit(ScreenPtr pScreen);
extern Bool TDFXCursorInit(ScreenPtr pScreen);
extern void TDFXSync(ScrnInfoPtr pScrn);
extern Bool TDFXDRIScreenInit(ScreenPtr pScreen);
extern void TDFXDRICloseScreen(ScreenPtr pScreen);
extern Bool TDFXDRIFinishScreenInit(ScreenPtr pScreen);
extern Bool TDFXDGAInit(ScreenPtr pScreen);
extern void TDFXCursorGrabMemory(ScreenPtr pScreen);
extern void TDFXSetLFBConfig(TDFXPtr pTDFX);
extern int  TDFXComputeTileAperturePitch(TDFXPtr pTDFX, int *lgTilePitch);
extern void TDFXSendNOPFifo(ScrnInfoPtr pScrn);

extern Bool TDFXSwitchMode(int scrnIndex, DisplayModePtr mode, int flags);
extern void TDFXAdjustFrame(int scrnIndex, int x, int y, int flags);

extern void TDFXSetPIOAccess(TDFXPtr pTDFX);
extern void TDFXSetMMIOAccess(TDFXPtr pTDFX);
extern void TDFXWriteLongMMIO(TDFXPtr pTDFX, int addr, int val);
extern int TDFXReadLongMMIO(TDFXPtr pTDFX, int addr);

extern void TDFXNeedSync(ScrnInfoPtr pScrn);
extern void TDFXCheckSync(ScrnInfoPtr pScrn);
extern void TDFXFirstSync(ScrnInfoPtr pScrn);

extern void TDFXSetupForScreenToScreenCopy(ScrnInfoPtr pScrn, int xdir, 
					   int ydir, int rop,
					   unsigned int planemask, 
					   int trans_color);
extern void TDFXSubsequentScreenToScreenCopy(ScrnInfoPtr pScrn, int srcX, 
					     int srcY, int dstX, int dstY, 
					     int w, int h);
extern void TDFXSetupForSolidFill(ScrnInfoPtr pScrn, int color, int rop, 
				  unsigned int planemask);
extern void TDFXSubsequentSolidFillRect(ScrnInfoPtr pScrn, int x, int y, 
					int w, int h);

extern void TDFXSelectBuffer(TDFXPtr pTDFX, int which);
/*
 * Functions to read and write HW registers.
 */
extern void TDFXWriteChipLongPIO(TDFXPtr pTDFX, int chip, int addr, int val);
extern int TDFXReadChipLongPIO(TDFXPtr pTDFX, int chip, int addr);
extern void TDFXSetPIOAccess(TDFXPtr pTDFX);
extern void TDFXWriteChipLongMMIO(TDFXPtr pTDFX, int chip, int addr, int val);
extern int TDFXReadChipLongMMIO(TDFXPtr pTDFX, int chip, int addr);
extern void TDFXWriteLongMMIO(TDFXPtr pTDFX, int addr, int val);
extern int TDFXReadLongMMIO(TDFXPtr pTDFX, int addr);
extern void TDFXSetMMIOAccess(TDFXPtr pTDFX);
extern void TDFXEnableVGAPIO(ScrnInfoPtr pScrn, Bool state);
extern void TDFXVgaProtect(ScrnInfoPtr pScrn, Bool state);
extern void TDFXVgaBlankScreen(ScrnInfoPtr pScrn, Bool state);
extern void TDFXVgaRestoreFonts(ScrnInfoPtr pScrn, vgaRegPtr vgaReg);
#endif
