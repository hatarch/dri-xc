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
struct tdfxRegisterDescr {
    char	*name;
    Bool         Partial;
    int          number;
    int          offset;
};

static const struct tdfxRegisterDescr h5SstRegNames[] = {
    {"status",                  1,   0, 0x000},
    {"intrCtrl",                1,   1, 0x004},
    {"vAx",                     0,   2, 0x008},
    {"vAy",                     0,   3, 0x00c},
    {"vBx",                     0,   4, 0x010},
    {"vBy",                     0,   5, 0x014},
    {"vCx",                     0,   6, 0x018},
    {"vCy",                     0,   7, 0x01c},
    {"r",                       0,   8, 0x020},
    {"g",                       0,   9, 0x024},
    {"b",                       0,  10, 0x028},
    {"z",                       0,  11, 0x02c},
    {"a",                       0,  12, 0x030},
    {"s",                       0,  13, 0x034},
    {"t",                       0,  14, 0x038},
    {"w",                       0,  15, 0x03c},
    {"drdx",                    0,  16, 0x040},
    {"dgdx",                    0,  17, 0x044},
    {"dbdx",                    0,  18, 0x048},
    {"dzdx",                    0,  19, 0x04c},
    {"dadx",                    0,  20, 0x050},
    {"dsdx",                    0,  21, 0x054},
    {"dtdx",                    0,  22, 0x058},
    {"dwdx",                    0,  23, 0x05c},
    {"drdy",                    0,  24, 0x060},
    {"dgdy",                    0,  25, 0x064},
    {"dbdy",                    0,  26, 0x068},
    {"dzdy",                    0,  27, 0x06c},
    {"dady",                    0,  28, 0x070},
    {"dsdy",                    0,  29, 0x074},
    {"dtdy",                    0,  30, 0x078},
    {"dwdy",                    0,  31, 0x07c},
    {"triangleCMD",             0,  32, 0x080},
    {"reservedA",               0,  33, 0x084},
    {"FvAx",                    0,  34, 0x088},
    {"FvAy",                    0,  35, 0x08c},
    {"FvBx",                    0,  36, 0x090},
    {"FvBy",                    0,  37, 0x094},
    {"FvCx",                    0,  38, 0x098},
    {"FvCy",                    0,  39, 0x09c},
    {"Fr",                      0,  40, 0x0a0},
    {"Fg",                      0,  41, 0x0a4},
    {"Fb",                      0,  42, 0x0a8},
    {"Fz",                      0,  43, 0x0ac},
    {"Fa",                      0,  44, 0x0b0},
    {"Fs",                      0,  45, 0x0b4},
    {"Ft",                      0,  46, 0x0b8},
    {"Fw",                      0,  47, 0x0bc},
    {"Fdrdx",                   0,  48, 0x0c0},
    {"Fdgdx",                   0,  49, 0x0c4},
    {"Fdbdx",                   0,  50, 0x0c8},
    {"Fdzdx",                   0,  51, 0x0cc},
    {"Fdadx",                   0,  52, 0x0d0},
    {"Fdsdx",                   0,  53, 0x0d4},
    {"Fdtdx",                   0,  54, 0x0d8},
    {"Fdwdx",                   0,  55, 0x0dc},
    {"Fdrdy",                   0,  56, 0x0e0},
    {"Fdgdy",                   0,  57, 0x0e4},
    {"Fdbdy",                   0,  58, 0x0e8},
    {"Fdzdy",                   0,  59, 0x0ec},
    {"Fdady",                   0,  60, 0x0f0},
    {"Fdsdy",                   0,  61, 0x0f4},
    {"Fdtdy",                   0,  62, 0x0f8},
    {"Fdwdy",                   0,  63, 0x0fc},
    {"FtriangleCMD",            0,  64, 0x100},
    {"fbzColorPath",            1,  65, 0x104},
    {"fogMode",                 1,  66, 0x108},
    {"alphaMode",               1,  67, 0x10c},
    {"fbzMode",                 1,  68, 0x110},
    {"lfbMode",                 1,  69, 0x114},
    {"clipLeftRight",           1,  70, 0x118},
    {"clipBottomTop",           1,  71, 0x11c},
    {"nopCMD",                  0,  72, 0x120},
    {"fastfillCMD",             0,  73, 0x124},
    {"swapbufferCMD",           0,  74, 0x128},
    {"fogColor",                1,  75, 0x12c},
    {"zaColor",                 1,  76, 0x130},
    {"chromaKey",               1,  77, 0x134},
    {"chromaRange",             1,  78, 0x138},
    {"userIntrCmd",             1,  79, 0x13c},
    {"stipple",                 1,  80, 0x140},
    {"c0",                      1,  81, 0x144},
    {"c1",                      1,  82, 0x148},
    {"fbiPixelsIn",             1,  83, 0x14c},
    {"fbiChromaFail",           1,  84, 0x150},
    {"fbiZfuncFail",            1,  85, 0x154},
    {"fbiAfuncFail",            1,  86, 0x158},
    {"fbiPixelsOut",            1,  87, 0x15c},
    {"fogTable00",              0,  88, 0x160},
    {"fogTable01",              0,  89, 0x164},
    {"fogTable02",              0,  90, 0x168},
    {"fogTable03",              0,  91, 0x16c},
    {"fogTable04",              0,  92, 0x170},
    {"fogTable05",              0,  93, 0x174},
    {"fogTable06",              0,  94, 0x178},
    {"fogTable07",              0,  95, 0x17c},
    {"fogTable08",              0,  96, 0x180},
    {"fogTable09",              0,  97, 0x184},
    {"fogTable0a",              0,  98, 0x188},
    {"fogTable0b",              0,  99, 0x18c},
    {"fogTable0c",              0, 100, 0x190},
    {"fogTable0d",              0, 101, 0x194},
    {"fogTable0e",              0, 102, 0x198},
    {"fogTable0f",              0, 103, 0x19c},
    {"fogTable10",              0, 104, 0x1a0},
    {"fogTable11",              0, 105, 0x1a4},
    {"fogTable12",              0, 106, 0x1a8},
    {"fogTable13",              0, 107, 0x1ac},
    {"fogTable14",              0, 108, 0x1b0},
    {"fogTable15",              0, 109, 0x1b4},
    {"fogTable16",              0, 110, 0x1b8},
    {"fogTable17",              0, 111, 0x1bc},
    {"fogTable18",              0, 112, 0x1c0},
    {"fogTable19",              0, 113, 0x1c4},
    {"fogTable1a",              0, 114, 0x1c8},
    {"fogTable1b",              0, 115, 0x1cc},
    {"fogTable1c",              0, 116, 0x1d0},
    {"fogTable1d",              0, 117, 0x1d4},
    {"fogTable1e",              0, 118, 0x1d8},
    {"fogTable1f",              0, 119, 0x1dc},
    {"renderMode",              1, 120, 0x1e0},
    {"stencilMode",             1, 121, 0x1e4},
    {"stencilOp" ,              1, 122, 0x1e8},
    {"colBufferAddr",           1, 123, 0x1ec},
    {"colBufferStride",         1, 124, 0x1f0},
    {"auxBufferAddr",           1, 125, 0x1f4},
    {"auxBufferStride",         1, 126, 0x1f8},
    {"fbiStenciltestFail",      1, 127, 0x1fc},
    {"clipLeftRight1",          1, 128, 0x200},
    {"clipBottomTop1",          1, 129, 0x204},
    {"combineMode",             1, 130, 0x208},
    {"sliCtrl",                 1, 131, 0x20c},
    {"aaCtrl",                  1, 132, 0x210},
    {"chipMask",                1, 133, 0x214},
    {"leftDesktopBuf",          1, 134, 0x218},
    {"reservedD5",              0, 135, 0x21c},
    {"reservedE0",              0, 136, 0x220},
    {"reservedE1",              0, 137, 0x224},
    {"reservedE2",              0, 138, 0x228},
    {"reservedE3",              0, 139, 0x22c},
    {"reservedE4",              0, 140, 0x230},
    {"reservedE5",              0, 141, 0x234},
    {"reservedE6",              0, 142, 0x238},
    {"reservedE7",              0, 143, 0x23c},
    {"reservedF0",              0, 144, 0x240},
    {"reservedF1",              0, 145, 0x244},
    {"reservedF2",              0, 146, 0x248},
    {"swapBufferPend",          1, 147, 0x24c},
    {"leftOverlayBuf",          1, 148, 0x250},
    {"rightOverlayBuf",         1, 149, 0x254},
    {"fbiSwapHistory",          1, 150, 0x258},
    {"fbiTrianglesOut",         1, 151, 0x25c},
    {"sSetupMode",              1, 152, 0x260},
    {"sVx",                     0, 153, 0x264},
    {"sVy",                     0, 154, 0x268},
    {"sARGB",                   0, 155, 0x26c},
    {"sRed",                    0, 156, 0x270},
    {"sGreen",                  0, 157, 0x274},
    {"sBlue",                   0, 158, 0x278},
    {"sAlpha",                  0, 159, 0x27c},
    {"sVz",                     0, 160, 0x280},
    {"sOowfbi",                 0, 161, 0x284},
    {"sOow0",                   0, 162, 0x288},
    {"sSow0",                   0, 163, 0x28c},
    {"sTow0",                   0, 164, 0x290},
    {"sOow1",                   0, 165, 0x294},
    {"sSow1",                   0, 166, 0x298},
    {"sTow1",                   0, 167, 0x29c},
    {"sDrawTriCMD",             0, 168, 0x2a0},
    {"sBeginTriCMD",            0, 169, 0x2a4},
    {"reservedG0",              0, 170, 0x2a8},
    {"reservedG1",              0, 171, 0x2ac},
    {"reservedG2",              0, 172, 0x2b0},
    {"reservedG3",              0, 173, 0x2b4},
    {"reservedG4",              0, 174, 0x2b8},
    {"reservedG5",              0, 175, 0x2bc},
    {"reservedH0",              0, 176, 0x2c0},
    {"reservedH1",              0, 177, 0x2c4},
    {"reservedH2",              0, 178, 0x2c8},
    {"reservedH3",              0, 179, 0x2cc},
    {"reservedH4",              0, 180, 0x2d0},
    {"reservedH5",              0, 181, 0x2d4},
    {"reservedH6",              0, 182, 0x2d8},
    {"reservedH7",              0, 183, 0x2dc},
    {"reservedI0",              0, 184, 0x2e0},
    {"reservedI1",              0, 185, 0x2e4},
    {"reservedI2",              0, 186, 0x2e8},
    {"reservedI3",              0, 187, 0x2ec},
    {"reservedI4",              0, 188, 0x2f0},
    {"reservedI5",              0, 189, 0x2f4},
    {"reservedI6",              0, 190, 0x2f8},
    {"reservedI7",              0, 191, 0x2fc},
    {"textureMode",             1, 192, 0x300},
    {"tLOD",                    1, 193, 0x304},
    {"tDetail",                 1, 194, 0x308},
    {"texBaseAddr",             1, 195, 0x30c},
    {"texBaseAddr1",            1, 196, 0x310},
    {"texBaseAddr2",            1, 197, 0x314},
    {"texBaseAddr38",           1, 198, 0x318},
    {"trexInit0",               1, 199, 0x31c},
    {"trexInit1",               1, 200, 0x320},
    {"nccTable0-0",             0, 201, 0x324},
    {"nccTable0-1",             0, 202, 0x328},
    {"nccTable0-2",             0, 203, 0x32c},
    {"nccTable0-3",             0, 204, 0x330},
    {"nccTable0-4",             0, 205, 0x334},
    {"nccTable0-5",             0, 206, 0x338},
    {"nccTable0-6",             0, 207, 0x33c},
    {"nccTable0-7",             0, 208, 0x340},
    {"nccTable0-8",             0, 209, 0x344},
    {"nccTable0-9",             0, 210, 0x348},
    {"nccTable0-a",             0, 211, 0x34c},
    {"nccTable0-b",             0, 212, 0x350},
    {"nccTable1-0",             0, 213, 0x354},
    {"nccTable1-1",             0, 214, 0x358},
    {"nccTable1-2",             0, 215, 0x35c},
    {"nccTable1-3",             0, 216, 0x360},
    {"nccTable1-4",             0, 217, 0x364},
    {"nccTable1-5",             0, 218, 0x368},
    {"nccTable1-6",             0, 219, 0x36c},
    {"nccTable1-7",             0, 220, 0x370},
    {"nccTable1-8",             0, 221, 0x374},
    {"nccTable1-9",             0, 222, 0x378},
    {"nccTable1-a",             0, 223, 0x37c},
    {"nccTable1-b",             0, 224, 0x380},
    {"tChromaKeyMin",           1, 225, 0x384},
    {"tChromaKeyMax",           1, 226, 0x388},
};

static const struct tdfxRegisterDescr h5SstIORegNames[] = {     
    {"status",                  1,   0, 0x000},
    {"pciInit0",                1,   1, 0x004},
    {"sipMonitor",              1,   2, 0x008},
    {"lfbMemoryConfig",         1,   3, 0x00c},
    {"miscInit0",               1,   4, 0x010},
    {"miscInit1",               1,   5, 0x014},
    {"dramInit0",               1,   6, 0x018},
    {"dramInit1",               1,   7, 0x01c},
    {"agpInit",                 1,   8, 0x020},
    {"tmuGbeInit",              1,   9, 0x024},
    {"vgaInit0",                1,  10, 0x028},
    {"vgaInit1",                1,  11, 0x02c},
    {"dramCommand",             1,  12, 0x030},
    {"dramData",                1,  13, 0x034},
    {"reservedZ0",              0,  14, 0x038},
    {"reservedZ0",              0,  15, 0x03c},
    {"pllCtrl0",                1,  16, 0x040},
    {"pllCtrl1",                1,  17, 0x044},
    {"pllCtrl2",                1,  18, 0x048},
    {"dacMode",                 1,  19, 0x04c},
    {"dacAddr",                 1,  20, 0x050},
    {"dacData",                 1,  21, 0x054},
    {"vidMaxRGBDelta",          1,  22, 0x058},
    {"vidProcCfg",              1,  23, 0x05c},
    {"hwCurPatAddr",            1,  24, 0x060},
    {"hwCurLoc",                1,  25, 0x064},
    {"hwCurC0",                 1,  26, 0x068},
    {"hwCurC1",                 1,  27, 0x06c},
    {"vidInFormat",             1,  28, 0x070},
    {"vidInStatus",             1,  29, 0x074},
    {"vidSerialParallelPort",   1,  30, 0x078},
    {"vidInXDecimDeltas",       1,  31, 0x07c},
    {"vidInDecimInitErrs",      1,  32, 0x080},
    {"vidInYDecimDeltas",       1,  33, 0x084},
    {"vidPixelBufThold",        1,  34, 0x088},
    {"vidChromaMin",            1,  35, 0x08c},
    {"vidChromaMax",            1,  36, 0x090},
    {"vidCurrentLine",          1,  37, 0x094},
    {"vidScreenSize",           1,  38, 0x098},
    {"vidOverlayStartCoords",   1,  39, 0x09c},
    {"vidOverlayEndScreenCoord",1,  40, 0x0a0},
    {"vidOverlayDudx",          1,  41, 0x0a4},
    {"vidOverlayDudxOffsetSrcWidth",1,  42, 0x0a8},
    {"vidOverlayDvdy",          1,  43, 0x0ac},
    {"vgaRegister[0]",          0,  44, 0x0b0},
    {"vgaRegister[1]",          0,  45, 0x0b4},
    {"vgaRegister[2]",          0,  46, 0x0b8},
    {"vgaRegister[3]",          0,  47, 0x0bc},
    {"vgaRegister[4]",          0,  48, 0x0c0},
    {"vgaRegister[5]",          0,  49, 0x0c4},
    {"vgaRegister[6]",          0,  50, 0x0c8},
    {"vgaRegister[7]",          0,  51, 0x0cc},
    {"vgaRegister[8]",          0,  52, 0x0d0},
    {"vgaRegister[9]",          0,  53, 0x0d4},
    {"vgaRegister[a]",          0,  54, 0x0d8},
    {"vgaRegister[b]",          0,  55, 0x0dc},
    {"vidOverlayDvdyOffset",    1,  56, 0x0e0},
    {"vidDesktopStartAddr",     1,  57, 0x0e4},
    {"vidDesktopOverlayStride", 1,  58, 0x0e8},
    {"vidInAddr0",              1,  59, 0x0ec},
    {"vidInAddr1",              1,  60, 0x0f0},
    {"vidInAddr2",              1,  61, 0x0f4},
    {"vidInStride",             1,  62, 0x0f8},
    {"vidCurrOverlayStartAddr", 1,  63, 0x0fc},
};

void
TDFXDumpRegisters(ScrnInfoPtr pScrn, int which, Bool partial)
{
    char *regname;
    int idx;
    TDFXPtr pTDFX;
    
    pTDFX = TDFXPTR(pScrn);
    xf86DrvMsg(pScrn->scrnIndex, X_INFO,
               "Registers (MMIO[0] == 0x%08x)\n",
               pTDFX->MMIOBase[0]);
    if (which & TDFX_BASE_REGDUMP) {
        xf86DrvMsg(pScrn->scrnIndex, X_INFO, "Base Registers:\n");
        for (idx = 0;
             idx < sizeof(h5SstIORegNames)/sizeof(h5SstIORegNames[0]);
             idx += 1) {
            if (!partial || h5SstIORegNames[idx].Partial) {
                xf86DrvMsg(pScrn->scrnIndex, X_INFO,
                           "    %15s: 0x%08x\n",
                           h5SstIORegNames[idx].name,
                           pTDFX->readChipLong(pTDFX, 0,
                                               h5SstIORegNames[idx].offset));
            }
        }
    }
    if (which & TDFX_3D_REGDUMP) {
        xf86DrvMsg(pScrn->scrnIndex, X_INFO, "3D Registers:\n");
        for (idx = 0;
             idx < sizeof(h5SstRegNames)/sizeof(h5SstRegNames[0]);
             idx += 1) {
            if (!partial || h5SstRegNames[idx].Partial) {
                xf86DrvMsg(pScrn->scrnIndex, X_INFO,
                           "    %15s: 0x%08x\n",
                           h5SstRegNames[idx].name,
                           pTDFX->readChipLong(pTDFX, 0,
                                               SST_3D_OFFSET
                                               + h5SstRegNames[idx].offset));
            }
        }
    }
}
#endif	/* TDFX_REGISTER_DEBUG */
