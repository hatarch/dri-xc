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
