/**************************************************************************

Copyright 1998-1999 Precision Insight, Inc., Cedar Park, Texas.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/
/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/tdfx/tdfx_io.c,v 1.5 2000/06/17 00:03:25 martin Exp $ */

/*
 * Authors:
 *   Daryll Strauss <daryll@precisioninsight.com>
 *
 */

#include "xf86.h"
#include "xf86_ansic.h"
#include "xf86_OSproc.h"
#include "compiler.h"
#include "vgaHW.h"

#include "tdfx.h"

#ifndef SAVE_FONT1
#define SAVE_FONT1
#endif

#if defined(Lynx) || defined(CSRG_BASED) || defined(MACH386) || defined(linux) || defined(AMOEBA) || defined(MINIX) || defined(__QNX__)
#ifndef NEED_SAVED_CMAP
#define NEED_SAVED_CMAP
#endif
#ifndef SAVE_TEXT
#define SAVE_TEXT
#endif
#ifndef SAVE_FONT2
#define SAVE_FONT2
#endif
#endif

/* bytes per plane to save for text */
#define TEXT_AMOUNT 16384

/* bytes per plane to save for font data */
#define FONT_AMOUNT 8192

#define minb(b, p) MMIO_IN8((b), (p))
#define moutb(b, p,v) MMIO_OUT8((b), (p),(v))
#define minl(b, p) MMIO_IN32((b), (p))
#define moutl(b, p,v) MMIO_OUT32((b), (p),(v))

static void TDFXWriteControlPIO(TDFXPtr pTDFX, int addr, char index, char val) {
  outb(pTDFX->PIOBase[0]+addr, index);
  outb(pTDFX->PIOBase[0]+addr+1, val);
}

static char TDFXReadControlPIO(TDFXPtr pTDFX, int addr, char index) {
  outb(pTDFX->PIOBase[0]+addr, index);
  return inb(pTDFX->PIOBase[0]+addr+1);
}

void TDFXWriteChipLongPIO(TDFXPtr pTDFX, int chip, int addr, int val) {
  outl(pTDFX->PIOBase[chip]+addr, val);
}

int TDFXReadChipLongPIO(TDFXPtr pTDFX, int chip, int addr) {
  return inl(pTDFX->PIOBase[chip]+addr);
}

static void TDFXWriteLongPIO(TDFXPtr pTDFX, int addr, int val) {
  TDFXWriteChipLongPIO(pTDFX, 0, addr, val);
}

static int TDFXReadLongPIO(TDFXPtr pTDFX, int addr) {
  return TDFXReadChipLongPIO(pTDFX, 0, addr);
}

void TDFXSetPIOAccess(TDFXPtr pTDFX) {
  if (!pTDFX->PIOBase)
    ErrorF("Can not set PIO Access before PIOBase\n");
  pTDFX->writeControl=TDFXWriteControlPIO;
  pTDFX->readControl=TDFXReadControlPIO;
  pTDFX->writeLong=TDFXWriteLongPIO;
  pTDFX->readLong=TDFXReadLongPIO;
  pTDFX->readChipLong=TDFXReadChipLongPIO;
  pTDFX->writeChipLong=TDFXWriteChipLongPIO;
}

static void TDFXWriteControlMMIO(TDFXPtr pTDFX, int addr, char index, char val) {
  moutb(pTDFX->MMIOBase[0], addr, index);
  moutb(pTDFX->MMIOBase[0], addr+1, val);
}

static char TDFXReadControlMMIO(TDFXPtr pTDFX, int addr, char index) {
  moutb(pTDFX->MMIOBase[0], addr, index);
  return minb(pTDFX->MMIOBase[0], addr+1);
}

void TDFXWriteChipLongMMIO(TDFXPtr pTDFX, int chip, int addr, int val) {
  moutl(pTDFX->MMIOBase[chip], addr, val);
}

int TDFXReadChipLongMMIO(TDFXPtr pTDFX, int chip, int addr) {
  return minl(pTDFX->MMIOBase[chip], addr);
}

void TDFXWriteLongMMIO(TDFXPtr pTDFX, int addr, int val) {
  int i;

  for (i=0; i<pTDFX->numChips; i++)
    TDFXWriteChipLongMMIO(pTDFX, i, addr, val);
}

int TDFXReadLongMMIO(TDFXPtr pTDFX, int addr) {
  return TDFXReadChipLongMMIO(pTDFX, 0, addr);
}

void TDFXSetMMIOAccess(TDFXPtr pTDFX) {
  if (!pTDFX->MMIOBase)
    ErrorF("Can not set MMIO access before MMIOBase\n");
  pTDFX->writeControl=TDFXWriteControlMMIO;
  pTDFX->readControl=TDFXReadControlMMIO;
  pTDFX->writeLong=TDFXWriteLongMMIO;
  pTDFX->readLong=TDFXReadLongMMIO;
  pTDFX->writeChipLong=TDFXWriteChipLongMMIO;
  pTDFX->readChipLong=TDFXReadChipLongMMIO;
}

static void
TDFXWriteSeq(ScrnInfoPtr pScrn, int index, CARD8 value) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  outb(pTDFX->PIOBase[0]+VGA_SEQ_INDEX-VGA_PIO_OFFSET, index);
  outb(pTDFX->PIOBase[0]+VGA_SEQ_DATA-VGA_PIO_OFFSET, value);
}

static CARD8
TDFXReadSeq(ScrnInfoPtr pScrn, int index) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  outb(pTDFX->PIOBase[0]+VGA_SEQ_INDEX-VGA_PIO_OFFSET, index);
  return inb(pTDFX->PIOBase[0]+VGA_SEQ_DATA-VGA_PIO_OFFSET);
}

static void
TDFXWriteCRTC(ScrnInfoPtr pScrn, int index, CARD8 value) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  outb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_CRTC_INDEX_OFFSET-VGA_PIO_OFFSET,
       index);
  outb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_CRTC_DATA_OFFSET-VGA_PIO_OFFSET,
       value);
}

static CARD8
TDFXReadCRTC(ScrnInfoPtr pScrn, int index) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  outb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_CRTC_INDEX_OFFSET-VGA_PIO_OFFSET,
       index);
  return inb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_CRTC_DATA_OFFSET -
	     VGA_PIO_OFFSET);
}

static void
TDFXWriteMiscOut(ScrnInfoPtr pScrn, CARD8 value) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  outb(pTDFX->PIOBase[0]+VGA_MISC_OUT_W-VGA_PIO_OFFSET, value);
}

static CARD8
TDFXReadMiscOut(ScrnInfoPtr pScrn) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  return inb(pTDFX->PIOBase[0]+VGA_MISC_OUT_R-VGA_PIO_OFFSET);
}

static void
TDFXWriteGr(ScrnInfoPtr pScrn, int index, CARD8 value) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  outb(pTDFX->PIOBase[0]+VGA_GRAPH_INDEX-VGA_PIO_OFFSET, index);
  outb(pTDFX->PIOBase[0]+VGA_GRAPH_DATA-VGA_PIO_OFFSET, value);
}

static CARD8
TDFXReadGr(ScrnInfoPtr pScrn, int index) {
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  outb(pTDFX->PIOBase[0]+VGA_GRAPH_INDEX-VGA_PIO_OFFSET, index);
  return inb(pTDFX->PIOBase[0]+VGA_GRAPH_DATA-VGA_PIO_OFFSET);
}

static void
TDFXWriteAttr(ScrnInfoPtr pScrn, int index, CARD8 value) {
  TDFXPtr pTDFX;
  CARD8 c;

  pTDFX=TDFXPTR(pScrn);
  c=inb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_IN_STAT_1_OFFSET -
	VGA_PIO_OFFSET);
  outb(pTDFX->PIOBase[0]+VGA_ATTR_INDEX-VGA_PIO_OFFSET, index);
  outb(pTDFX->PIOBase[0]+VGA_ATTR_DATA_W-VGA_PIO_OFFSET, value);
}

static CARD8
TDFXReadAttr(ScrnInfoPtr pScrn, int index) {
  TDFXPtr pTDFX;
  CARD8 c;

  pTDFX=TDFXPTR(pScrn);
  c=inb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_IN_STAT_1_OFFSET -
	VGA_PIO_OFFSET);
  outb(pTDFX->PIOBase[0]+VGA_ATTR_INDEX-VGA_PIO_OFFSET, index);
  return inb(pTDFX->PIOBase[0]+VGA_ATTR_DATA_R-VGA_PIO_OFFSET);
}

void
TDFXEnableVGAPIO(ScrnInfoPtr pScrn, Bool state)
{
  TDFXPtr pTDFX;
  CARD8 c;

  pTDFX=TDFXPTR(pScrn);
  /* Enable PIO access through I/O port */
  c=inb(pTDFX->PIOBase[0]+VGA_ENABLE-VGA_PIO_OFFSET);
  if (state)
    outb(pTDFX->PIOBase[0]+VGA_ENABLE-VGA_PIO_OFFSET, c|1);
  else
    outb(pTDFX->PIOBase[0]+VGA_ENABLE-VGA_PIO_OFFSET, c&~1);
}

static void
TDFXEnablePalette(ScrnInfoPtr pScrn, Bool state)
{
  TDFXPtr pTDFX;
  CARD8 c;

  pTDFX=TDFXPTR(pScrn);
  if (state) {
    c=inb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_IN_STAT_1_OFFSET -
	  VGA_PIO_OFFSET);
    outb(pTDFX->PIOBase[0]+VGA_ATTR_INDEX-VGA_PIO_OFFSET, 0);
  } else {
    c=inb(pTDFX->PIOBase[0]+VGA_IOBASE_COLOR+VGA_IN_STAT_1_OFFSET -
	  VGA_PIO_OFFSET);
    outb(pTDFX->PIOBase[0]+VGA_ATTR_INDEX-VGA_PIO_OFFSET, 0x20);
  }
}

void
TDFXVgaProtect(ScrnInfoPtr pScrn, Bool state)
{
  TDFXPtr pTDFX;
  CARD8 c;

  if (pScrn->vtSema) {
    pTDFX=TDFXPTR(pScrn);
    c=TDFXReadSeq(pScrn, 1);
    if (state) {
      TDFXWriteSeq(pScrn, 0, 1);
      TDFXWriteSeq(pScrn, 1, c|0x20);
    } else {
      TDFXWriteSeq(pScrn, 1, c&~0x20);
      TDFXWriteSeq(pScrn, 0, 3);
    }
    TDFXEnablePalette(pScrn, state);
  }
}

void
TDFXVgaBlankScreen(ScrnInfoPtr pScrn, Bool state)
{
  CARD8 scrn;

  scrn=TDFXReadSeq(pScrn, 1);
  if (state) {
    if (!(scrn&0x20)) return;
    scrn &= ~0x20;
  } else {
    scrn |= 0x20;
  }
  TDFXWriteSeq(pScrn, 0, 1);
  TDFXWriteSeq(pScrn, 1, scrn);
  TDFXWriteSeq(pScrn, 0, 3);
}

void
TDFXVgaRestoreFonts(ScrnInfoPtr pScrn, vgaRegPtr vgaReg)
{
  vgaHWPtr hwp = VGAHWPTR(pScrn);
  unsigned char miscOut, attr10, gr1, gr3, gr4, gr5, gr6, gr8, seq2, seq4;
  Bool doMap = FALSE;

#if defined(SAVE_TEXT) || defined(SAVE_FONT1) || defined(SAVE_FONT2)
    /* If nothing to do, return now */
    if (!hwp->FontInfo1 && !hwp->FontInfo2 && !hwp->TextInfo)
	return;

    if (hwp->Base == NULL) {
	doMap = TRUE;
	if (!vgaHWMapMem(pScrn)) {
	    xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
		       "vgaHWRestoreFonts: vgaHWMapMem() failed\n");
	    return;
	}
    }

    /* save the registers that are needed here */
    miscOut = TDFXReadMiscOut(pScrn);
    attr10 = TDFXReadAttr(pScrn, 0x10);
    gr1 = TDFXReadGr(pScrn, 0x01);
    gr3 = TDFXReadGr(pScrn, 0x03);
    gr4 = TDFXReadGr(pScrn, 0x04);
    gr5 = TDFXReadGr(pScrn, 0x05);
    gr6 = TDFXReadGr(pScrn, 0x06);
    gr8 = TDFXReadGr(pScrn, 0x08);
    seq2 = TDFXReadSeq(pScrn, 0x02);
    seq4 = TDFXReadSeq(pScrn, 0x04);

    /* Force into colour mode */
    TDFXWriteMiscOut(pScrn, miscOut | 0x01);

    TDFXVgaBlankScreen(pScrn, FALSE);

    /*
     * here we temporarily switch to 16 colour planar mode, to simply
     * copy the font-info and saved text.
     *
     * BUG ALERT: The (S)VGA's segment-select register MUST be set correctly!
     */

    TDFXWriteAttr(pScrn, 0x10, 0x01);	/* graphics mode */
    if (pScrn->depth == 4) {
	/* GJA */
	TDFXWriteGr(pScrn, 0x03, 0x00);	/* don't rotate, write unmodified */
	TDFXWriteGr(pScrn, 0x08, 0xFF);	/* write all bits in a byte */
	TDFXWriteGr(pScrn, 0x01, 0x00);	/* all planes come from CPU */
    }

#ifdef SAVE_FONT1
    if (hwp->FontInfo1) {
	TDFXWriteSeq(pScrn, 0x02, 0x04);	/* write to plane 2 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x02);	/* read plane 2 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_tobus(hwp->FontInfo1, hwp->Base, FONT_AMOUNT);
    }
#endif

#ifdef SAVE_FONT2
    if (hwp->FontInfo2) {
	TDFXWriteSeq(pScrn, 0x02, 0x08);	/* write to plane 3 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x03);	/* read plane 3 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_tobus(hwp->FontInfo2, hwp->Base, FONT_AMOUNT);
    }
#endif

#ifdef SAVE_TEXT
    if (hwp->TextInfo) {
	TDFXWriteSeq(pScrn, 0x02, 0x01);	/* write to plane 0 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x00);	/* read plane 0 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_tobus(hwp->TextInfo, hwp->Base, TEXT_AMOUNT);
	TDFXWriteSeq(pScrn, 0x02, 0x02);	/* write to plane 1 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x01);	/* read plane 1 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_tobus((unsigned char *)hwp->TextInfo + TEXT_AMOUNT,
			hwp->Base, TEXT_AMOUNT);
    }
#endif

    TDFXVgaBlankScreen(pScrn, TRUE);

    /* restore the registers that were changed */
    TDFXWriteMiscOut(pScrn, miscOut);
    TDFXWriteAttr(pScrn, 0x10, attr10);
    TDFXWriteGr(pScrn, 0x01, gr1);
    TDFXWriteGr(pScrn, 0x03, gr3);
    TDFXWriteGr(pScrn, 0x04, gr4);
    TDFXWriteGr(pScrn, 0x05, gr5);
    TDFXWriteGr(pScrn, 0x06, gr6);
    TDFXWriteGr(pScrn, 0x08, gr8);
    TDFXWriteSeq(pScrn, 0x02, seq2);
    TDFXWriteSeq(pScrn, 0x04, seq4);

    if (doMap)
	vgaHWUnmapMem(pScrn);

#endif /* defined(SAVE_TEXT) || defined(SAVE_FONT1) || defined(SAVE_FONT2) */
}

void
TDFXVgaUnlock(ScrnInfoPtr pScrn)
{
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  TDFXWriteCRTC(pScrn, 0x11, TDFXReadCRTC(pScrn, 0x11) | 0x80);
}

void
TDFXVgaLock(ScrnInfoPtr pScrn)
{
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  TDFXWriteCRTC(pScrn, 0x11, TDFXReadCRTC(pScrn, 0x11) & ~0x80);
}

void
TDFXVgaSeqReset(ScrnInfoPtr pScrn, Bool start)
{
  TDFXPtr pTDFX;

  pTDFX=TDFXPTR(pScrn);
  if (start)
    TDFXWriteSeq(pScrn, 0x0, 0x1);
  else
    TDFXWriteSeq(pScrn, 0x0, 0x3);
}
 
void
TDFXVgaRestoreMode(ScrnInfoPtr pScrn, vgaRegPtr vgaReg, TDFXRegPtr tdfxReg)
{
  TDFXPtr pTDFX;
  int i;

  pTDFX=TDFXPTR(pScrn);
  /* Restore Mode */
  /* Set MiscOutput */
  TDFXWriteMiscOut(pScrn, vgaReg->MiscOutReg);

  /* Set Sequencer */
  for (i=0; i<vgaReg->numSequencer; i++)
    TDFXWriteSeq(pScrn, i, vgaReg->Sequencer[i]);

  /* Unlock CRTC */
  TDFXWriteCRTC(pScrn, 17, vgaReg->CRTC[17]&~0x80);
  /* Set CRTC */
  for (i=0; i<vgaReg->numCRTC; i++) {
    TDFXWriteCRTC(pScrn, i, vgaReg->CRTC[i]);
  }
  /* Set extra CRTC */
  TDFXWriteCRTC(pScrn, 0x1a, tdfxReg->ExtVga[0]);
  TDFXWriteCRTC(pScrn, 0x1b, tdfxReg->ExtVga[1]);

  /* Set Graphics */
  for (i=0; i<vgaReg->numGraphics; i++) {
    TDFXWriteGr(pScrn, i, vgaReg->Graphics[i]);
  }

  TDFXEnablePalette(pScrn, TRUE);

  /* Set Attributes */
  for (i=0; i<vgaReg->numAttribute; i++) {
    TDFXWriteAttr(pScrn, i&~0x20, vgaReg->Attribute[i]);
  }

  TDFXEnablePalette(pScrn, FALSE);
}

void
TDFXVgaSaveMode(ScrnInfoPtr pScrn, vgaRegPtr vgaReg, TDFXRegPtr tdfxReg)
{
  TDFXPtr pTDFX;
  int i;

  pTDFX=TDFXPTR(pScrn);
  vgaReg->MiscOutReg = TDFXReadMiscOut(pScrn);
  for (i = 0; i < vgaReg->numCRTC; i++) {
    vgaReg->CRTC[i] = TDFXReadCRTC(pScrn, i);
#ifdef DEBUG
    ErrorF("CRTC[0x%02x] = 0x%02x\n", i, vgaReg->CRTC[i]);
#endif
  }
  /* Read extra CRTC */
  tdfxReg->ExtVga[0]=TDFXReadCRTC(pScrn, 0x1a);
  tdfxReg->ExtVga[1]=TDFXReadCRTC(pScrn, 0x1b);

  TDFXEnablePalette(pScrn, TRUE);
  for (i = 0; i < vgaReg->numAttribute; i++) {
    vgaReg->Attribute[i] = TDFXReadAttr(pScrn, i);
#ifdef DEBUG
    ErrorF("Attribute[0x%02x] = 0x%02x\n", i, vgaReg->Attribute[i]);
#endif
  }
  TDFXEnablePalette(pScrn, FALSE);

  for (i = 0; i < vgaReg->numGraphics; i++) {
    vgaReg->Graphics[i] = TDFXReadGr(pScrn, i);
#ifdef DEBUG
    ErrorF("Graphics[0x%02x] = 0x%02x\n", i, vgaReg->Graphics[i]);
#endif
  }

  for (i = 1; i < vgaReg->numSequencer; i++) {
    vgaReg->Sequencer[i] = TDFXReadSeq(pScrn, i);
#ifdef DEBUG
    ErrorF("Sequencer[0x%02x] = 0x%02x\n", i, vgaReg->Sequencer[i]);
#endif
  }
}

void
TDFXVgaSaveFonts(ScrnInfoPtr pScrn, vgaRegPtr vgaReg)
{
  vgaHWPtr hwp = VGAHWPTR(pScrn);
  unsigned char miscOut, attr10, gr4, gr5, gr6, seq2, seq4;
  Bool doMap = FALSE;

#if defined(SAVE_TEXT) || defined(SAVE_FONT1) || defined(SAVE_FONT2)

  if (hwp->Base == NULL) {
    doMap = TRUE;
    if (!vgaHWMapMem(pScrn)) {
      xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
		 "vgaHWSaveFonts: vgaHWMapMem() failed\n");
      return;
    }
  }

  /* If in graphics mode, don't save anything */
  attr10 = TDFXReadAttr(pScrn, 0x10);
  if (attr10 & 0x01) return;

  /* save the registers that are needed here */
  miscOut = TDFXReadMiscOut(pScrn);
  gr4 = TDFXReadGr(pScrn, 0x04);
  gr5 = TDFXReadGr(pScrn, 0x05);
  gr6 = TDFXReadGr(pScrn, 0x06);
  seq2 = TDFXReadSeq(pScrn, 0x02);
  seq4 = TDFXReadSeq(pScrn, 0x04);

  /* Force into colour mode */
  TDFXWriteMiscOut(pScrn, miscOut | 0x01);
  
  TDFXVgaBlankScreen(pScrn, FALSE);
  
  /*
   * get the character sets, and text screen if required
   */
  /*
   * Here we temporarily switch to 16 colour planar mode, to simply
   * copy the font-info
   *
   * BUG ALERT: The (S)VGA's segment-select register MUST be set correctly!
   */
  
  TDFXWriteAttr(pScrn, 0x10, 0x01);	/* graphics mode */

#ifdef SAVE_FONT1
    if (hwp->FontInfo1 || (hwp->FontInfo1 = xalloc(FONT_AMOUNT))) {
	TDFXWriteSeq(pScrn, 0x02, 0x04);	/* write to plane 2 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x02);	/* read plane 2 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_frombus(hwp->Base, hwp->FontInfo1, FONT_AMOUNT);
    }
#endif /* SAVE_FONT1 */
#ifdef SAVE_FONT2
    if (hwp->FontInfo2 || (hwp->FontInfo2 = xalloc(FONT_AMOUNT))) {
	TDFXWriteSeq(pScrn, 0x02, 0x08);	/* write to plane 3 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x03);	/* read plane 3 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_frombus(hwp->Base, hwp->FontInfo2, FONT_AMOUNT);
    }
#endif /* SAVE_FONT2 */
#ifdef SAVE_TEXT
    if (hwp->TextInfo || (hwp->TextInfo = xalloc(2 * TEXT_AMOUNT))) {
	TDFXWriteSeq(pScrn, 0x02, 0x01);	/* write to plane 0 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x00);	/* read plane 0 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_frombus(hwp->Base, hwp->TextInfo, TEXT_AMOUNT);
	TDFXWriteSeq(pScrn, 0x02, 0x02);	/* write to plane 1 */
	TDFXWriteSeq(pScrn, 0x04, 0x06);	/* enable plane graphics */
	TDFXWriteGr(pScrn, 0x04, 0x01);	/* read plane 1 */
	TDFXWriteGr(pScrn, 0x05, 0x00);	/* write mode 0, read mode 0 */
	TDFXWriteGr(pScrn, 0x06, 0x05);	/* set graphics */
	slowbcopy_frombus(hwp->Base,
		(unsigned char *)hwp->TextInfo + TEXT_AMOUNT, TEXT_AMOUNT);
    }
#endif /* SAVE_TEXT */

    /* Restore clobbered registers */
    TDFXWriteAttr(pScrn, 0x10, attr10);
    TDFXWriteSeq(pScrn, 0x02, seq2);
    TDFXWriteSeq(pScrn, 0x04, seq4);
    TDFXWriteGr(pScrn, 0x04, gr4);
    TDFXWriteGr(pScrn, 0x05, gr5);
    TDFXWriteGr(pScrn, 0x06, gr6);
    TDFXWriteMiscOut(pScrn, miscOut);

    TDFXVgaBlankScreen(pScrn, TRUE);

    if (doMap)
	vgaHWUnmapMem(pScrn);

#endif /* defined(SAVE_TEXT) || defined(SAVE_FONT1) || defined(SAVE_FONT2) */
}

#ifdef	TDFX_REGISTER_DEBUG
/*
 * How to print details of a register.
 * 1.) Add an array tdfxFieldDescr which has
 *     a.) One element for each field, and
 *     b.) A final element with zero width.
 * 2.) Put the address of this array in the tdfxRegisterDescr
 *     table below.
 * If a register is not described this we, we just print
 * its value as a hex number.
 *
 * You could print a register two ways, by describing it
 * in two different ways, viz:
 *    tdfxFieldDescr someReg[] = {
 *        {0,  32, "Register value in hex"},
 *        {0, -32, "Register value in IEEE floating point"},
 *        {0,   0, (char *)0},
 *    };
 */
typedef struct _tdfxFieldDescr {
    int           shift;
   /*
    * Note: If the width is equal to -32, the value is
    *       an IEEE floating point number.  Otherwise it
    *       is an unsigned int.
    */
    int           width;
    char         *name;
} tdfxFieldDescr;

tdfxFieldDescr fbzMode_FD[] = {
    { 0,  1, "Clipping Rectangle"},
    { 1,  1, "Chroma Keying"},
    { 2,  1, "Stipple Register Masking"},
    { 3,  1, "W-Buffer Select"},
    { 4,  1, "Enable depth buffering"},
    { 5,  3, "Depth-buffer function"},
    { 8,  1, "Enable Dithering"},
    { 9,  1, "Enable RGB buffer write"},
    {10,  1, "Enable Depth/Alpha buffer write"},
    {11,  1, "Dither Algorithm"},
    {12,  1, "Enable stipple pattern masking"},
    {13,  1, "Enable alpha-channel mask"},
    {14,  2, "Reserved"},
    {16,  1, "Enable depth-biasing"},
    {17,  1, "Rendering commands Y origin is Bottom"},
    {18,  1, "Enable alpha planes"},
    {19,  1, "Enable alpha-blending dither subtraction"},
    {20,  1, "Depth buffer source compare is zaColor"},
    {21,  1, "Depth uses iterated Z"},
    {22, 10, "Reserved"},
    { 0,  0, (char *)0},
};

tdfxFieldDescr status3D_FD[] = {
    { 0,  5, "FIFO Free space"},
    { 5,  1, "FIFO busy"},
    { 6,  1, "Vertical refresh"},
    { 7,  1, "FBI Graphics engine busy"},
    { 8,  1, "TREX busy"},
    { 9,  1, "Napalm busy"},
    {10,  1, "2D busy"},
    {11,  1, "CMDFIFO Unit #0 busy"},
    {12,  1, "CMDFIFO Unit #1 busy"},
    {13,  1, "TREX Unit #0 busy"},
    {14,  1, "TREX Unit #1 busy"},
    {15, 13, "Reserved"},
    {28,  3, "Swap buffers pending"},
    {31,  1, "PCI Interupt generated"},
    { 0,  0, (char *)0},
};    

tdfxFieldDescr lfbMemoryConfig_FD[] = {
    { 0, 13, "Tile aperture begin page (12:0)"},
    {13,  3, "Tile aperture stride lg2 - 10"},
    {16,  7, "Number of sgram tiles in X"},
    {23,  2, "Tile aperture begin page (14:13)"},
    {25,  4, "Reserved"},
    { 0,  0, (char *)0},
};

typedef struct _tdfxRegisterDescr {
    char	   *name;
    Bool            Partial;
    int             number;
    int             offset;
    tdfxFieldDescr *fields;
} tdfxRegisterDescr;

static const tdfxRegisterDescr h5Sst3DRegNames[] = {
    {"status",                  1,   0, 0x000, status3D_FD},
    {"intrCtrl",                1,   1, 0x004, (tdfxFieldDescr *)0},
    {"vAx",                     0,   2, 0x008, (tdfxFieldDescr *)0},
    {"vAy",                     0,   3, 0x00c, (tdfxFieldDescr *)0},
    {"vBx",                     0,   4, 0x010, (tdfxFieldDescr *)0},
    {"vBy",                     0,   5, 0x014, (tdfxFieldDescr *)0},
    {"vCx",                     0,   6, 0x018, (tdfxFieldDescr *)0},
    {"vCy",                     0,   7, 0x01c, (tdfxFieldDescr *)0},
    {"r",                       0,   8, 0x020, (tdfxFieldDescr *)0},
    {"g",                       0,   9, 0x024, (tdfxFieldDescr *)0},
    {"b",                       0,  10, 0x028, (tdfxFieldDescr *)0},
    {"z",                       0,  11, 0x02c, (tdfxFieldDescr *)0},
    {"a",                       0,  12, 0x030, (tdfxFieldDescr *)0},
    {"s",                       0,  13, 0x034, (tdfxFieldDescr *)0},
    {"t",                       0,  14, 0x038, (tdfxFieldDescr *)0},
    {"w",                       0,  15, 0x03c, (tdfxFieldDescr *)0},
    {"drdx",                    0,  16, 0x040, (tdfxFieldDescr *)0},
    {"dgdx",                    0,  17, 0x044, (tdfxFieldDescr *)0},
    {"dbdx",                    0,  18, 0x048, (tdfxFieldDescr *)0},
    {"dzdx",                    0,  19, 0x04c, (tdfxFieldDescr *)0},
    {"dadx",                    0,  20, 0x050, (tdfxFieldDescr *)0},
    {"dsdx",                    0,  21, 0x054, (tdfxFieldDescr *)0},
    {"dtdx",                    0,  22, 0x058, (tdfxFieldDescr *)0},
    {"dwdx",                    0,  23, 0x05c, (tdfxFieldDescr *)0},
    {"drdy",                    0,  24, 0x060, (tdfxFieldDescr *)0},
    {"dgdy",                    0,  25, 0x064, (tdfxFieldDescr *)0},
    {"dbdy",                    0,  26, 0x068, (tdfxFieldDescr *)0},
    {"dzdy",                    0,  27, 0x06c, (tdfxFieldDescr *)0},
    {"dady",                    0,  28, 0x070, (tdfxFieldDescr *)0},
    {"dsdy",                    0,  29, 0x074, (tdfxFieldDescr *)0},
    {"dtdy",                    0,  30, 0x078, (tdfxFieldDescr *)0},
    {"dwdy",                    0,  31, 0x07c, (tdfxFieldDescr *)0},
    {"triangleCMD",             0,  32, 0x080, (tdfxFieldDescr *)0},
    {"reservedA",               0,  33, 0x084, (tdfxFieldDescr *)0},
    {"FvAx",                    0,  34, 0x088, (tdfxFieldDescr *)0},
    {"FvAy",                    0,  35, 0x08c, (tdfxFieldDescr *)0},
    {"FvBx",                    0,  36, 0x090, (tdfxFieldDescr *)0},
    {"FvBy",                    0,  37, 0x094, (tdfxFieldDescr *)0},
    {"FvCx",                    0,  38, 0x098, (tdfxFieldDescr *)0},
    {"FvCy",                    0,  39, 0x09c, (tdfxFieldDescr *)0},
    {"Fr",                      0,  40, 0x0a0, (tdfxFieldDescr *)0},
    {"Fg",                      0,  41, 0x0a4, (tdfxFieldDescr *)0},
    {"Fb",                      0,  42, 0x0a8, (tdfxFieldDescr *)0},
    {"Fz",                      0,  43, 0x0ac, (tdfxFieldDescr *)0},
    {"Fa",                      0,  44, 0x0b0, (tdfxFieldDescr *)0},
    {"Fs",                      0,  45, 0x0b4, (tdfxFieldDescr *)0},
    {"Ft",                      0,  46, 0x0b8, (tdfxFieldDescr *)0},
    {"Fw",                      0,  47, 0x0bc, (tdfxFieldDescr *)0},
    {"Fdrdx",                   0,  48, 0x0c0, (tdfxFieldDescr *)0},
    {"Fdgdx",                   0,  49, 0x0c4, (tdfxFieldDescr *)0},
    {"Fdbdx",                   0,  50, 0x0c8, (tdfxFieldDescr *)0},
    {"Fdzdx",                   0,  51, 0x0cc, (tdfxFieldDescr *)0},
    {"Fdadx",                   0,  52, 0x0d0, (tdfxFieldDescr *)0},
    {"Fdsdx",                   0,  53, 0x0d4, (tdfxFieldDescr *)0},
    {"Fdtdx",                   0,  54, 0x0d8, (tdfxFieldDescr *)0},
    {"Fdwdx",                   0,  55, 0x0dc, (tdfxFieldDescr *)0},
    {"Fdrdy",                   0,  56, 0x0e0, (tdfxFieldDescr *)0},
    {"Fdgdy",                   0,  57, 0x0e4, (tdfxFieldDescr *)0},
    {"Fdbdy",                   0,  58, 0x0e8, (tdfxFieldDescr *)0},
    {"Fdzdy",                   0,  59, 0x0ec, (tdfxFieldDescr *)0},
    {"Fdady",                   0,  60, 0x0f0, (tdfxFieldDescr *)0},
    {"Fdsdy",                   0,  61, 0x0f4, (tdfxFieldDescr *)0},
    {"Fdtdy",                   0,  62, 0x0f8, (tdfxFieldDescr *)0},
    {"Fdwdy",                   0,  63, 0x0fc, (tdfxFieldDescr *)0},
    {"FtriangleCMD",            0,  64, 0x100, (tdfxFieldDescr *)0},
    {"fbzColorPath",            1,  65, 0x104, (tdfxFieldDescr *)0},
    {"fogMode",                 1,  66, 0x108, (tdfxFieldDescr *)0},
    {"alphaMode",               1,  67, 0x10c, (tdfxFieldDescr *)0},
    {"fbzMode",                 1,  68, 0x110, fbzMode_FD},
    {"lfbMode",                 1,  69, 0x114, (tdfxFieldDescr *)0},
    {"clipLeftRight",           1,  70, 0x118, (tdfxFieldDescr *)0},
    {"clipBottomTop",           1,  71, 0x11c, (tdfxFieldDescr *)0},
    {"nopCMD",                  0,  72, 0x120, (tdfxFieldDescr *)0},
    {"fastfillCMD",             0,  73, 0x124, (tdfxFieldDescr *)0},
    {"swapbufferCMD",           0,  74, 0x128, (tdfxFieldDescr *)0},
    {"fogColor",                1,  75, 0x12c, (tdfxFieldDescr *)0},
    {"zaColor",                 1,  76, 0x130, (tdfxFieldDescr *)0},
    {"chromaKey",               1,  77, 0x134, (tdfxFieldDescr *)0},
    {"chromaRange",             1,  78, 0x138, (tdfxFieldDescr *)0},
    {"userIntrCmd",             1,  79, 0x13c, (tdfxFieldDescr *)0},
    {"stipple",                 1,  80, 0x140, (tdfxFieldDescr *)0},
    {"c0",                      1,  81, 0x144, (tdfxFieldDescr *)0},
    {"c1",                      1,  82, 0x148, (tdfxFieldDescr *)0},
    {"fbiPixelsIn",             0,  83, 0x14c, (tdfxFieldDescr *)0},
    {"fbiChromaFail",           1,  84, 0x150, (tdfxFieldDescr *)0},
    {"fbiZfuncFail",            1,  85, 0x154, (tdfxFieldDescr *)0},
    {"fbiAfuncFail",            1,  86, 0x158, (tdfxFieldDescr *)0},
    {"fbiPixelsOut",            0,  87, 0x15c, (tdfxFieldDescr *)0},
    {"fogTable00",              0,  88, 0x160, (tdfxFieldDescr *)0},
    {"fogTable01",              0,  89, 0x164, (tdfxFieldDescr *)0},
    {"fogTable02",              0,  90, 0x168, (tdfxFieldDescr *)0},
    {"fogTable03",              0,  91, 0x16c, (tdfxFieldDescr *)0},
    {"fogTable04",              0,  92, 0x170, (tdfxFieldDescr *)0},
    {"fogTable05",              0,  93, 0x174, (tdfxFieldDescr *)0},
    {"fogTable06",              0,  94, 0x178, (tdfxFieldDescr *)0},
    {"fogTable07",              0,  95, 0x17c, (tdfxFieldDescr *)0},
    {"fogTable08",              0,  96, 0x180, (tdfxFieldDescr *)0},
    {"fogTable09",              0,  97, 0x184, (tdfxFieldDescr *)0},
    {"fogTable0a",              0,  98, 0x188, (tdfxFieldDescr *)0},
    {"fogTable0b",              0,  99, 0x18c, (tdfxFieldDescr *)0},
    {"fogTable0c",              0, 100, 0x190, (tdfxFieldDescr *)0},
    {"fogTable0d",              0, 101, 0x194, (tdfxFieldDescr *)0},
    {"fogTable0e",              0, 102, 0x198, (tdfxFieldDescr *)0},
    {"fogTable0f",              0, 103, 0x19c, (tdfxFieldDescr *)0},
    {"fogTable10",              0, 104, 0x1a0, (tdfxFieldDescr *)0},
    {"fogTable11",              0, 105, 0x1a4, (tdfxFieldDescr *)0},
    {"fogTable12",              0, 106, 0x1a8, (tdfxFieldDescr *)0},
    {"fogTable13",              0, 107, 0x1ac, (tdfxFieldDescr *)0},
    {"fogTable14",              0, 108, 0x1b0, (tdfxFieldDescr *)0},
    {"fogTable15",              0, 109, 0x1b4, (tdfxFieldDescr *)0},
    {"fogTable16",              0, 110, 0x1b8, (tdfxFieldDescr *)0},
    {"fogTable17",              0, 111, 0x1bc, (tdfxFieldDescr *)0},
    {"fogTable18",              0, 112, 0x1c0, (tdfxFieldDescr *)0},
    {"fogTable19",              0, 113, 0x1c4, (tdfxFieldDescr *)0},
    {"fogTable1a",              0, 114, 0x1c8, (tdfxFieldDescr *)0},
    {"fogTable1b",              0, 115, 0x1cc, (tdfxFieldDescr *)0},
    {"fogTable1c",              0, 116, 0x1d0, (tdfxFieldDescr *)0},
    {"fogTable1d",              0, 117, 0x1d4, (tdfxFieldDescr *)0},
    {"fogTable1e",              0, 118, 0x1d8, (tdfxFieldDescr *)0},
    {"fogTable1f",              0, 119, 0x1dc, (tdfxFieldDescr *)0},
    {"renderMode",              1, 120, 0x1e0, (tdfxFieldDescr *)0},
    {"stencilMode",             1, 121, 0x1e4, (tdfxFieldDescr *)0},
    {"stencilOp" ,              1, 122, 0x1e8, (tdfxFieldDescr *)0},
    {"colBufferAddr",           1, 123, 0x1ec, (tdfxFieldDescr *)0},
    {"colBufferStride",         1, 124, 0x1f0, (tdfxFieldDescr *)0},
    {"auxBufferAddr",           1, 125, 0x1f4, (tdfxFieldDescr *)0},
    {"auxBufferStride",         1, 126, 0x1f8, (tdfxFieldDescr *)0},
    {"fbiStenciltestFail",      1, 127, 0x1fc, (tdfxFieldDescr *)0},
    {"clipLeftRight1",          1, 128, 0x200, (tdfxFieldDescr *)0},
    {"clipBottomTop1",          1, 129, 0x204, (tdfxFieldDescr *)0},
    {"combineMode",             1, 130, 0x208, (tdfxFieldDescr *)0},
    {"sliCtrl",                 1, 131, 0x20c, (tdfxFieldDescr *)0},
    {"aaCtrl",                  1, 132, 0x210, (tdfxFieldDescr *)0},
    {"chipMask",                1, 133, 0x214, (tdfxFieldDescr *)0},
    {"leftDesktopBuf",          1, 134, 0x218, (tdfxFieldDescr *)0},
    {"reservedD5",              0, 135, 0x21c, (tdfxFieldDescr *)0},
    {"reservedE0",              0, 136, 0x220, (tdfxFieldDescr *)0},
    {"reservedE1",              0, 137, 0x224, (tdfxFieldDescr *)0},
    {"reservedE2",              0, 138, 0x228, (tdfxFieldDescr *)0},
    {"reservedE3",              0, 139, 0x22c, (tdfxFieldDescr *)0},
    {"reservedE4",              0, 140, 0x230, (tdfxFieldDescr *)0},
    {"reservedE5",              0, 141, 0x234, (tdfxFieldDescr *)0},
    {"reservedE6",              0, 142, 0x238, (tdfxFieldDescr *)0},
    {"reservedE7",              0, 143, 0x23c, (tdfxFieldDescr *)0},
    {"reservedF0",              0, 144, 0x240, (tdfxFieldDescr *)0},
    {"reservedF1",              0, 145, 0x244, (tdfxFieldDescr *)0},
    {"reservedF2",              0, 146, 0x248, (tdfxFieldDescr *)0},
    {"swapBufferPend",          1, 147, 0x24c, (tdfxFieldDescr *)0},
    {"leftOverlayBuf",          1, 148, 0x250, (tdfxFieldDescr *)0},
    {"rightOverlayBuf",         1, 149, 0x254, (tdfxFieldDescr *)0},
    {"fbiSwapHistory",          0, 150, 0x258, (tdfxFieldDescr *)0},
    {"fbiTrianglesOut",         0, 151, 0x25c, (tdfxFieldDescr *)0},
    {"sSetupMode",              1, 152, 0x260, (tdfxFieldDescr *)0},
    {"sVx",                     0, 153, 0x264, (tdfxFieldDescr *)0},
    {"sVy",                     0, 154, 0x268, (tdfxFieldDescr *)0},
    {"sARGB",                   0, 155, 0x26c, (tdfxFieldDescr *)0},
    {"sRed",                    0, 156, 0x270, (tdfxFieldDescr *)0},
    {"sGreen",                  0, 157, 0x274, (tdfxFieldDescr *)0},
    {"sBlue",                   0, 158, 0x278, (tdfxFieldDescr *)0},
    {"sAlpha",                  0, 159, 0x27c, (tdfxFieldDescr *)0},
    {"sVz",                     0, 160, 0x280, (tdfxFieldDescr *)0},
    {"sOowfbi",                 0, 161, 0x284, (tdfxFieldDescr *)0},
    {"sOow0",                   0, 162, 0x288, (tdfxFieldDescr *)0},
    {"sSow0",                   0, 163, 0x28c, (tdfxFieldDescr *)0},
    {"sTow0",                   0, 164, 0x290, (tdfxFieldDescr *)0},
    {"sOow1",                   0, 165, 0x294, (tdfxFieldDescr *)0},
    {"sSow1",                   0, 166, 0x298, (tdfxFieldDescr *)0},
    {"sTow1",                   0, 167, 0x29c, (tdfxFieldDescr *)0},
    {"sDrawTriCMD",             0, 168, 0x2a0, (tdfxFieldDescr *)0},
    {"sBeginTriCMD",            0, 169, 0x2a4, (tdfxFieldDescr *)0},
    {"reservedG0",              0, 170, 0x2a8, (tdfxFieldDescr *)0},
    {"reservedG1",              0, 171, 0x2ac, (tdfxFieldDescr *)0},
    {"reservedG2",              0, 172, 0x2b0, (tdfxFieldDescr *)0},
    {"reservedG3",              0, 173, 0x2b4, (tdfxFieldDescr *)0},
    {"reservedG4",              0, 174, 0x2b8, (tdfxFieldDescr *)0},
    {"reservedG5",              0, 175, 0x2bc, (tdfxFieldDescr *)0},
    {"reservedH0",              0, 176, 0x2c0, (tdfxFieldDescr *)0},
    {"reservedH1",              0, 177, 0x2c4, (tdfxFieldDescr *)0},
    {"reservedH2",              0, 178, 0x2c8, (tdfxFieldDescr *)0},
    {"reservedH3",              0, 179, 0x2cc, (tdfxFieldDescr *)0},
    {"reservedH4",              0, 180, 0x2d0, (tdfxFieldDescr *)0},
    {"reservedH5",              0, 181, 0x2d4, (tdfxFieldDescr *)0},
    {"reservedH6",              0, 182, 0x2d8, (tdfxFieldDescr *)0},
    {"reservedH7",              0, 183, 0x2dc, (tdfxFieldDescr *)0},
    {"reservedI0",              0, 184, 0x2e0, (tdfxFieldDescr *)0},
    {"reservedI1",              0, 185, 0x2e4, (tdfxFieldDescr *)0},
    {"reservedI2",              0, 186, 0x2e8, (tdfxFieldDescr *)0},
    {"reservedI3",              0, 187, 0x2ec, (tdfxFieldDescr *)0},
    {"reservedI4",              0, 188, 0x2f0, (tdfxFieldDescr *)0},
    {"reservedI5",              0, 189, 0x2f4, (tdfxFieldDescr *)0},
    {"reservedI6",              0, 190, 0x2f8, (tdfxFieldDescr *)0},
    {"reservedI7",              0, 191, 0x2fc, (tdfxFieldDescr *)0},
    {"textureMode",             1, 192, 0x300, (tdfxFieldDescr *)0},
    {"tLOD",                    1, 193, 0x304, (tdfxFieldDescr *)0},
    {"tDetail",                 1, 194, 0x308, (tdfxFieldDescr *)0},
    {"texBaseAddr",             1, 195, 0x30c, (tdfxFieldDescr *)0},
    {"texBaseAddr1",            1, 196, 0x310, (tdfxFieldDescr *)0},
    {"texBaseAddr2",            1, 197, 0x314, (tdfxFieldDescr *)0},
    {"texBaseAddr38",           1, 198, 0x318, (tdfxFieldDescr *)0},
    {"trexInit0",               1, 199, 0x31c, (tdfxFieldDescr *)0},
    {"trexInit1",               1, 200, 0x320, (tdfxFieldDescr *)0},
    {"nccTable0-0",             0, 201, 0x324, (tdfxFieldDescr *)0},
    {"nccTable0-1",             0, 202, 0x328, (tdfxFieldDescr *)0},
    {"nccTable0-2",             0, 203, 0x32c, (tdfxFieldDescr *)0},
    {"nccTable0-3",             0, 204, 0x330, (tdfxFieldDescr *)0},
    {"nccTable0-4",             0, 205, 0x334, (tdfxFieldDescr *)0},
    {"nccTable0-5",             0, 206, 0x338, (tdfxFieldDescr *)0},
    {"nccTable0-6",             0, 207, 0x33c, (tdfxFieldDescr *)0},
    {"nccTable0-7",             0, 208, 0x340, (tdfxFieldDescr *)0},
    {"nccTable0-8",             0, 209, 0x344, (tdfxFieldDescr *)0},
    {"nccTable0-9",             0, 210, 0x348, (tdfxFieldDescr *)0},
    {"nccTable0-a",             0, 211, 0x34c, (tdfxFieldDescr *)0},
    {"nccTable0-b",             0, 212, 0x350, (tdfxFieldDescr *)0},
    {"nccTable1-0",             0, 213, 0x354, (tdfxFieldDescr *)0},
    {"nccTable1-1",             0, 214, 0x358, (tdfxFieldDescr *)0},
    {"nccTable1-2",             0, 215, 0x35c, (tdfxFieldDescr *)0},
    {"nccTable1-3",             0, 216, 0x360, (tdfxFieldDescr *)0},
    {"nccTable1-4",             0, 217, 0x364, (tdfxFieldDescr *)0},
    {"nccTable1-5",             0, 218, 0x368, (tdfxFieldDescr *)0},
    {"nccTable1-6",             0, 219, 0x36c, (tdfxFieldDescr *)0},
    {"nccTable1-7",             0, 220, 0x370, (tdfxFieldDescr *)0},
    {"nccTable1-8",             0, 221, 0x374, (tdfxFieldDescr *)0},
    {"nccTable1-9",             0, 222, 0x378, (tdfxFieldDescr *)0},
    {"nccTable1-a",             0, 223, 0x37c, (tdfxFieldDescr *)0},
    {"nccTable1-b",             0, 224, 0x380, (tdfxFieldDescr *)0},
    {"tChromaKeyMin",           1, 225, 0x384, (tdfxFieldDescr *)0},
    {"tChromaKeyMax",           1, 226, 0x388, (tdfxFieldDescr *)0},
};

static const tdfxRegisterDescr h5SstBaseRegNames[] = {
    {"status",                  1,   0, 0x000, (tdfxFieldDescr *)0},
    {"pciInit0",                1,   1, 0x004, (tdfxFieldDescr *)0},
    {"sipMonitor",              1,   2, 0x008, (tdfxFieldDescr *)0},
    {"lfbMemoryConfig",         1,   3, 0x00c, lfbMemoryConfig_FD},
    {"miscInit0",               1,   4, 0x010, (tdfxFieldDescr *)0},
    {"miscInit1",               1,   5, 0x014, (tdfxFieldDescr *)0},
    {"dramInit0",               1,   6, 0x018, (tdfxFieldDescr *)0},
    {"dramInit1",               1,   7, 0x01c, (tdfxFieldDescr *)0},
    {"agpInit",                 1,   8, 0x020, (tdfxFieldDescr *)0},
    {"tmuGbeInit",              1,   9, 0x024, (tdfxFieldDescr *)0},
    {"vgaInit0",                1,  10, 0x028, (tdfxFieldDescr *)0},
    {"vgaInit1",                1,  11, 0x02c, (tdfxFieldDescr *)0},
    {"dramCommand",             1,  12, 0x030, (tdfxFieldDescr *)0},
    {"dramData",                1,  13, 0x034, (tdfxFieldDescr *)0},
    {"reservedZ0",              0,  14, 0x038, (tdfxFieldDescr *)0},
    {"reservedZ0",              0,  15, 0x03c, (tdfxFieldDescr *)0},
    {"pllCtrl0",                1,  16, 0x040, (tdfxFieldDescr *)0},
    {"pllCtrl1",                1,  17, 0x044, (tdfxFieldDescr *)0},
    {"pllCtrl2",                1,  18, 0x048, (tdfxFieldDescr *)0},
    {"dacMode",                 1,  19, 0x04c, (tdfxFieldDescr *)0},
    {"dacAddr",                 1,  20, 0x050, (tdfxFieldDescr *)0},
    {"dacData",                 1,  21, 0x054, (tdfxFieldDescr *)0},
    {"vidMaxRGBDelta",          1,  22, 0x058, (tdfxFieldDescr *)0},
    {"vidProcCfg",              1,  23, 0x05c, (tdfxFieldDescr *)0},
    {"hwCurPatAddr",            1,  24, 0x060, (tdfxFieldDescr *)0},
    {"hwCurLoc",                1,  25, 0x064, (tdfxFieldDescr *)0},
    {"hwCurC0",                 1,  26, 0x068, (tdfxFieldDescr *)0},
    {"hwCurC1",                 1,  27, 0x06c, (tdfxFieldDescr *)0},
    {"vidInFormat",             1,  28, 0x070, (tdfxFieldDescr *)0},
    {"vidInStatus",             1,  29, 0x074, (tdfxFieldDescr *)0},
    {"vidSerialParallelPort",   1,  30, 0x078, (tdfxFieldDescr *)0},
    {"vidInXDecimDeltas",       1,  31, 0x07c, (tdfxFieldDescr *)0},
    {"vidInDecimInitErrs",      1,  32, 0x080, (tdfxFieldDescr *)0},
    {"vidInYDecimDeltas",       1,  33, 0x084, (tdfxFieldDescr *)0},
    {"vidPixelBufThold",        1,  34, 0x088, (tdfxFieldDescr *)0},
    {"vidChromaMin",            1,  35, 0x08c, (tdfxFieldDescr *)0},
    {"vidChromaMax",            1,  36, 0x090, (tdfxFieldDescr *)0},
    {"vidCurrentLine",          1,  37, 0x094, (tdfxFieldDescr *)0},
    {"vidScreenSize",           1,  38, 0x098, (tdfxFieldDescr *)0},
    {"vidOverlayStartCoords",   1,  39, 0x09c, (tdfxFieldDescr *)0},
    {"vidOverlayEndScreenCoord",1,  40, 0x0a0, (tdfxFieldDescr *)0},
    {"vidOverlayDudx",          1,  41, 0x0a4, (tdfxFieldDescr *)0},
    {"vidOverlayDudxOffsetSrcWidth",1,  42, 0x0a8, (tdfxFieldDescr *)0},
    {"vidOverlayDvdy",          1,  43, 0x0ac, (tdfxFieldDescr *)0},
    {"vgaRegister[0]",          0,  44, 0x0b0, (tdfxFieldDescr *)0},
    {"vgaRegister[1]",          0,  45, 0x0b4, (tdfxFieldDescr *)0},
    {"vgaRegister[2]",          0,  46, 0x0b8, (tdfxFieldDescr *)0},
    {"vgaRegister[3]",          0,  47, 0x0bc, (tdfxFieldDescr *)0},
    {"vgaRegister[4]",          0,  48, 0x0c0, (tdfxFieldDescr *)0},
    {"vgaRegister[5]",          0,  49, 0x0c4, (tdfxFieldDescr *)0},
    {"vgaRegister[6]",          0,  50, 0x0c8, (tdfxFieldDescr *)0},
    {"vgaRegister[7]",          0,  51, 0x0cc, (tdfxFieldDescr *)0},
    {"vgaRegister[8]",          0,  52, 0x0d0, (tdfxFieldDescr *)0},
    {"vgaRegister[9]",          0,  53, 0x0d4, (tdfxFieldDescr *)0},
    {"vgaRegister[a]",          0,  54, 0x0d8, (tdfxFieldDescr *)0},
    {"vgaRegister[b]",          0,  55, 0x0dc, (tdfxFieldDescr *)0},
    {"vidOverlayDvdyOffset",    1,  56, 0x0e0, (tdfxFieldDescr *)0},
    {"vidDesktopStartAddr",     1,  57, 0x0e4, (tdfxFieldDescr *)0},
    {"vidDesktopOverlayStride", 1,  58, 0x0e8, (tdfxFieldDescr *)0},
    {"vidInAddr0",              1,  59, 0x0ec, (tdfxFieldDescr *)0},
    {"vidInAddr1",              1,  60, 0x0f0, (tdfxFieldDescr *)0},
    {"vidInAddr2",              1,  61, 0x0f4, (tdfxFieldDescr *)0},
    {"vidInStride",             1,  62, 0x0f8, (tdfxFieldDescr *)0},
    {"vidCurrOverlayStartAddr", 1,  63, 0x0fc, (tdfxFieldDescr *)0},
};

void
TDFXFormatRegister(ScrnInfoPtr pScrn,
                   const tdfxRegisterDescr *descr,
                   unsigned int             v)
{
    xf86DrvMsg(pScrn->scrnIndex, X_INFO,
               "%24s: 0x%08x\n",
               descr->name, v);
    if (descr->fields) {
        tdfxFieldDescr *fdp;
        for (fdp = descr->fields; fdp->width; fdp += 1) {
            char *format, *name;
            unsigned int width, shift, mask;

            if (fdp->width == -32) {
                format = "%26c0x%08x: %s\n";
                width = 32;
                mask = 0xFFFFFF;
            } else {
                format = "%26c0x%08x: %s\n";
                width = fdp->width;
                shift = 0;
                if (width == 32) {
                    mask = 0xFFFFFFFF;
                } else {
                    mask = (1 << width)-1;
                }
            }
            shift = fdp->shift;
            name = fdp->name;
            xf86DrvMsg(pScrn->scrnIndex, X_INFO,
                       format,
                       ' ',
                       (v >> shift) & mask,
                       name);
        }
    }
}

void
TDFXDumpRegisters(ScrnInfoPtr pScrn, int which, Bool partial)
{
    int idx;
    TDFXPtr pTDFX;
    
    pTDFX = TDFXPTR(pScrn);
    xf86DrvMsg(pScrn->scrnIndex, X_INFO,
               "Registers (MMIO[0] == 0x%08x)\n",
               pTDFX->MMIOBase[0]);
    if (which & TDFX_BASE_REGDUMP) {
        xf86DrvMsg(pScrn->scrnIndex, X_INFO, "Base Registers:\n");
        for (idx = 0;
             idx < sizeof(h5SstBaseRegNames)/sizeof(h5SstBaseRegNames[0]);
             idx += 1) {
            if (!partial || h5SstBaseRegNames[idx].Partial) {
                unsigned int v;
                v = pTDFX->readChipLong(pTDFX, 0,
                                        h5SstBaseRegNames[idx].offset);
                TDFXFormatRegister(pScrn, &h5SstBaseRegNames[idx], v);
            }
        }
    }
    if (which & TDFX_3D_REGDUMP) {
        xf86DrvMsg(pScrn->scrnIndex, X_INFO, "3D Registers:\n");
        for (idx = 0;
             idx < sizeof(h5Sst3DRegNames)/sizeof(h5Sst3DRegNames[0]);
             idx += 1) {
            if (!partial || h5Sst3DRegNames[idx].Partial) {
                unsigned int v;
                v = pTDFX->readChipLong(pTDFX, 0,
                                        h5Sst3DRegNames[idx].offset);
                TDFXFormatRegister(pScrn, &h5Sst3DRegNames[idx], v);
            }
        }
    }
}
#endif	/* TDFX_REGISTER_DEBUG */

#ifdef TDFX_PRINT_STREAM
typedef enum {PacketType0 = 0, PacketType1 = 1, PacketType2 = 2,
	      PacketType3 = 3, PacketType4 = 4, PacketType5 = 5,
              PacketType6 = 6, PacketType7 = 7,
              UnknownPacketType = 0xFFFFFFFF} PacketType;
              
typedef struct {
    PacketType	CurrentPacket;
    uint32      NumWordsExpected;
    uint32	NumWordsSeen;
    uint32	AutoInc;
    uint32      RegBase;
    uint32      BitMask;
    uint32      BitNum;
    uint32      Function;
    uint32      Address;
    uint32	NumVerts;
    uint32	ParamMask;
    uint32	SMode;
    uint32	PC;
    uint32	Num;
} TDFXStreamState;

#define MASK(n) ((1 << (n)) - 1)

static char *Packet0FunctionNames[] = {
/*   000    001    010    011       100      101        110       111 */
    "NOP", "JSR", "RET", "JMPLFB", "JMPAGP", "UNDEF5", "UNDEF6", "UNDEF7"};
    
static char *Packet3FunctionNames[] = {
    "INDEPTRI ", "TRISTRIP ", "TRISTRIPC",
    "RESERV011", "RESERV100", "RESERV101", "RESERVE110", "RESERVE111"
};

static char *Packet2RegisterNames[] = {
    "SSTCP_CLIP0MIN",
    "SSTCP_CLIP0MAX",
    "SSTCP_DSTBASEADDR",
    "SSTCP_DSTFORMAT",
    "SSTCP_SRCCOLORKEYMIN",
    "SSTCP_SRCCOLORKEYMAX",
    "SSTCP_DSTCOLORKEYMIN",
    "SSTCP_DSTCOLORKEYMAX",
    "SSTCP_BRESERROR0",
    "SSTCP_BRESERROR1",
    "SSTCP_ROP",
    "SSTCP_SRCBASEADDR",
    "SSTCP_COMMANDEXTRA",
    "SSTCP_LINESTIPPLE",
    "SSTCP_LINESTYLE",
    "SSTCP_PATTERN0ALIAS",
    "SSTCP_PATTERN1ALIAS",
    "SSTCP_CLIP1MIN",
    "SSTCP_CLIP1MAX",
    "SSTCP_SRCFORMAT",
    "SSTCP_SRCSIZE",
    "SSTCP_SRCXY",
    "SSTCP_COLORBACK",
    "SSTCP_COLORFORE",
    "SSTCP_DSTSIZE",
    "SSTCP_DSTXY",
    "SSTCP_COMMAND",
};

#define NUM_PK2_REG_NAMES \
    (sizeof(Packet2RegisterNames)/sizeof(Packet2RegisterNames[0]))

typedef struct {
    uint32	address;
    char       *name;
} Pio_Mmio_Regnames;

Pio_Mmio_Regnames PioMMioRegnames[] = {
    {DACADDR,	"DACADDR"},
    {DACDATA,	"DACDATA"},
    {DACMODE,	"DACMODE"},
    {DRAMINIT1,	"DRAMINIT1"},
    {HWCURC0,	"HWCURC0"},
    {HWCURC1,	"HWCURC1"},
    {HWCURLOC,	"HWCURLOC"},
    {HWCURPATADDR,	"HWCURPATADDR"},
    {MISCINIT0, "MISCINIT0"},
    {MISCINIT1,	"MISCINIT1"},
    {PLLCTRL0,	"PLLCTRL0"},
    {PLLCTRL1,	"PLLCTRL1"},
    {PLLCTRL2,	"PLLCTRL2"},
    {VGAINIT0,	"VGAINIT0"},
    {VIDDESKTOPOVERLAYSTRIDE,	"VIDDESKTOPOVERLAYSTRIDE"},
    {VIDDESKTOPSTARTADDR,	"VIDDESKTOPSTARTADDR"},
    {VIDPROCCFG,	"VIDPROCCFG"},
    {VIDSCREENSIZE,	"VIDSCREENSIZE"},
    {PCIINIT0,          "PCIINIT0"},
    {TMUGBEINIT,        "TMUGBEINIT"},
    {SST_3D_SLICTRL,    "SST_3D_SLICTRL"},
    {LFBMEMORYCONFIG,	"LFBMEMORYCONFIG"},
    {SST_2D_SRCBASEADDR,	"SST_2D_SRCBASEADDR"},
    {SST_2D_DSTBASEADDR,	"SST_2D_DSTBASEADDR"},
    {SST_2D_COMMAND,	"SST_2D_COMMAND"},
    {SST_2D_CLIP0MIN,	"SST_2D_CLIP0MIN"},
    {SST_2D_CLIP0MAX,	"SST_2D_CLIP0MAX"},
    {SST_2D_CLIP1MIN,	"SST_2D_CLIP1MIN"},
    {SST_2D_CLIP1MAX,	"SST_2D_CLIP1MAX"},
    {SST_FIFO_BASEADDR0,	"SST_FIFO_BASEADDR0"},
    {SST_FIFO_BUMP0,	"SST_FIFO_BUMP0"},
    {SST_FIFO_RDPTRL0,	"SST_FIFO_RDPTRL0"},
    {SST_FIFO_RDPTRH0,	"SST_FIFO_RDPTRH0"},
    {SST_FIFO_AMIN0,	"SST_FIFO_AMIN0"},
    {SST_FIFO_AMAX0,	"SST_FIFO_AMAX0"},
    {SST_FIFO_DEPTH0,	"SST_FIFO_DEPTH0"},
    {SST_FIFO_HOLECNT0,	"SST_FIFO_HOLECNT0"},
    {SST_FIFO_FIFOTHRESH,	"SST_FIFO_FIFOTHRESH"},
    {SST_FIFO_BASESIZE0,	"SST_FIFO_BASESIZE0"},
    {0,                 (char *)0},
};

static char *
TDFXPioMMioRegisterName(uint32 regno)
{
    static char cbuff[16];
    Pio_Mmio_Regnames *rp;
    for (rp = PioMMioRegnames;
	 rp->name && (rp->address != regno);
	 rp += 1);
    if (rp->name) {
	return(rp->name);
    }
    sprintf(cbuff, "0x%08x", regno);
    return(cbuff);
}
	
/*
 * This is not used yet.
 */
typedef enum {VS_X, VS_Y,
	      VS_Red_PackedColor, VS_Green,
	      VS_Blue, VS_Alpha,
	      VS_Z,
	      VS_W0, VS_S0, VS_T0,
	      VS_W1, VS_S1, VS_T1} VertexParseState;

static FILE *TDFXStreamFile = NULL;

void
TDFXCloseStreamFile(void)
{
    fprintf(TDFXStreamFile, "Closing stream file\n");
}

static void
TDFXPrintFIFORegisters(char *label, TDFXPtr pTDFX)
{
    uint32 regval;
    fprintf(TDFXStreamFile, "FIFO Status at %s:\n", label);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_BASEADDR0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_BASEADDR0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_BASESIZE0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_BASESIZE0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_BUMP0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_BUMP0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_RDPTRL0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_RDPTRL0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_RDPTRH0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_RDPTRH0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_AMIN0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_AMIN0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_AMAX0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_AMAX0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_DEPTH0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_DEPTH0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_HOLECNT0);
    fprintf(TDFXStreamFile,
	    "    %25s: 0x%08x\n", "SST_FIFO_HOLECNT0", regval);
    regval = pTDFX->readLong(pTDFX, SST_FIFO_BUMP0);
}

void
TDFXDumpRegister(int write_type,
		 TDFXPtr pTDFX,
		 uint32 chip,
		 void *fifo_location,
		 uint32 loc,
		 uint32 value)
{
    static TDFXStreamState TDFXState = {UnknownPacketType};

    uint32 bitnumber;
    uint32 function, address;
    uint32 chipnumber;
    uint32 is2d;
    uint32 idx;
    uint32 packetend = 0;
    
    if (TDFXStreamFile == NULL) {
	TDFXStreamFile = fopen(TDFX_STREAM_FILE, "w");
	if (TDFXStreamFile == NULL) {
	    return;
	}
    }
    switch (write_type) {
    case TDFX_PIO_DUMP:
	fprintf(TDFXStreamFile,
		"PIO[%d] : loc %s (%d), value 0x%08x\n",
		chip, TDFXPioMMioRegisterName(loc), loc, value);
	break;
    case TDFX_MMIO_DUMP:
	fprintf(TDFXStreamFile,
		"MMIO[%d]: loc %s (%d), value 0x%08x\n",
		chip, TDFXPioMMioRegisterName(loc), loc, value);
	break;
    case TDFX_FIFO_DUMP:
	switch (TDFXState.CurrentPacket) {
	case UnknownPacketType:
	    /* TDFXPrintFIFORegisters("Packet Start", pTDFX); */
	    switch (value & MASK(3)) {
	    case PacketType0:
		function = (value >> 3) & MASK(3);
		address = (value >> 6) & MASK(23);
		fprintf(TDFXStreamFile,
			"FIFO[%d,0x%08x]: Packet type 0, func %s, Addr 0x%08x%s",
			chip,
			fifo_location,
			Packet0FunctionNames[function],
			address,
			(function == 0x4) ? "\n" : ":");
		if (function == 0x4) {
		    TDFXState.CurrentPacket = PacketType0;
		} else {
		    packetend = 1;
		}
		break;
	    case PacketType1:
		TDFXState.RegBase = (value >> 3) & MASK(8);
		chipnumber = (value >> 11) & MASK(3);
		is2d = (value >> 14) & MASK(1);
		TDFXState.AutoInc = (value >> 15) & MASK(1);
		TDFXState.NumWordsExpected = (value >> 16) & MASK(16);
		TDFXState.NumWordsSeen = 0;
		fprintf(TDFXStreamFile,
			"FIFO[%d,0x%08x]: Packet type 1, %d words, %sbase 0x%02x, chip %d, %sinc\n",
			chip,
			fifo_location,
			TDFXState.NumWordsExpected,
			is2d ? "2D" : "3D",
			TDFXState.RegBase,
			chipnumber,
			TDFXState.AutoInc ? "auto" : "no");
		if (TDFXState.NumWordsExpected == 0) {
		    fprintf(TDFXStreamFile,
			    "    Error!! Zero data size\n");
		    packetend = 1;
		} else {
		    TDFXState.CurrentPacket = PacketType1;
		}
		break;
	    case PacketType2:
		TDFXState.BitMask = (value >> 3) & MASK(29);
		fprintf(TDFXStreamFile,
			"FIFO[%d,0x%08x]: Packet type 2, mask 0x%08x\n",
			chip,
			fifo_location,
			TDFXState.BitMask);
		if (TDFXState.BitMask == 0) {
		    fprintf(TDFXStreamFile,
			    "    Error: register mask is zero\n");
		    packetend = 1;
		} else {
		    TDFXState.CurrentPacket = PacketType2;
		}
		break;
	    case PacketType3:
		TDFXState.Function  = (value >>  3) & MASK( 3);
		TDFXState.NumVerts  = (value >>  6) & MASK( 4);
		TDFXState.ParamMask = (value >> 10) & MASK(12);
		TDFXState.SMode     = (value >> 22) & MASK( 6);
		TDFXState.PC        = (value >> 28) & MASK( 1);
		TDFXState.Num       = (value >> 29) & MASK( 3);
		TDFXState.NumWordsExpected = 2;
		if (TDFXState.ParamMask & 0x1) {
		    TDFXState.NumWordsExpected
			+= TDFXState.PC ? 1 : 3;
		}
		if ((TDFXState.ParamMask & (0x1 << 1))
		    && !TDFXState.PC) {
		    TDFXState.NumWordsExpected += 1;
		}
		for (idx = 2; idx <= 7; idx += 1) {
		    if (TDFXState.ParamMask & (0x1 << idx)) {
			TDFXState.NumWordsExpected += 1;
		    }
		}
		TDFXState.NumWordsExpected *= TDFXState.NumVerts;
		TDFXState.CurrentPacket = PacketType3;
		fprintf(TDFXStreamFile,
			"FIFO[%d,0x%08x]: Packet type 3, function %s, %d verts, 0x%08x pmask,\n    %d Smode, %spacked color, %d pad\n",
			chip,
			fifo_location,
			Packet3FunctionNames[TDFXState.Function],
			TDFXState.NumVerts,
			TDFXState.ParamMask,
			TDFXState.SMode,
			TDFXState.PC ? "" : "un",
			TDFXState.Num);
		break;
	    case PacketType4:
		TDFXState.RegBase = (value >> 3) & MASK(8);
		chipnumber = (value >> 11) & MASK(3);
		is2d = (value >> 14) & MASK(1);
		TDFXState.BitMask = (value >> 15) & MASK(14);
		TDFXState.Num = (value >> 29) & MASK(3);
		fprintf(TDFXStreamFile,
			"FIFO[%d,0x%08x]: Packet type 4, mask 0x%08x, RegBase 0x%04x, %s, chip %d, Num %d\n",
			chip,
			fifo_location,
			TDFXState.BitMask,
			TDFXState.RegBase,
			is2d ? "2D" : "3D",
			chipnumber,
			TDFXState.Num);
		if (TDFXState.BitMask) {
		    TDFXState.CurrentPacket = PacketType4;
		} else {
		    fprintf(TDFXStreamFile,
			    "    Error!! zero bit mask\n");
		    packetend = 1;
		}
		break;
	    case PacketType5:
		TDFXState.NumWordsExpected = (value >> 3) & MASK(19);
		fprintf(TDFXStreamFile,
			"FIFO[%d,0x%08x]: Packet type 5, %d words expected\n",
			chip,
			fifo_location,
			TDFXState.NumWordsExpected);
		if (TDFXState.NumWordsExpected) {
		    TDFXState.CurrentPacket = PacketType5;
		} else {
		    fprintf(TDFXStreamFile,
			    "    Error!! Zero data size in type 5 packet\n");
		    packetend = 1;
		}
		break;
	    case PacketType6:
		fprintf(TDFXStreamFile,
			"FIFO[%d,0x%08x]: Packet type 6\n",
			chip,
			fifo_location);
		TDFXState.CurrentPacket = PacketType6;
		TDFXState.NumWordsExpected = 4;
		break;
	    case PacketType7:
		fprintf(TDFXStreamFile,
			"FIFO[%d, 0x%08x]: Packet type 7 (error)\n",
			chip,
			fifo_location);
		break;
	    }
	    break;
	case PacketType0:
	    fprintf(TDFXStreamFile,
		    "0x%08x\n",
		    value & MASK(11));
	    TDFXState.CurrentPacket = UnknownPacketType;
	    packetend = 1;
	    break;
	case PacketType1:
	    fprintf(TDFXStreamFile,
		    "    %s (0x%04x): 0x%08x\n",
		    "SillyRegister",
		    TDFXState.RegBase,
		    value);
	    if (TDFXState.AutoInc) {
		TDFXState.RegBase += 1;
	    }
	    TDFXState.CurrentPacket = UnknownPacketType;
	    packetend = 1;
	    break;
	case PacketType2:
	    for (bitnumber = 0;
		 (bitnumber < 29)
		     && !(TDFXState.BitMask & (1 << bitnumber));
		 bitnumber += 1);
	    if (bitnumber < 29) {
		fprintf(TDFXStreamFile,
			"    %25s (0x%04x): 0x%08x\n",
			Packet2RegisterNames[bitnumber],
			bitnumber + 2,
			value);
		TDFXState.BitMask &= ~(MASK(bitnumber + 1));
	    } else {
		fprintf(TDFXStreamFile,
			"Cannot find a set bit in 0x%08x\n",
			TDFXState.BitMask);
	    }
	    if (!TDFXState.BitMask) {
		TDFXState.CurrentPacket = UnknownPacketType;
		packetend = 1;
	    }
	    break;
	case PacketType3:
	    if (0 < TDFXState.NumWordsExpected) {
		fprintf(TDFXStreamFile,
			"    0x%08x\n",
			value);
		TDFXState.NumWordsExpected -= 1;
	    } else if (0 < TDFXState.Num) {
		fprintf(TDFXStreamFile,
			"    0x%08x (ignored)\n",
			value);
		TDFXState.Num -= 1;
	    }
	    if ((TDFXState.NumWordsExpected <= 0)
		|| (TDFXState.Num <= 0)) {
		TDFXState.CurrentPacket = UnknownPacketType;
		packetend = 1;
	    }
	    break;
	case PacketType4:
	    if (TDFXState.BitMask) {
		while (TDFXState.BitMask && !(TDFXState.BitMask & 0x1)) {
		    TDFXState.BitMask >>= 1;
		    TDFXState.RegBase += 1;
		}
		fprintf(TDFXStreamFile,
			"    0x%04x: 0x%08x\n",
			TDFXState.RegBase,
			value);
		TDFXState.BitMask >>= 1;
		TDFXState.RegBase += 1;
	    } else if (TDFXState.Num) {
		fprintf(TDFXStreamFile,
			"    0x%08x (ignored)\n",
			value);
		TDFXState.Num -= 1;
	    }
	    if (!TDFXState.BitMask && !TDFXState.Num) {
		TDFXState.CurrentPacket = UnknownPacketType;
		packetend = 1;
	    }
	    break;
	case PacketType5:
	case PacketType6:
#if	0
	    fprintf(TDFXStreamFile,
		    "    0x%08x\n",
		    value);
#endif
	    TDFXState.NumWordsExpected -= 1;
	    if (!TDFXState.NumWordsExpected) {
		TDFXState.CurrentPacket = UnknownPacketType;
		packetend = 1;
	    }
	    break;
	case PacketType7:
	    fprintf(TDFXStreamFile,
		    "FIFO[%d, 0x%08x]: Packet type 7 (Error)\n",
		    chip,
		    fifo_location);
	    TDFXState.CurrentPacket = UnknownPacketType;
	    packetend = 1;
	    break;
	}
	break;
    default:
	fprintf(TDFXStreamFile,
		"Bad Write Type %d\n",
		write_type);
	break;
    }
   /*
    * If this is the end of a packet, then
    * put in a delay.
    */
#if	0
    if (packetend) {
	TDFXPrintFIFORegisters("Packet End", pTDFX);
    }
#endif	/* 0 */
}
#endif /* defined(TDFX_PRINT_STREAM) */
