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

/* Flush the CPU's write-combining cache */
void r128FlushWCMemory(void)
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

#if USE_USER_SPACE_RING

#define USE_IOCTLS          0
#define DO_SECURITY_CHECK   1

#if DEBUG
static void r128RingStatus(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;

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
}
#endif

/* FIXME: Requires access to secure registers */
static int INPLL(r128ScreenPtr pScrn, int addr)
{
    unsigned char *R128MMIO = pScrn->mmio;
    
    OUTREG8(R128_CLOCK_CNTL_INDEX, addr & 0x1f);
    return INREG(R128_CLOCK_CNTL_DATA);
}

/* FIXME: Requires access to secure registers */
static void r128EngineFlush(r128ScreenPtr pScrn)
{
    unsigned char *R128MMIO = pScrn->mmio;
    int           i;

    OUTREGP(R128_PC_NGUI_CTLSTAT, R128_PC_FLUSH_ALL, ~R128_PC_FLUSH_ALL);
    for (i = 0; i < R128_TIMEOUT; i++) {
	if (!(INREG(R128_PC_NGUI_CTLSTAT) & R128_PC_BUSY)) break;
    }
}

/* FIXME: Requires access to secure registers */
static void r128EngineReset(r128ScreenPtr pScrn)
{
#if USE_IOCTLS
#if DEBUG
    r128RingStatus(pScrn);
#endif

    (void)drmR128EngineReset(pScrn->driScreen->fd);
#else
    unsigned char *R128MMIO = pScrn->mmio;
    CARD32        clock_cntl_index;
    CARD32        mclk_cntl;
    CARD32        gen_reset_cntl;
	
#if DEBUG
    r128RingStatus(pScrn);
#endif

    r128EngineFlush(pScrn);
    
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
    if (R128CCE_USE_RING_BUFFER(pScrn->CCEMode)) {
	OUTREG(R128_PM4_BUFFER_DL_WPTR, 0);
	OUTREG(R128_PM4_BUFFER_DL_RPTR, 0);
	pScrn->SAREA->ringWrite = 0;
	*pScrn->ringReadPtr = 0;
    }
#endif
    fprintf(stderr, "Error: Rage 128 timed out... exiting\n");
    exit(-1);
}

#define r128CCEWaitForFifo(pScrn, entries)                                   \
do {                                                                         \
    if (pScrn->CCEFifoSlots < entries)                                       \
	r128CCEWaitForFifoFunction(pScrn, entries);                          \
    pScrn->CCEFifoSlots -= entries;                                          \
} while (0)

/* Wait for at least `entries' slots are free.  The actual number of
   slots available is stored in info->CCEFifoSize. */
static void r128CCEWaitForFifoFunction(r128ScreenPtr pScrn, int entries)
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
	r128EngineReset(pScrn);
    }
}

/* Wait until the CCE is completely idle: the FIFO has drained and the
   CCE is idle. */
void r128CCEWaitForIdle(r128ScreenPtr pScrn)
{
#if USE_IOCTLS
    if (drmR128WaitForIdle(pScrn->driScreen->fd) < 0) {
	fprintf(stderr, "Error: Rage 128 timed out... exiting\n");
	exit(-1);
    }
#else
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
	    r128EngineReset(pScrn);
	}
    } else {
	r128CCEWaitForFifoFunction(pScrn, pScrn->CCEFifoSize);

	for (;;) {
	    for (i = 0; i < R128_TIMEOUT; i++) {
		if (!(INREG(R128_PM4_STAT)
		      & (R128_PM4_BUSY | R128_PM4_GUI_ACTIVE))) {
		    r128EngineFlush(pScrn);
		    return;
		}
	    }
	    R128_DEBUG(("Reseting Engine: PM4_STAT = 0x%08x\n",
			(unsigned int)INREG(R128_PM4_STAT)));
	    r128EngineReset(pScrn);
	}
    }
#endif
}

/* Send a packet to the CCE via the PIO registers */
static void r128CCESubmitPacketPIO(r128ContextPtr r128ctx,
				   CARD32 *buf, int count)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
#if DO_SECURITY_CHECK
    CARD32         tmp          = 0;
    int            psize        = 0;
    int            writing      = 1;
    int            addr         = R128_PM4_FIFO_DATA_EVEN;
#endif

#if DO_SECURITY_CHECK
    while (count > 0) {
	tmp = *buf++;
	if (!psize) {
	    writing = 1;

	    if ((tmp & R128_CCE_PACKET_MASK) == R128_CCE_PACKET0) {
		if ((tmp & R128_CCE_PACKET0_REG_MASK) <= (0x1004 >> 2)) {
		    if ((tmp & R128_CCE_PACKET0_REG_MASK) !=
			(R128_PM4_VC_FPU_SETUP >> 2)) {
			writing = 0;
		    }
		}
		psize = ((tmp & R128_CCE_PACKET_COUNT_MASK) >> 16) + 2;
	    } else if ((tmp & R128_CCE_PACKET_MASK) == R128_CCE_PACKET1) {
		if ((tmp & R128_CCE_PACKET1_REG0_MASK) <= (0x1004 >> 2)) {
		    if ((tmp & R128_CCE_PACKET1_REG0_MASK) !=
			(R128_PM4_VC_FPU_SETUP >> 2)) {
			writing = 0;
		    }
		} else if ((tmp & R128_CCE_PACKET1_REG1_MASK) <=
			   (0x1004 << 9)) {
		    if ((tmp & R128_CCE_PACKET1_REG1_MASK) !=
			(R128_PM4_VC_FPU_SETUP << 9)) {
			writing = 0;
		    }
		}
		psize = 3;
	    } else {
		psize = ((tmp & R128_CCE_PACKET_COUNT_MASK) >> 16) + 2;
	    }
	}
	psize--;

	if (writing) {
	    r128CCEWaitForFifo(r128ctx->r128Screen, 1);
	    OUTREG(addr, tmp);
	    addr ^= 0x0004;
	}

	count--;
    }

    if (addr == R128_PM4_FIFO_DATA_ODD) {
	    r128CCEWaitForFifo(r128ctx->r128Screen, 1);
	    OUTREG(addr, R128_CCE_PACKET2);
    }
#else
    while (count > 1) {
	r128CCEWaitForFifo(r128ctx->r128Screen, 2);
	OUTREG(R128_PM4_FIFO_DATA_EVEN, *buf++);
	OUTREG(R128_PM4_FIFO_DATA_ODD,  *buf++);
	count -= 2;
    }

    if (count) {
	r128CCEWaitForFifo(r128ctx->r128Screen, 2);
	OUTREG(R128_PM4_FIFO_DATA_EVEN, *buf);
	OUTREG(R128_PM4_FIFO_DATA_ODD,  R128_CCE_PACKET2);
    }
#endif
}

/* Send a packet to the CCE via the ring */
static void r128CCESubmitPacketRing(r128ContextPtr r128ctx,
				    CARD32 *buf, int count)
{
    r128ScreenPtr     r128scrn  = r128ctx->r128Screen;
    unsigned char    *R128MMIO  = r128ctx->r128Screen->mmio;
    int            ringWrite    = r128scrn->SAREA->ringWrite;
    int           *ringWritePtr = r128scrn->ringStartPtr + ringWrite;
    int            timeout;
#if DO_SECURITY_CHECK
    CARD32         tmp          = 0;
    int            psize        = 0;
    int            writing      = 1;
#endif

    if (count > r128scrn->ringEntries) {
	/* FIXME */
	return;
    }

    while (count > 0) {
#if DO_SECURITY_CHECK
	tmp = *buf++;
	if (!psize) {
	    writing = 1;

	    if ((tmp & R128_CCE_PACKET_MASK) == R128_CCE_PACKET0) {
		if ((tmp & R128_CCE_PACKET0_REG_MASK) <= (0x1004 >> 2)) {
		    if ((tmp & R128_CCE_PACKET0_REG_MASK) !=
			(R128_PM4_VC_FPU_SETUP >> 2)) {
			writing = 0;
		    }
		}
		psize = ((tmp & R128_CCE_PACKET_COUNT_MASK) >> 16) + 2;
	    } else if ((tmp & R128_CCE_PACKET_MASK) == R128_CCE_PACKET1) {
		if ((tmp & R128_CCE_PACKET1_REG0_MASK) <= (0x1004 >> 2)) {
		    if ((tmp & R128_CCE_PACKET1_REG0_MASK) !=
			(R128_PM4_VC_FPU_SETUP >> 2)) {
			writing = 0;
		    }
		} else if ((tmp & R128_CCE_PACKET1_REG1_MASK) <=
			   (0x1004 << 9)) {
		    if ((tmp & R128_CCE_PACKET1_REG1_MASK) !=
			(R128_PM4_VC_FPU_SETUP << 9)) {
			writing = 0;
		    }
		}
		psize = 3;
	    } else {
		psize = ((tmp & R128_CCE_PACKET_COUNT_MASK) >> 16) + 2;
	    }
	}
	psize--;

	if (writing) {
	    ringWrite++;
	    *ringWritePtr++ = tmp;
	}
#else
	ringWrite++;
	*ringWritePtr++ = *buf++;
#endif
	if (ringWrite >= r128scrn->ringEntries) {
	    ringWrite    = 0;
	    ringWritePtr = r128scrn->ringStartPtr;
	}
	timeout = 0;
	while (ringWrite == *r128scrn->ringReadPtr) {
	    (void)INREG(R128_PM4_BUFFER_DL_RPTR);
	    if (timeout++ >= R128_TIMEOUT) r128EngineReset(r128scrn);
	}

	count--;
    }

    if (ringWrite < 32) {
	memcpy(r128scrn->ringEndPtr,
	       r128scrn->ringStartPtr,
	       ringWrite * sizeof(int));
    }

    r128scrn->SAREA->ringWrite = ringWrite;
    OUTREG(R128_PM4_BUFFER_DL_WPTR, ringWrite);
}

void r128CCESubmitPackets(r128ContextPtr r128ctx, CARD32 *buf, int count)
{
#if USE_IOCTLS
    if (drmR128SubmitPackets(r128ctx->r128Screen->driScreen->fd,
			     r128ctx->CCEbuf, r128ctx->CCEcount,
			     0) < 0) {
	r128EngineReset(r128ctx->r128Screen);
	fprintf(stderr, "Error: Illegal CCE packet... exiting\n");
	exit(-1);
    }
#else
    if (R128CCE_USE_RING_BUFFER(r128ctx->r128Screen->CCEMode))
	r128CCESubmitPacketRing(r128ctx, buf, count);
    else
	r128CCESubmitPacketPIO(r128ctx, buf, count);
#endif
}

#endif
