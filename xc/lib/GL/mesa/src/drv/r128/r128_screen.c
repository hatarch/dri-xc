/* $XFree86$ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas. 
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
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#include "r128_init.h"
#include "r128_mesa.h"
#include "r128_state.h"
#include "r128_reg.h"

static int INPLL(r128ScreenPtr pScrn, int addr)
{
    unsigned char *R128MMIO = pScrn->mmio;
    
    OUTREG8(R128_CLOCK_CNTL_INDEX, addr & 0x1f);
    return INREG(R128_CLOCK_CNTL_DATA);
}

void R128EngineFlush(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;
    
    OUTREGP(R128_PC_NGUI_CTLSTAT, R128_PC_FLUSH_ALL, ~R128_PC_FLUSH_ALL);
    for (i = 0; i < R128_TIMEOUT; i++) {
	if (!(INREG(R128_PC_NGUI_CTLSTAT) & R128_PC_BUSY)) break;
    }
}

void R128EngineReset(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    CARD32        clock_cntl_index;
    CARD32        mclk_cntl;
    CARD32        gen_reset_cntl;
	
    R128EngineFlush(pScrn);
    
    clock_cntl_index = INREG(R128_CLOCK_CNTL_INDEX);
    mclk_cntl        = INPLL(pScrn, R128_MCLK_CNTL);

    OUTPLL(R128_MCLK_CNTL, mclk_cntl | R128_FORCE_GCP | R128_FORCE_PIPE3D_CPP);

    gen_reset_cntl   = INREG(R128_GEN_RESET_CNTL);

    OUTREG(R128_GEN_RESET_CNTL, gen_reset_cntl | R128_SOFT_RESET_GUI);
    INREG(R128_GEN_RESET_CNTL);
    OUTREG(R128_GEN_RESET_CNTL, gen_reset_cntl & ~R128_SOFT_RESET_GUI);
    INREG(R128_GEN_RESET_CNTL);

    OUTPLL(R128_MCLK_CNTL,        mclk_cntl);
    OUTREG(R128_CLOCK_CNTL_INDEX, clock_cntl_index);
    OUTREG(R128_GEN_RESET_CNTL,   gen_reset_cntl);
}

void R128WaitForFifoFunction(r128ScreenPtr pScrn, int entries)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    for (;;) {
	for (i = 0; i < R128_TIMEOUT; i++) {
	    pScrn->MMIOFifoSlots = (INREG(R128_GUI_STAT)
				    & R128_GUI_FIFOCNT_MASK);
	    if (pScrn->MMIOFifoSlots >= entries) return;
	}
	R128EngineReset(pScrn);
    }
}

void R128WaitForIdle(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    R128WaitForFifoFunction(pScrn, 64);

    for (;;) {
	for (i = 0; i < R128_TIMEOUT; i++) {
	    if (!(INREG(R128_GUI_STAT) & R128_GUI_ACTIVE)) {
		R128EngineFlush(pScrn);
		return;
	    }
	}
	R128EngineReset(pScrn);
    }
}

void R128CCEWaitForFifoFunction(r128ScreenPtr pScrn, int entries)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    for (;;) {
	for (i = 0; i < R128_TIMEOUT; i++) {
	    pScrn->CCEFifoSlots = INREG(R128_PM4_STAT) & R128_PM4_FIFOCNT_MASK;
	    if (pScrn->CCEFifoSlots >= entries) return;
	}
	R128EngineReset(pScrn);
    }
}

void R128CCEWaitForIdle(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    R128CCEWaitForFifoFunction(pScrn, pScrn->CCEFifoSize);

    for (;;) {
	for (i = 0; i < R128_TIMEOUT; i++) {
	    if (!(INREG(R128_PM4_STAT)
		  & (R128_PM4_BUSY | R128_PM4_GUI_ACTIVE))) {
		R128EngineFlush(pScrn);
		return;
	    }
	}
	R128EngineReset(pScrn);
    }
}
