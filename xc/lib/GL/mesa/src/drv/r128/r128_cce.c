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
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_reg.h"
#include "r128_cce.h"

#if TURN_RING_DRAWING_OFF
int savedringwrite = 0;
#endif

/* FIXME: Requires access to secure registers */
static int INPLL(r128ScreenPtr pScrn, int addr)
{
    unsigned char *R128MMIO = pScrn->mmio;
    
    OUTREG8(R128_CLOCK_CNTL_INDEX, addr & 0x1f);
    return INREG(R128_CLOCK_CNTL_DATA);
}

/* FIXME: Requires access to secure registers */
void R128EngineFlush(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    OUTREGP(R128_PC_NGUI_CTLSTAT, R128_PC_FLUSH_ALL, ~R128_PC_FLUSH_ALL);
    for (i = 0; i < R128_TIMEOUT; i++) {
	if (!(INREG(R128_PC_NGUI_CTLSTAT) & R128_PC_BUSY)) break;
    }
}

/* FIXME: Requires access to secure registers */
void R128EngineReset(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    CARD32        clock_cntl_index;
    CARD32        mclk_cntl;
    CARD32        gen_reset_cntl;
	
#if 1
    R128_DEBUG(("GUI_STAT           = 0x%08x\n",
		(unsigned int)INREG(R128_GUI_STAT)));
    R128_DEBUG(("PM4_STAT           = 0x%08x\n",
		(unsigned int)INREG(R128_PM4_STAT)));
    R128_DEBUG(("PM4_BUFFER_DL_WPTR = 0x%08x\n",
		(unsigned int)INREG(R128_PM4_BUFFER_DL_WPTR)));
    R128_DEBUG(("PM4_BUFFER_DL_RPTR = 0x%08x\n",
		(unsigned int)INREG(R128_PM4_BUFFER_DL_RPTR)));
    R128_DEBUG(("ringWrite          = 0x%08x\n", pScrn->SAREA->ringWrite));
    R128_DEBUG(("*ringReadPtr       = 0x%08x\n", *pScrn->ringReadPtr));
    R128_DEBUG(("ringWritePtr       = 0x%08x\n", (int)pScrn->ringWritePtr));
    R128_DEBUG(("curWritePtr        = 0x%08x\n",
		pScrn->ringWritePtr - pScrn->ringStartPtr));
#endif
		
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

    /* Reset the ring buffer status */
    OUTREG(R128_PM4_BUFFER_DL_WPTR, 0);
    OUTREG(R128_PM4_BUFFER_DL_RPTR, 0);
    pScrn->SAREA->ringWrite = 0;
    *pScrn->ringReadPtr = 0;
    fprintf(stderr, "Error: Rage 128 timed out... exiting\n");
    exit(-1);
}

/* The FIFO has 64 slots.  This routines waits until at least `entries'
   of these slots are empty. */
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
	R128_DEBUG(("Reseting Engine: GUI_STAT = 0x%08x\n",
		    (unsigned int)INREG(R128_GUI_STAT)));
	R128EngineReset(pScrn);
    }
}

/* Wait for the graphics engine to be completely idle: the FIFO has
   drained, the Pixel Cache is flushed, and the engine is idle.  This is
   a standard "sync" function that will make the hardware quiescent. */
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
	R128_DEBUG(("Reseting Engine: GUI_STAT = 0x%08x\n",
		    (unsigned int)INREG(R128_GUI_STAT)));
	R128EngineReset(pScrn);
    }
}

/* Wait for at least `entries' slots are free.  The actual number of
   slots available is stored in info->CCEFifoSize. */
void R128CCEWaitForFifoFunction(r128ScreenPtr pScrn, int entries)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    for (;;) {
	for (i = 0; i < R128_TIMEOUT; i++) {
	    pScrn->CCEFifoSlots = INREG(R128_PM4_STAT) & R128_PM4_FIFOCNT_MASK;
	    if (pScrn->CCEFifoSlots >= entries) return;
	}
	R128_DEBUG(("Reseting Engine: PM4_STAT = 0x%08x\n",
		    (unsigned int)INREG(R128_PM4_STAT)));
	R128EngineReset(pScrn);
    }
}

/* Wait until the CCE is completely idle: the FIFO has drained and the
   CCE is idle. */
void R128CCEWaitForIdle(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    if (R128CCE_USE_RING_BUFFER(pScrn->CCEMode)) {
	OUTREGP(R128_PM4_BUFFER_DL_WPTR,
		R128_PM4_BUFFER_DL_DONE, ~R128_PM4_BUFFER_DL_DONE);

	for (;;) {
	    for (i = 0; i < R128_TIMEOUT; i++) {
		if (*pScrn->ringReadPtr == pScrn->SAREA->ringWrite) {
		    int pm4stat = INREG(R128_PM4_STAT);
		    if ((pm4stat & R128_PM4_FIFOCNT_MASK) == pScrn->CCEFifoSize
			&& !(pm4stat & (R128_PM4_BUSY | R128_PM4_GUI_ACTIVE)))
			return;
		}
	    }
	    R128_DEBUG(("Reseting Engine: PM4_STAT = 0x%08x\n",
			(unsigned int)INREG(R128_PM4_STAT)));
	    R128EngineReset(pScrn);
	}
    } else {
	R128CCEWaitForFifoFunction(pScrn, pScrn->CCEFifoSize);

	for (;;) {
	    for (i = 0; i < R128_TIMEOUT; i++) {
		if (!(INREG(R128_PM4_STAT)
		      & (R128_PM4_BUSY | R128_PM4_GUI_ACTIVE))) {
		    R128EngineFlush(pScrn);
		    return;
		}
	    }
	    R128_DEBUG(("Reseting Engine: PM4_STAT = 0x%08x\n",
			(unsigned int)INREG(R128_PM4_STAT)));
	    R128EngineReset(pScrn);
	}
    }
}

/* Flush the CPU's write-combining cache */
void R128FlushWCMemory(void)
{
    int xchangeDummy;

    /* FIXME: This should be in standard XFree86 assembly format */
    __asm__ volatile("push %%eax ;"
		     "xchg %%eax, %0 ;"
		     "pop %%eax" : : "m" (xchangeDummy));
    __asm__ volatile("push %%eax ;"
		     "push %%ebx ;"
		     "push %%ecx ;"
		     "push %%edx ;"
		     "movl $0,%%eax ;"
		     "cpuid ;"
		     "pop %%edx ;"
		     "pop %%ecx ;"
		     "pop %%ebx ;"
		     "pop %%eax" : /* no outputs */ : /* no inputs */);
}
