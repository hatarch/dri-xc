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

#ifndef _R128_CCE_H_
#define _R128_CCE_H_

#ifdef GLX_DIRECT_RENDERING

#include "r128_dri.h"
#include "r128_reg.h"

typedef union {
    float f;
    int   i;
} floatTOint;

#if (R128_CCE_MODE == R128_PM4_192PIO)               ||                     \
    (R128_CCE_MODE == R128_PM4_128PIO_64INDBM)       ||                     \
    (R128_CCE_MODE == R128_PM4_64PIO_128INDBM)       ||                     \
    (R128_CCE_MODE == R128_PM4_64PIO_64VCBM_64INDBM) ||                     \
    (R128_CCE_MODE == R128_PM4_64PIO_64VCPIO_64INDPIO)

/* The ring buffer is in PIO mode */

/* Start a sequence of CCE commands.  This grabs the lock, and wait for
   `n' entries to be free in the ring buffer. */
#define R128CCE_BEGIN(n)                                                     \
    do {                                                                     \
	LOCK_HARDWARE(r128ctx);                                              \
	R128WaitForFifo(r128ctx->r128Screen, (n));                           \
    } while (0)

/* End a sequence of CCE commands.  This also releases the lock. */
#define R128CCE_END()                                                        \
    do {                                                                     \
	if (r128ctx->r128Screen->CCEFifoAddr != R128_PM4_FIFO_DATA_EVEN) {   \
	    OUTREG(r128ctx->r128Screen->CCEFifoAddr, R128_CCE_PACKET2);      \
	    r128ctx->r128Screen->CCEFifoAddr ^= 0x0004;                      \
	}                                                                    \
	UNLOCK_HARDWARE(r128ctx);                                            \
    } while (0)

/* Insert an integer value into the CCE ring buffer. */
#define R128CCE(v)                                                           \
    do {                                                                     \
	OUTREG(r128ctx->r128Screen->CCEFifoAddr, (v));                       \
	r128ctx->r128Screen->CCEFifoAddr ^= 0x0004;                          \
    } while (0)

/* Insert an floating point value into the CCE ring buffer. */
#define R128CCEF(v)                                                          \
    do {                                                                     \
	floatTOint fTi;                                                      \
	fTi.f = (v);                                                         \
	OUTREG(r128ctx->r128Screen->CCEFifoAddr, fTi.i);                     \
	r128ctx->r128Screen->CCEFifoAddr ^= 0x0004;                          \
    } while (0)

/* Wait for `n' entries to be free in the ring buffer, while locked. */
#define R128CCE_WAIT_LOCKED(n)                                               \
    do {                                                                     \
	R128WaitForFifo(r128ctx->r128Screen, (n));                           \
    } while (0)

/* End a sequence of CCE commands, but do not releases the lock. */
#define R128CCE_END_LOCKED()                                                 \
    do {                                                                     \
	if (r128ctx->r128Screen->CCEFifoAddr != R128_PM4_FIFO_DATA_EVEN) {   \
	    OUTREG(r128ctx->r128Screen->CCEFifoAddr, R128_CCE_PACKET2);      \
	    r128ctx->r128Screen->CCEFifoAddr ^= 0x0004;                      \
	}                                                                    \
    } while (0)

#else

/* The ring buffer is in BM mode */
/* FIXME: Implement support for the ring buffer */

/* Start a sequence of CCE commands.  This grabs the lock, and wait for
   `n' entries to be free in the ring buffer. */
#define R128CCE_BEGIN(n)

/* End a sequence of CCE commands.  This also releases the lock. */
#define R128CCE_END()

/* Insert an integer value into the CCE ring buffer. */
#define R128CCE(v)

/* Insert an floating point value into the CCE ring buffer. */
#define R128CCEF(v)

/* Wait for `n' entries to be free in the ring buffer, while locked. */
#define R128CCE_WAIT_LOCKED(n)

/* End a sequence of CCE commands, but do not releases the lock. */
#define R128CCE_END_LOCKED()

#endif

/* Insert a type-[0123] packet header into the ring buffer */
#define R128CCE0(p,r,n)   R128CCE((p) | ((n) << 16) | ((r) >> 2))
#define R128CCE1(p,r1,r2) R128CCE((p) | (((r2) >> 2) << 11) | ((r1) >> 2))
#define R128CCE2(p)       R128CCE((p))
#define R128CCE3(p,n)     R128CCE((p) | ((n) << 16))

#define R128_TIMEOUT 2000000

#define R128WaitForFifo(pScrn, entries)                                      \
do {                                                                         \
    if (pScrn->MMIOFifoSlots < entries)                                      \
	R128WaitForFifoFunction(pScrn, entries);                             \
    pScrn->MMIOFifoSlots -= entries;                                         \
} while (0)

#define R128CCEWaitForFifo(pScrn, entries)                                   \
do {                                                                         \
    if (pScrn->CCEFifoSlots < entries)                                       \
	R128CCEWaitForFifoFunction(pScrn, entries);                          \
    pScrn->CCEFifoSlots -= entries;                                          \
} while (0)

extern void R128EngineFlush(r128ScreenPtr pScrn);
extern void R128EngineReset(r128ScreenPtr pScrn);

extern void R128WaitForFifoFunction(r128ScreenPtr pScrn, int entries);
extern void R128WaitForIdle(r128ScreenPtr pScrn);

extern void R128CCEWaitForFifoFunction(r128ScreenPtr pScrn, int entries);
extern void R128CCEWaitForIdle(r128ScreenPtr pScrn);

extern void R128FlushWCMemory(void);

#endif
#endif /* _R128_CCE_H_ */
