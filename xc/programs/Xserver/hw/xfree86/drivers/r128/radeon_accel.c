/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc. and VA Linux Systems, Inc.,
                                         Sunnyvale, California.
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
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *   Rickard E. Faith <faith@valinux.com>
 *
 * Credits:
 *
 *   Thanks to Ani Joshi <ajoshi@shell.unixbox.com> for providing source
 *   code to his Radeon driver.  Portions of this file are based on the
 *   initialization code for that driver.
 *
 * References:
 *
 * !!!! FIXME !!!!
 *   RAGE 128 VR/ RAGE 128 GL Register Reference Manual (Technical
 *   Reference Manual P/N RRG-G04100-C Rev. 0.04), ATI Technologies: April
 *   1999.
 *
 *   RAGE 128 Software Development Manual (Technical Reference Manual P/N
 *   SDK-G04000 Rev. 0.01), ATI Technologies: June 1999.
 *
 * Notes on unimplemented XAA optimizations:
 *
 * !!!! FIXME !!!!
 *   SolidFillTrap: This will probably work if we can compute the correct
 *                  Bresenham error values.
 *   TwoPointLine:  The Rage 128 supports Bresenham lines instead.
 *   DashedLine with non-power-of-two pattern length: Apparently, there is
 *                  no way to set the length of the pattern -- it is always
 *                  assumed to be 8 or 32 (or 1024?).
 *   ScreenToScreenColorExpandFill: See p. 4-17 of the Technical Reference
 *                  Manual where it states that monochrome expansion of frame
 *                  buffer data is not supported.
 *   CPUToScreenColorExpandFill, direct: The implementation here uses a hybrid
 *                  direct/indirect method.  If we had more data registers,
 *                  then we could do better.  If XAA supported a trigger write
 *                  address, the code would be simpler.
 *   Color8x8PatternFill: Apparently, an 8x8 color brush cannot take an 8x8
 *                  pattern from frame buffer memory.
 *   ImageWrites:   The direct method isn't supported because XAA does not
 *                  support a final trigger register write.  The indirect
 *                  method slows down common operations.  Perhaps additional
 *                  XAA flags to use this only for some operations would help.
 *
 */

#define RADEON_CLIPPING   1
#define RADEON_IMAGEWRITE 0	/* Indirect image write is slow        */
#define RADEON_TRAPEZOIDS 0	/* Trapezoids don't work               */

				/* X and server generic header files */
#include "Xarch.h"
#include "xf86.h"
#include "xf86_ansic.h"
#include "xf86_OSproc.h"
#include "xf86fbman.h"

				/* Line support */
#include "miline.h"

				/* XAA and cursor support */
#include "xaa.h"
#include "xf86Cursor.h"

				/* PCI support */
#include "xf86PciInfo.h"
#include "xf86Pci.h"

				/* DDC support */
#include "xf86DDC.h"

				/* DRI support */
#ifdef XF86DRI
#include "GL/glxint.h"
#include "xf86drm.h"
#include "sarea.h"
#define _XF86DRI_SERVER_
#include "xf86dri.h"
#include "dri.h"
#include "radeon_dri.h"
#include "radeon_dripriv.h"
#include "radeon_sarea.h"
#endif

				/* Driver data structures */
#include "radeon.h"
#include "radeon_reg.h"

static struct {
    int rop;
    int pattern;
} RADEON_ROP[] = {
    { RADEON_ROP3_ZERO, RADEON_ROP3_ZERO }, /* GXclear        */
    { RADEON_ROP3_DSa,  RADEON_ROP3_DPa  }, /* Gxand          */
    { RADEON_ROP3_SDna, RADEON_ROP3_PDna }, /* GXandReverse   */
    { RADEON_ROP3_S,    RADEON_ROP3_P    }, /* GXcopy         */
    { RADEON_ROP3_DSna, RADEON_ROP3_DPna }, /* GXandInverted  */
    { RADEON_ROP3_D,    RADEON_ROP3_D    }, /* GXnoop         */
    { RADEON_ROP3_DSx,  RADEON_ROP3_DPx  }, /* GXxor          */
    { RADEON_ROP3_DSo,  RADEON_ROP3_DPo  }, /* GXor           */
    { RADEON_ROP3_DSon, RADEON_ROP3_DPon }, /* GXnor          */
    { RADEON_ROP3_DSxn, RADEON_ROP3_PDxn }, /* GXequiv        */
    { RADEON_ROP3_Dn,   RADEON_ROP3_Dn   }, /* GXinvert       */
    { RADEON_ROP3_SDno, RADEON_ROP3_PDno }, /* GXorReverse    */
    { RADEON_ROP3_Sn,   RADEON_ROP3_Pn   }, /* GXcopyInverted */
    { RADEON_ROP3_DSno, RADEON_ROP3_DPno }, /* GXorInverted   */
    { RADEON_ROP3_DSan, RADEON_ROP3_DPan }, /* GXnand         */
    { RADEON_ROP3_ONE,  RADEON_ROP3_ONE  }  /* GXset          */
};

/* Flush all dirty data in the Pixel Cache to memory. */
void RADEONEngineFlush(ScrnInfoPtr pScrn)
{
#if 0 /* Radeon doesn't have these registers - Are they elsewhere ? */
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    OUTREGP(RADEON_PC_NGUI_CTLSTAT, RADEON_PC_FLUSH_ALL, ~RADEON_PC_FLUSH_ALL);
    for (i = 0; i < RADEON_TIMEOUT; i++) {
	if (!(INREG(RADEON_PC_NGUI_CTLSTAT) & RADEON_PC_BUSY)) break;
    }
#endif
}

/* Reset graphics card to known state. */
void RADEONEngineReset(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    CARD32        clock_cntl_index;
    CARD32        mclk_cntl;
    CARD32        gen_reset_cntl;
	
    RADEONEngineFlush(pScrn);
    
    clock_cntl_index = INREG(RADEON_CLOCK_CNTL_INDEX);
    mclk_cntl        = INPLL(pScrn, RADEON_MCLK_CNTL);

    OUTPLL(RADEON_MCLK_CNTL, (mclk_cntl |
			      RADEON_FORCE_GCP |
			      RADEON_FORCE_PIPE3D_CP));

    gen_reset_cntl   = INREG(RADEON_GEN_RESET_CNTL);

    OUTREG(RADEON_GEN_RESET_CNTL, gen_reset_cntl | RADEON_SOFT_RESET_GUI);
    INREG(RADEON_GEN_RESET_CNTL);
    OUTREG(RADEON_GEN_RESET_CNTL, gen_reset_cntl & ~RADEON_SOFT_RESET_GUI);
    INREG(RADEON_GEN_RESET_CNTL);

    OUTPLL(RADEON_MCLK_CNTL,        mclk_cntl);
    OUTREG(RADEON_CLOCK_CNTL_INDEX, clock_cntl_index);
    OUTREG(RADEON_GEN_RESET_CNTL,   gen_reset_cntl);

#ifdef XF86DRI
    if (RADEONCP_USE_RING_BUFFER(info->CPMode)) RADEONCPResetRing(pScrn);
#endif
}

/* The FIFO has 64 slots.  This routines waits until at least `entries' of
   these slots are empty. */
void RADEONWaitForFifoFunction(ScrnInfoPtr pScrn, int entries)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    for (;;) {
	for (i = 0; i < RADEON_TIMEOUT; i++) {
	    info->fifo_slots =
		INREG(RADEON_GUI_STAT) & RADEON_GUI_FIFOCNT_MASK;
	    if (info->fifo_slots >= entries) return;
	}
	RADEONTRACE(("FIFO timed out: %d entries, stat=0x%08x, probe=0x%08x\n",
		     INREG(RADEON_GUI_STAT) & RADEON_GUI_FIFOCNT_MASK,
		     INREG(RADEON_GUI_STAT),
		     INREG(RADEON_GUI_PROBE)));
	xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
		   "FIFO timed out, resetting engine...\n");
	RADEONEngineReset(pScrn);
#ifdef XF86DRI
	if (info->CP2D) RADEONCPStart(pScrn);
#endif
    }
}

/* Wait for the graphics engine to be completely idle: the FIFO has
   drained, the Pixel Cache is flushed, and the engine is idle.  This is a
   standard "sync" function that will make the hardware "quiescent". */
void RADEONWaitForIdle(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           i;

    info->dp_gui_master_cntl &= ~RADEON_GMC_DST_CLIPPING;

    RADEONWaitForFifoFunction(pScrn, 64);

    for (;;) {
	for (i = 0; i < RADEON_TIMEOUT; i++) {
	    if (!(INREG(RADEON_GUI_STAT) & RADEON_GUI_ACTIVE)) {
		RADEONEngineFlush(pScrn);
		return;
	    }
	}
	RADEONTRACE(("Idle timed out: %d entries, stat=0x%08x, probe=0x%08x\n",
		     INREG(RADEON_GUI_STAT) & RADEON_GUI_FIFOCNT_MASK,
		     INREG(RADEON_GUI_STAT),
		     INREG(RADEON_GUI_PROBE)));
	xf86DrvMsg(pScrn->scrnIndex, X_ERROR,
		   "Idle timed out, resetting engine...\n");
	RADEONEngineReset(pScrn);
#ifdef XF86DRI
	if (info->CP2D) RADEONCPStart(pScrn);
#endif
    }
}

/* Setup for XAA SolidFill. */
static void RADEONSetupForSolidFill(ScrnInfoPtr pScrn,
				    int color, int rop, unsigned int planemask)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONWaitForFifo(pScrn, 4);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_SOLID_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR
				       | RADEON_ROP[rop].pattern));
    OUTREG(RADEON_DP_BRUSH_FRGD_CLR,  color);
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    OUTREG(RADEON_DP_CNTL,            (RADEON_DST_X_LEFT_TO_RIGHT
				       | RADEON_DST_Y_TOP_TO_BOTTOM));
}

/* Subsequent XAA SolidFillRect.

   Tests: xtest CH06/fllrctngl, xterm
*/
static void  RADEONSubsequentSolidFillRect(ScrnInfoPtr pScrn,
					   int x, int y, int w, int h)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONWaitForFifo(pScrn, 2);
    OUTREG(RADEON_DST_Y_X,          (y << 16) | x);
    OUTREG(RADEON_DST_WIDTH_HEIGHT, (w << 16) | h);
}

/* Setup for XAA solid lines. */
static void RADEONSetupForSolidLine(ScrnInfoPtr pScrn, 
				    int color, int rop, unsigned int planemask)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONWaitForFifo(pScrn, 3);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_SOLID_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR
				       | RADEON_ROP[rop].pattern));
    OUTREG(RADEON_DP_BRUSH_FRGD_CLR,  color);
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
}


/* Subsequent XAA solid Bresenham line.

   Tests: xtest CH06/drwln, ico, Mark Vojkovich's linetest program
   
   [See http://www.xfree86.org/devel/archives/devel/1999-Jun/0102.shtml for
   Mark Vojkovich's linetest program, posted 2Jun99 to devel@xfree86.org.]

   x11perf -line500
                               1024x768@76Hz   1024x768@76Hz
			                8bpp           32bpp
   not used:                     39700.0/sec     34100.0/sec
   used:                         47600.0/sec     36800.0/sec
*/
static void RADEONSubsequentSolidBresenhamLine(ScrnInfoPtr pScrn,
					       int x, int y,
					       int major, int minor,
					       int err, int len, int octant)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           flags       = 0;

    if (octant & YMAJOR)         flags |= RADEON_DST_Y_MAJOR;
    if (!(octant & XDECREASING)) flags |= RADEON_DST_X_DIR_LEFT_TO_RIGHT;
    if (!(octant & YDECREASING)) flags |= RADEON_DST_Y_DIR_TOP_TO_BOTTOM;
			      
    RADEONWaitForFifo(pScrn, 6);
    OUTREG(RADEON_DP_CNTL_XDIR_YDIR_YMAJOR, flags);
    OUTREG(RADEON_DST_Y_X,                  (y << 16) | x);
    OUTREG(RADEON_DST_BRES_ERR,             err);
    OUTREG(RADEON_DST_BRES_INC,             minor);
    OUTREG(RADEON_DST_BRES_DEC,             -major);
    OUTREG(RADEON_DST_BRES_LNTH,            len);
}

/* Subsequent XAA solid horizontal and vertical lines

   1024x768@76Hz 8bpp
                             Without             With
   x11perf -hseg500      87600.0/sec     798000.0/sec
   x11perf -vseg500      38100.0/sec      38000.0/sec
*/
static void RADEONSubsequentSolidHorVertLine(ScrnInfoPtr pScrn,
					     int x, int y, int len, int dir )
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONWaitForFifo(pScrn, 1);
    OUTREG(RADEON_DP_CNTL, (RADEON_DST_X_LEFT_TO_RIGHT
			    | RADEON_DST_Y_TOP_TO_BOTTOM));

    if (dir == DEGREES_0) {
	RADEONSubsequentSolidFillRect(pScrn, x, y, len, 1);
    } else {
	RADEONSubsequentSolidFillRect(pScrn, x, y, 1, len);
    }
}

/* Setup for XAA dashed lines.

   Tests: xtest CH05/stdshs, XFree86/drwln

   NOTE: Since we can only accelerate lines with power-of-2 patterns of
   length <= 32, these x11perf numbers are not representative of the
   speed-up on appropriately-sized patterns.
   
   1024x768@76Hz 8bpp
                             Without             With
   x11perf -dseg100     218000.0/sec     222000.0/sec
   x11perf -dline100    215000.0/sec     221000.0/sec
   x11perf -ddline100   178000.0/sec     180000.0/sec
*/
static void RADEONSetupForDashedLine(ScrnInfoPtr pScrn,
				     int fg, int bg,
				     int rop, unsigned int planemask,
				     int length, unsigned char *pattern)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    CARD32        pat         = *(CARD32 *)pattern;

    switch (length) {
    case  2: pat |= pat <<  2;	/* fall through */
    case  4: pat |= pat <<  4;	/* fall through */
    case  8: pat |= pat <<  8;	/* fall through */
    case 16: pat |= pat << 16;
    }
    
    RADEONWaitForFifo(pScrn, 5);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | (bg == -1
					  ? RADEON_GMC_BRUSH_32x1_MONO_FG_LA
					  : RADEON_GMC_BRUSH_32x1_MONO_FG_BG)
				       | RADEON_ROP[rop].pattern
				       | RADEON_GMC_BYTE_LSB_TO_MSB));
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    OUTREG(RADEON_DP_BRUSH_FRGD_CLR,  fg);
    OUTREG(RADEON_DP_BRUSH_BKGD_CLR,  bg);
    OUTREG(RADEON_BRUSH_DATA0,        pat);
}

/* Subsequent XAA dashed line. */
static void RADEONSubsequentDashedBresenhamLine(ScrnInfoPtr pScrn,
						int x1, int y1,
						int major, int minor,
						int err, int len, int octant,
						int phase)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           flags       = 0;

    if (octant & YMAJOR)         flags |= RADEON_DST_Y_MAJOR;
    if (!(octant & XDECREASING)) flags |= RADEON_DST_X_DIR_LEFT_TO_RIGHT;
    if (!(octant & YDECREASING)) flags |= RADEON_DST_Y_DIR_TOP_TO_BOTTOM;

    RADEONWaitForFifo(pScrn, 7);
    OUTREG(RADEON_DP_CNTL_XDIR_YDIR_YMAJOR, flags);
    OUTREG(RADEON_DST_Y_X,                  (y1 << 16) | x1);
    OUTREG(RADEON_BRUSH_Y_X,                (phase << 16) | phase);
    OUTREG(RADEON_DST_BRES_ERR,             err);
    OUTREG(RADEON_DST_BRES_INC,             minor);
    OUTREG(RADEON_DST_BRES_DEC,             -major);
    OUTREG(RADEON_DST_BRES_LNTH,            len);
}

#if RADEON_TRAPEZOIDS
				/* This doesn't work.  Except in the
                                   lower-left quadrant, all of the pixel
                                   errors appear to be because eL and eR
                                   are not correct.  Drawing from right to
                                   left doesn't help.  Be aware that the
                                   non-_SUB registers set the sub-pixel
                                   values to 0.5 (0x08), which isn't what
                                   XAA wants. */
/* Subsequent XAA SolidFillTrap.  XAA always passes data that assumes we
   fill from top to bottom, so dyL and dyR are always non-negative. */
static void RADEONSubsequentSolidFillTrap(ScrnInfoPtr pScrn, int y, int h, 
					  int left, int dxL, int dyL, int eL,
					  int right, int dxR, int dyR, int eR)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int           flags       = 0;
    int           Lymajor     = 0;
    int           Rymajor     = 0;
    int           origdxL     = dxL;
    int           origdxR     = dxR;

    RADEONTRACE(("Trap %d %d; L %d %d %d %d; R %d %d %d %d\n",
		 y, h,
		 left, dxL, dyL, eL,
		 right, dxR, dyR, eR));

    if (dxL < 0)    dxL = -dxL; else flags |= (1 << 0) /* | (1 << 8) */;
    if (dxR < 0)    dxR = -dxR; else flags |= (1 << 6);

    RADEONWaitForFifo(pScrn, 11);

#if 1
    OUTREG(RADEON_DP_CNTL,            flags | (1 << 1) | (1 << 7));
    OUTREG(RADEON_DST_Y_SUB,          ((y) << 4) | 0x0 );
    OUTREG(RADEON_DST_X_SUB,          ((left) << 4)|0x0);
    OUTREG(RADEON_TRAIL_BRES_ERR,     eR-dxR);
    OUTREG(RADEON_TRAIL_BRES_INC,     dxR);
    OUTREG(RADEON_TRAIL_BRES_DEC,     -dyR);
    OUTREG(RADEON_TRAIL_X_SUB,        ((right) << 4) | 0x0);
    OUTREG(RADEON_LEAD_BRES_ERR,      eL-dxL);
    OUTREG(RADEON_LEAD_BRES_INC,      dxL);
    OUTREG(RADEON_LEAD_BRES_DEC,      -dyL);
    OUTREG(RADEON_LEAD_BRES_LNTH_SUB, ((h) << 4) | 0x00);
#else
    OUTREG(RADEON_DP_CNTL,            flags | (1 << 1) );
    OUTREG(RADEON_DST_Y_SUB,          (y << 4));
    OUTREG(RADEON_DST_X_SUB,          (right << 4));
    OUTREG(RADEON_TRAIL_BRES_ERR,     eL);
    OUTREG(RADEON_TRAIL_BRES_INC,     dxL);
    OUTREG(RADEON_TRAIL_BRES_DEC,     -dyL);
    OUTREG(RADEON_TRAIL_X_SUB,        (left << 4) | 0);
    OUTREG(RADEON_LEAD_BRES_ERR,      eR);
    OUTREG(RADEON_LEAD_BRES_INC,      dxR);
    OUTREG(RADEON_LEAD_BRES_DEC,      -dyR);
    OUTREG(RADEON_LEAD_BRES_LNTH_SUB, h << 4);
#endif
}
#endif

#if RADEON_CLIPPING
/* Setup for XAA clipping rectangle.

   Tests: xtest CH06/drwrctngl

   These x11perf data show why we don't use clipping for lines.  Clipping
   can improve performance for other functions.
   
   1024x768@76 8bpp
                             Without           With
   x11perf -seg100c1    241000.0/sec   185000.0/sec
   x11perf -seg100c2    238000.0/sec   154000.0/sec
   x11perf -seg100c3    194000.0/sec   132000.0/sec

*/
static void RADEONSetClippingRectangle(ScrnInfoPtr pScrn,
				       int left, int top,
				       int right, int bottom)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    if (left > 8191 || top > 8191 || right > 8191 || bottom > 8191
	|| left < 0 || top < 0 || right < 0 || bottom < 0
	|| left > 4000 || right > 4000 || top > 4000 || bottom > 4000
	|| left >= right || top >= bottom)
	RADEONTRACE(("Clip %d %d %d %d ************************************\n",
		     left, top, right, bottom));

    info->dp_gui_master_cntl |= RADEON_GMC_DST_CLIPPING;
    RADEONWaitForFifo(pScrn,       2);
    OUTREG(RADEON_SC_TOP_LEFT,     (top << 16)    | left);
    OUTREG(RADEON_SC_BOTTOM_RIGHT, (bottom << 16) | right);
}

static void RADEONDisableClipping (ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    
    info->dp_gui_master_cntl &= ~RADEON_GMC_DST_CLIPPING;
}
#endif

/* Setup for XAA screen-to-screen copy.

   Tests: xtest CH06/fllrctngl (also tests transparency).
*/
static void RADEONSetupForScreenToScreenCopy(ScrnInfoPtr pScrn,
					     int xdir, int ydir, int rop,
					     unsigned int planemask,
					     int trans_color)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    info->xdir = xdir;
    info->ydir = ydir;
    RADEONWaitForFifo(pScrn, 3);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_SOLID_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR
				       | RADEON_ROP[rop].rop
				       | RADEON_DP_SRC_SOURCE_MEMORY));
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    OUTREG(RADEON_DP_CNTL,            ((xdir >= 0
					? RADEON_DST_X_LEFT_TO_RIGHT
					: 0)
				       | (ydir >= 0
					  ? RADEON_DST_Y_TOP_TO_BOTTOM
					  : 0)));

    if (trans_color != -1) {
				/* Set up for transparency */
	RADEONWaitForFifo(pScrn, 3);
	OUTREG(RADEON_CLR_CMP_CLR_SRC, trans_color);
	OUTREG(RADEON_CLR_CMP_MASK,    RADEON_CLR_CMP_MSK);
	OUTREG(RADEON_CLR_CMP_CNTL,    (RADEON_SRC_CMP_NEQ_COLOR
					| RADEON_CLR_CMP_SRC_SOURCE));
    }
}

/* Subsequent XAA screen-to-screen copy. */
static void RADEONSubsequentScreenToScreenCopy(ScrnInfoPtr pScrn,
					       int x1, int y1,
					       int x2, int y2,
					       int w, int h)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    if (info->xdir < 0) x1 += w - 1, x2 += w - 1;
    if (info->ydir < 0) y1 += h - 1, y2 += h - 1;
    
    RADEONWaitForFifo(pScrn, 3);
    OUTREG(RADEON_SRC_Y_X,          (y1 << 16) | x1);
    OUTREG(RADEON_DST_Y_X,          (y2 << 16) | x2);
    OUTREG(RADEON_DST_HEIGHT_WIDTH, (h << 16) | w);
}

/* Setup for XAA mono 8x8 pattern color expansion.  Patterns with
   transparency use `bg == -1'.  This routine is only used if the XAA
   pixmap cache is turned on.

   Tests: xtest XFree86/fllrctngl (no other test will test this routine with
                                   both transparency and non-transparency)

   1024x768@76Hz 8bpp
                             Without             With
   x11perf -srect100     38600.0/sec      85700.0/sec
   x11perf -osrect100    38600.0/sec      85700.0/sec
*/
static void RADEONSetupForMono8x8PatternFill(ScrnInfoPtr pScrn,
					     int patternx, int patterny,
					     int fg, int bg, int rop,
					     unsigned int planemask)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONWaitForFifo(pScrn, 6);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | (bg == -1
					  ? RADEON_GMC_BRUSH_8X8_MONO_FG_LA
					  : RADEON_GMC_BRUSH_8X8_MONO_FG_BG)
				       | RADEON_ROP[rop].pattern
				       | RADEON_GMC_BYTE_LSB_TO_MSB));
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    OUTREG(RADEON_DP_BRUSH_FRGD_CLR,  fg);
    OUTREG(RADEON_DP_BRUSH_BKGD_CLR,  bg);
    OUTREG(RADEON_BRUSH_DATA0,        patternx);
    OUTREG(RADEON_BRUSH_DATA1,        patterny);
}

/* Subsequent XAA 8x8 pattern color expansion.  Because they are used in
   the setup function, `patternx' and `patterny' are not used here. */
static void RADEONSubsequentMono8x8PatternFillRect(ScrnInfoPtr pScrn,
						   int patternx, int patterny,
						   int x, int y, int w, int h)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONWaitForFifo(pScrn, 3);
    OUTREG(RADEON_BRUSH_Y_X,        (patterny << 8) | patternx);
    OUTREG(RADEON_DST_Y_X,          (y << 16) | x);
    OUTREG(RADEON_DST_HEIGHT_WIDTH, (h << 16) | w);
}

#if 0
/* Setup for XAA color 8x8 pattern fill.

   Tests: xtest XFree86/fllrctngl (with Mono8x8PatternFill off)
*/
static void RADEONSetupForColor8x8PatternFill(ScrnInfoPtr pScrn,
					      int patx, int paty,
					      int rop, unsigned int planemask,
					      int trans_color)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONTRACE(("Color8x8 %d %d %d\n", trans_color, patx, paty));
    
    RADEONWaitForFifo(pScrn, 2);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_8x8_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR
				       | RADEON_ROP[rop].rop
				       | RADEON_DP_SRC_SOURCE_MEMORY));
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    
    if (trans_color != -1) {
				/* Set up for transparency */
	RADEONWaitForFifo(pScrn, 3);
	OUTREG(RADEON_CLR_CMP_CLR_SRC, trans_color);
	OUTREG(RADEON_CLR_CMP_MASK,    RADEON_CLR_CMP_MSK);
	OUTREG(RADEON_CLR_CMP_CNTL,    (RADEON_SRC_CMP_NEQ_COLOR
					| RADEON_CLR_CMP_SRC_SOURCE));
    }
}

/* Subsequent XAA 8x8 pattern color expansion. */
static void RADEONSubsequentColor8x8PatternFillRect(ScrnInfoPtr pScrn,
						    int patx, int paty,
						    int x, int y, int w, int h)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONTRACE(("Color8x8 %d,%d %d,%d %d %d\n", patx, paty, x, y, w, h));
    RADEONWaitForFifo(pScrn, 3);
    OUTREG(RADEON_SRC_Y_X, (paty << 16) | patx);
    OUTREG(RADEON_DST_Y_X, (y << 16) | x);
    OUTREG(RADEON_DST_HEIGHT_WIDTH, (h << 16) | w);
}
#endif 

/* Setup for XAA indirect CPU-to-screen color expansion (indirect).
   Because of how the scratch buffer is initialized, this is really a
   mainstore-to-screen color expansion.  Transparency is supported when `bg
   == -1'.

   x11perf -ftext (pure indirect):
                               1024x768@76Hz   1024x768@76Hz
			                8bpp           32bpp
   not used:                    685000.0/sec    794000.0/sec
   used:                       1070000.0/sec   1080000.0/sec

   We could improve this indirect routine by about 10% if the hardware
   could accept DWORD padded scanlines, or if XAA could provide bit-packed
   data.  We might also be able to move to a direct routine if there were
   more HOST_DATA registers.

   Implementing the hybrid indirect/direct scheme improved performance in a
   few areas:

   1024x768@76 8bpp
                                   Indirect          Hybrid
   x11perf -oddsrect10          50100.0/sec     71700.0/sec   
   x11perf -oddsrect100          4240.0/sec      6660.0/sec
   x11perf -bigsrect10          50300.0/sec     71100.0/sec
   x11perf -bigsrect100          4190.0/sec      6800.0/sec
   x11perf -polytext           584000.0/sec    714000.0/sec
   x11perf -polytext16         154000.0/sec    172000.0/sec
   x11perf -seg1              1780000.0/sec   1880000.0/sec
   x11perf -copyplane10         42900.0/sec     58300.0/sec
   x11perf -copyplane100         4400.0/sec      6710.0/sec
   x11perf -putimagexy10         5090.0/sec      6670.0/sec
   x11perf -putimagexy100         424.0/sec       575.0/sec
   
   1024x768@76 -depth 24 -fbbpp 32
                                   Indirect          Hybrid
   x11perf -oddsrect100          4240.0/sec      6670.0/sec
   x11perf -bigsrect100          4190.0/sec      6800.0/sec
   x11perf -polytext         12000000.0/sec  24000000.0/sec
   x11perf -seg1              2960000.0/sec   2990000.0/sec
   x11perf -copyplane100         4400.0/sec      6700.0/sec
   x11perf -putimagexy100         138.0/sec       191.0/sec

*/
static void RADEONSetupForScanlineCPUToScreenColorExpandFill(ScrnInfoPtr pScrn,
							     int fg, int bg,
							     int rop,
							     unsigned int
							     planemask)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    RADEONWaitForFifo(pScrn, 4);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
    				       | RADEON_GMC_DST_CLIPPING
				       | RADEON_GMC_BRUSH_NONE
				       | (bg == -1
					  ? RADEON_GMC_SRC_DATATYPE_MONO_FG_LA
					  : RADEON_GMC_SRC_DATATYPE_MONO_FG_BG)
				       | RADEON_ROP[rop].rop
				       | RADEON_GMC_BYTE_LSB_TO_MSB
				       | RADEON_DP_SRC_SOURCE_HOST_DATA));
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    OUTREG(RADEON_DP_SRC_FRGD_CLR,    fg);
    OUTREG(RADEON_DP_SRC_BKGD_CLR,    bg);
}

/* Subsequent XAA indirect CPU-to-screen color expansion.  This is only
   called once for each rectangle. */
static void RADEONSubsequentScanlineCPUToScreenColorExpandFill(ScrnInfoPtr
							       pScrn,
							       int x, int y,
							       int w, int h,
							       int skipleft)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    info->scanline_h      = h;
    info->scanline_words  = (w + 31) >> 5;
    info->scanline_direct = 0;

    if ((info->scanline_words * h) <= 9) {
    	/* Turn on direct for less than 9 dword colour expansion */
	info->scratch_buffer[0]
	    = (unsigned char *)(ADDRREG(RADEON_HOST_DATA_LAST)
				- (info->scanline_words - 1));
    	info->scanline_direct = 1;
    } else {
    	/* Use indirect for anything else */
    	info->scratch_buffer[0]            = info->scratch_save;
    }
   
    RADEONWaitForFifo(pScrn, 4);
    OUTREG(RADEON_SC_TOP_LEFT,      (y << 16)       | ((x+skipleft) & 0x1fff));
    OUTREG(RADEON_SC_BOTTOM_RIGHT,  ((y+h) << 16)   | (x+w));
    OUTREG(RADEON_DST_Y_X,          (y << 16)       | x);
    /* Have to pad the width here and use clipping engine */
    OUTREG(RADEON_DST_HEIGHT_WIDTH, (h << 16)       | ((w + 31) & ~31));
}

/* Subsequent XAA indirect CPU-to-screen color expandion.  This is called
   once for each scanline. */
static void RADEONSubsequentColorExpandScanline(ScrnInfoPtr pScrn, int bufno)
{
    RADEONInfoPtr   info        = RADEONPTR(pScrn);
    unsigned char   *RADEONMMIO = info->MMIO;
    CARD32          *p          = (CARD32 *)info->scratch_buffer[bufno];
    int             i;
    int             left        = info->scanline_words;
    volatile CARD32 *d;
    
    if (info->scanline_direct) return;
    --info->scanline_h;
    while (left) {
	if (left <= 8) {
	  /* Last scanline - finish write to DATA_LAST */
	  if (info->scanline_h == 0) {
	    RADEONWaitForFifo(pScrn, left);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA_LAST) - (left - 1); left; --left)
		*d++ = *p++;
	    /* Disable clipping now ! */
    	    info->dp_gui_master_cntl &= ~RADEON_GMC_DST_CLIPPING;
	  } else {
	    RADEONWaitForFifo(pScrn, left);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA7) - (left - 1); left; --left)
		*d++ = *p++;
	  }
	} else {
	    RADEONWaitForFifo(pScrn, 8);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA0), i = 0; i < 8; i++)
		*d++ = *p++;
	    left -= 8;
	}
    }
}

#if RADEON_IMAGEWRITE
/* Setup for XAA indirect image write.


   1024x768@76Hz 8bpp
                             Without             With
   x11perf -putimage10   37500.0/sec      39300.0/sec
   x11perf -putimage100   2150.0/sec       1170.0/sec
   x11perf -putimage500    108.0/sec         49.8/sec
 */
static void RADEONSetupForScanlineImageWrite(ScrnInfoPtr pScrn,
					     int rop,
					     unsigned int planemask,
					     int trans_color,
					     int bpp,
					     int depth)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    info->scanline_bpp = bpp;

    RADEONWaitForFifo(pScrn, 2);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_SOLID_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR
				       | RADEON_ROP[rop].rop
				       | RADEON_GMC_BYTE_LSB_TO_MSB
				       | RADEON_DP_SRC_SOURCE_HOST_DATA));
    OUTREG(RADEON_DP_WRITE_MASK,      planemask);
    
    if (trans_color != -1) {
				/* Set up for transparency */
	RADEONWaitForFifo(pScrn, 3);
	OUTREG(RADEON_CLR_CMP_CLR_SRC, trans_color);
	OUTREG(RADEON_CLR_CMP_MASK,    RADEON_CLR_CMP_MSK);
	OUTREG(RADEON_CLR_CMP_CNTL,    (RADEON_SRC_CMP_NEQ_COLOR
					| RADEON_CLR_CMP_SRC_SOURCE));
    }
}

/* Subsequent XAA indirect image write. This is only called once for each
   rectangle. */
static void RADEONSubsequentScanlineImageWriteRect(ScrnInfoPtr pScrn,
						   int x, int y,
						   int w, int h,
						   int skipleft)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;

    info->scanline_y      = y;
    info->scanline_x      = x;
    info->scanline_h      = h;
    info->scanline_h_w    = (1 << 16) | w;
    info->scanline_words  = (w * info->scanline_bpp + 31) / 32;
    info->scanline_direct = 0;

    if (info->scanline_words <= 9 && info->scanline_h > 1) {
				/* Turn on direct for next set of scan lines */
	info->scratch_buffer[0]
	    = (unsigned char *)(ADDRREG(RADEON_HOST_DATA_LAST)
				- (info->scanline_words - 1));
	info->scanline_direct = 1;

				/* Make engine ready for next line */
	RADEONWaitForFifo(pScrn, 2);
	OUTREG(RADEON_DST_Y_X,            ((info->scanline_y++ << 16)
					   | info->scanline_x));
	OUTREG(RADEON_DST_HEIGHT_WIDTH,   info->scanline_h_w);
    }
}

/* Subsequent XAA indirect iamge write.  This is called once for each
   scanline. */
static void RADEONSubsequentImageWriteScanline(ScrnInfoPtr pScrn, int bufno)
{
    RADEONInfoPtr   info        = RADEONPTR(pScrn);
    unsigned char   *RADEONMMIO = info->MMIO;
    CARD32          *p          = (CARD32 *)info->scratch_buffer[bufno];
    int             i;
    int             left        = info->scanline_words;
    volatile CARD32 *d;

    --info->scanline_h;
    if (info->scanline_direct) {
	if (info->scanline_h <= 1) {
				/* Turn off direct for last scan line */
	    info->scratch_buffer[0] = info->scratch_save;
	    info->scanline_direct   = 0;
	    return;
	}
    }
    
    if (info->scanline_direct) return;
    
    while (left) {
	if (left <= 9) {
	    RADEONWaitForFifo(pScrn, left);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA_LAST) - (left - 1); left; --left)
		*d++ = *p++;
	} else {
	    RADEONWaitForFifo(pScrn, 8);
				/* Unrolling doesn't improve performance */
	    for (d = ADDRREG(RADEON_HOST_DATA0), i = 0; i < 8; i++)
		*d++ = *p++;
	    left -= 8;
	}
    }
}
#endif

/* Initialize the acceleration hardware. */
void RADEONEngineInit(ScrnInfoPtr pScrn)
{
    RADEONInfoPtr info        = RADEONPTR(pScrn);
    unsigned char *RADEONMMIO = info->MMIO;
    int pitch64;

    RADEONTRACE(("EngineInit (%d/%d)\n",
		 info->CurrentLayout.pixel_code,
		 info->CurrentLayout.bitsPerPixel));

    OUTREG(RADEON_SCALE_3D_CNTL, 0);
    RADEONEngineReset(pScrn);

    switch (info->CurrentLayout.pixel_code) {
    case 8:  info->datatype = 2; break;
    case 15: info->datatype = 3; break;
    case 16: info->datatype = 4; break;
    case 24: info->datatype = 5; break;
    case 32: info->datatype = 6; break;
    default:
	RADEONTRACE(("Unknown depth/bpp = %d/%d (code = %d)\n",
		     info->CurrentLayout.depth,
		     info->CurrentLayout.bitsPerPixel,
		     info->CurrentLayout.pixel_code));
    }
    info->pitch = ((info->CurrentLayout.displayWidth / 8) *
		   (info->CurrentLayout.pixel_bytes == 3 ? 3 : 1));

    RADEONTRACE(("Pitch for acceleration = %d\n", info->pitch));

    pitch64 = (pScrn->displayWidth * (pScrn->bitsPerPixel / 8) + 0x3f) >> 6;

    RADEONWaitForFifo(pScrn, 2);
    OUTREG(RADEON_DEFAULT_OFFSET, (INREG(RADEON_DEFAULT_OFFSET) & 0xC0000000) |
                                  (pitch64 << 22));
    OUTREG(RADEON_DEFAULT_PITCH,  info->pitch);

    RADEONWaitForFifo(pScrn, 4);
    OUTREG(RADEON_AUX_SC_CNTL,             0);
    OUTREG(RADEON_DEFAULT_SC_BOTTOM_RIGHT, (RADEON_DEFAULT_SC_RIGHT_MAX
					    | RADEON_DEFAULT_SC_BOTTOM_MAX));
    OUTREG(RADEON_SC_TOP_LEFT,             0);
    OUTREG(RADEON_SC_BOTTOM_RIGHT,         (RADEON_DEFAULT_SC_RIGHT_MAX
					    | RADEON_DEFAULT_SC_BOTTOM_MAX));

    info->dp_gui_master_cntl =
	((info->datatype << RADEON_GMC_DST_DATATYPE_SHIFT)
	 | RADEON_GMC_CLR_CMP_CNTL_DIS);
    RADEONWaitForFifo(pScrn, 1);
    OUTREG(RADEON_DP_GUI_MASTER_CNTL, (info->dp_gui_master_cntl
				       | RADEON_GMC_BRUSH_SOLID_COLOR
				       | RADEON_GMC_SRC_DATATYPE_COLOR));

    RADEONWaitForFifo(pScrn, 8);
    OUTREG(RADEON_DST_BRES_ERR,      0);
    OUTREG(RADEON_DST_BRES_INC,      0);
    OUTREG(RADEON_DST_BRES_DEC,      0);
    OUTREG(RADEON_DP_BRUSH_FRGD_CLR, 0xffffffff);
    OUTREG(RADEON_DP_BRUSH_BKGD_CLR, 0x00000000);
    OUTREG(RADEON_DP_SRC_FRGD_CLR,   0xffffffff);
    OUTREG(RADEON_DP_SRC_BKGD_CLR,   0x00000000);
    OUTREG(RADEON_DP_WRITE_MASK,     0xffffffff);

#if X_BYTE_ORDER == X_BIG_ENDIAN
    OUTREGP(RADEON_DP_DATATYPE,
	    RADEON_HOST_BIG_ENDIAN_EN, ~RADEON_HOST_BIG_ENDIAN_EN);
#else
    OUTREGP(RADEON_DP_DATATYPE, 0, ~RADEON_HOST_BIG_ENDIAN_EN);
#endif

    RADEONWaitForIdle(pScrn);
}

#ifdef XF86DRI
/* FIXME: When direct rendering is enabled, we should use the CP to
   draw 2D commands */
static void RADEONCPAccelInit(ScrnInfoPtr pScrn, XAAInfoRecPtr a)
{
    a->Flags                            = 0;

				/* Sync */
#if 1
    a->Sync                             = RADEONWaitForIdle;
#else
    a->Sync                             = RADEONCCEWaitForIdle;
#endif

}
#endif

static void RADEONMMIOAccelInit(ScrnInfoPtr pScrn, XAAInfoRecPtr a)
{
    RADEONInfoPtr info = RADEONPTR(pScrn);

    a->Flags                            = (PIXMAP_CACHE
					   | OFFSCREEN_PIXMAPS
					   | LINEAR_FRAMEBUFFER);

				/* Sync */
    a->Sync                             = RADEONWaitForIdle;

				/* Solid Filled Rectangle */
    a->PolyFillRectSolidFlags           = 0;
    a->SetupForSolidFill                = RADEONSetupForSolidFill;
    a->SubsequentSolidFillRect          = RADEONSubsequentSolidFillRect;

				/* Screen-to-screen Copy */
				/* Transparency uses the wrong colors for
                                   24 bpp mode -- the transparent part is
                                   correct, but the opaque color is wrong.
                                   This can be seen with netscape's I-bar
                                   cursor when editing in the URL location
                                   box. */
    a->ScreenToScreenCopyFlags          = ((pScrn->bitsPerPixel == 24)
					   ? NO_TRANSPARENCY
					   : 0);
    a->SetupForScreenToScreenCopy       = RADEONSetupForScreenToScreenCopy;
    a->SubsequentScreenToScreenCopy     = RADEONSubsequentScreenToScreenCopy;

				/* Mono 8x8 Pattern Fill (Color Expand) */
    a->SetupForMono8x8PatternFill
	= RADEONSetupForMono8x8PatternFill;
    a->SubsequentMono8x8PatternFillRect
	= RADEONSubsequentMono8x8PatternFillRect;
    a->Mono8x8PatternFillFlags          = (HARDWARE_PATTERN_PROGRAMMED_BITS
					   | HARDWARE_PATTERN_PROGRAMMED_ORIGIN
					   | HARDWARE_PATTERN_SCREEN_ORIGIN
					   | BIT_ORDER_IN_BYTE_LSBFIRST);

				/* Indirect CPU-To-Screen Color Expand */
#if X_BYTE_ORDER == X_LITTLE_ENDIAN
    a->ScanlineCPUToScreenColorExpandFillFlags = LEFT_EDGE_CLIPPING
					       | LEFT_EDGE_CLIPPING_NEGATIVE_X;
#else
    a->ScanlineCPUToScreenColorExpandFillFlags = BIT_ORDER_IN_BYTE_MSBFIRST
					       | LEFT_EDGE_CLIPPING
					       | LEFT_EDGE_CLIPPING_NEGATIVE_X;
#endif
    a->NumScanlineColorExpandBuffers   = 1;
    a->ScanlineColorExpandBuffers      = info->scratch_buffer;
#if RADEON_IMAGEWRITE
    info->scratch_save                 = xalloc(((pScrn->virtualX+31)/32*4)
						+ (pScrn->virtualX
						   * info->pixel_bytes));
#else
    info->scratch_save                 = xalloc(((pScrn->virtualX+31)/32*4));
#endif
    info->scratch_buffer[0]            = info->scratch_save;
    a->SetupForScanlineCPUToScreenColorExpandFill
	= RADEONSetupForScanlineCPUToScreenColorExpandFill;
    a->SubsequentScanlineCPUToScreenColorExpandFill
	= RADEONSubsequentScanlineCPUToScreenColorExpandFill;
    a->SubsequentColorExpandScanline   = RADEONSubsequentColorExpandScanline;

				/* Bresenham Solid Lines */
    a->SetupForSolidLine               = RADEONSetupForSolidLine;
    a->SubsequentSolidBresenhamLine    = RADEONSubsequentSolidBresenhamLine;
    a->SubsequentSolidHorVertLine      = RADEONSubsequentSolidHorVertLine;

				/* Bresenham Dashed Lines*/
    a->SetupForDashedLine              = RADEONSetupForDashedLine;
    a->SubsequentDashedBresenhamLine   = RADEONSubsequentDashedBresenhamLine;
    a->DashPatternMaxLength            = 32;
    a->DashedLineFlags                 = (LINE_PATTERN_LSBFIRST_LSBJUSTIFIED
					  | LINE_PATTERN_POWER_OF_2_ONLY);
#if RADEON_CLIPPING
				/* Clipping. */
    if (info->CurrentLayout.depth != 8 &&
	info->CurrentLayout.pixel_code != 24) {
				/* There is one xtest error in 8bpp and
                                   many xtest errors in 24/24 that do not
                                   appear at other depths. */
	a->SetClippingRectangle            = RADEONSetClippingRectangle;
	a->DisableClipping                 = RADEONDisableClipping;
	a->ClippingFlags
	    = (HARDWARE_CLIP_SCREEN_TO_SCREEN_COPY
	       | HARDWARE_CLIP_MONO_8x8_FILL
	       | HARDWARE_CLIP_COLOR_8x8_FILL
	       | HARDWARE_CLIP_SOLID_FILL);
    }
#endif

#if RADEON_IMAGEWRITE
				/* ImageWrite */
    a->NumScanlineImageWriteBuffers    = 1;
    a->ScanlineImageWriteBuffers       = info->scratch_buffer;
    info->scratch_buffer[0]            = info->scratch_save;
    a->SetupForScanlineImageWrite      = RADEONSetupForScanlineImageWrite;
    a->SubsequentScanlineImageWriteRect
	= RADEONSubsequentScanlineImageWriteRect;
    a->SubsequentImageWriteScanline    = RADEONSubsequentImageWriteScanline;
    a->ImageWriteFlags                 = (CPU_TRANSFER_PAD_DWORD
					  | SCANLINE_PAD_DWORD
					  | SYNC_AFTER_IMAGE_WRITE);
#endif
}

/* Initialize XAA for supported acceleration and also initialize the
   graphics hardware for acceleration. */
Bool RADEONAccelInit(ScreenPtr pScreen)
{
    ScrnInfoPtr   pScrn = xf86Screens[pScreen->myNum];
    RADEONInfoPtr info  = RADEONPTR(pScrn);
    XAAInfoRecPtr a;

    if (!(a = info->accel = XAACreateInfoRec())) return FALSE;

#ifdef XF86DRI
    /* FIXME: When direct rendering is enabled, we should use the CP to
       draw 2D commands */
    if (info->CP2D) RADEONCPAccelInit(pScrn, a);
    else
#endif
	RADEONMMIOAccelInit(pScrn, a);

    RADEONEngineInit(pScrn);
    return XAAInit(pScreen, a);
}
