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

#define R128_TIMEOUT 2000000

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

#define R128CCE_HANDLE_WRITEPTR_WRAPPING()                                   \
    do {                                                                     \
	r128ScreenPtr r128scrn = r128ctx->r128Screen;                        \
	if (r128scrn->ringWritePtr >= r128scrn->ringEndPtr) {                \
	    r128scrn->ringWritePtr = r128scrn->ringStartPtr;                 \
	    r128scrn->ringWrapped = GL_TRUE;                                 \
	}                                                                    \
    } while (0)

/* Start a sequence of CCE commands.  This grabs the lock, and wait for
   `n' entries to be free in the ring buffer. */
#define R128CCE_BEGIN(n)                                                     \
    do {                                                                     \
	LOCK_HARDWARE(r128ctx);                                              \
	R128CCE_WAIT_LOCKED(n);                                              \
    } while (0)

/* End a sequence of CCE commands.  This also releases the lock. */
#define R128CCE_END()                                                        \
    do {                                                                     \
	R128CCE_END_LOCKED();                                                \
	UNLOCK_HARDWARE(r128ctx);                                            \
    } while (0)

#define R128CCE(v)                                                           \
    do {                                                                     \
	r128ScreenPtr r128scrn = r128ctx->r128Screen;                        \
	*r128scrn->ringWritePtr++ = (v);                                     \
	R128CCE_HANDLE_WRITEPTR_WRAPPING();                                  \
    } while (0)

/* Insert an floating point value into the CCE ring buffer. */
#define R128CCEF(v)                                                          \
    do {                                                                     \
	r128ScreenPtr r128scrn = r128ctx->r128Screen;                        \
	floatTOint    fTi;                                                   \
	fTi.f = (v);                                                         \
	*r128scrn->ringWritePtr++ = fTi.i;                                   \
	R128CCE_HANDLE_WRITEPTR_WRAPPING();                                  \
    } while (0)

#if TURN_RING_DRAWING_OFF
/* Insert an integer value into the CCE ring buffer. */
/* Wait for `n' entries to be free in the ring buffer, while locked. */
extern int savedringwrite;
#define R128CCE_WAIT_LOCKED(n)                                               \
    do {                                                                     \
	r128ScreenPtr r128scrn = r128ctx->r128Screen;                        \
	int           entries  = -1;                                         \
	int           counter  = 0;                                          \
	int           curWrite;                                              \
	if (r128scrn->ringWritePtr == (int *)-1) {                           \
	    curWrite = savedringwrite;                                       \
	    r128scrn->ringWritePtr = r128scrn->ringStartPtr + curWrite;      \
	} else {                                                             \
	    curWrite = r128scrn->ringWritePtr - r128scrn->ringStartPtr;      \
	}                                                                    \
    } while (0)

/* End a sequence of CCE commands, but do not releases the lock. */
#define R128CCE_END_LOCKED()                                                 \
    do {                                                                     \
	r128ScreenPtr r128scrn = r128ctx->r128Screen;                        \
	int           newWrite = (r128scrn->ringWritePtr -                   \
				  r128scrn->ringStartPtr);                   \
	if (r128scrn->ringWritePtr == (int *)-1) break;                      \
	R128FlushWCMemory();                                                 \
	if (r128scrn->ringWrapped) {                                         \
	    /* We've wrapped around the end of the ring buffer, so we        \
               need to copy the first 32 DWORDs in the ring to the end       \
               of the ring to work around a problem in some early Rage       \
               128 ASIC spins */                                             \
	    memcpy(r128scrn->ringEndPtr,                                     \
		   r128scrn->ringStartPtr,                                   \
		   32 * sizeof(int));                                        \
	    r128scrn->ringWrapped = GL_FALSE;                                \
	    R128FlushWCMemory();                                             \
	}                                                                    \
	savedringwrite = newWrite;                                           \
	r128scrn->ringWritePtr = (int *)-1;                                  \
    } while (0)
#else
/* Insert an integer value into the CCE ring buffer. */
/* Wait for `n' entries to be free in the ring buffer, while locked. */
#define R128CCE_WAIT_LOCKED(n)                                               \
    do {                                                                     \
	r128ScreenPtr r128scrn = r128ctx->r128Screen;                        \
	int           entries  = -1;                                         \
	int           counter  = 0;                                          \
	int           curWrite;                                              \
	if (r128scrn->ringWritePtr == (int *)-1) {                           \
	    curWrite = r128scrn->SAREA->ringWrite;                           \
	    r128scrn->ringWritePtr = r128scrn->ringStartPtr + curWrite;      \
	} else {                                                             \
	    curWrite = r128scrn->ringWritePtr - r128scrn->ringStartPtr;      \
	}                                                                    \
	/* Wait until there are `n' entries free */                          \
	while (n >= entries && counter++ < R128_TIMEOUT) {                   \
	    int curRead = *r128scrn->ringReadPtr;                            \
	    entries = (curRead >= curWrite ?                                 \
		       curRead - curWrite :                                  \
		       r128scrn->ringEntries - (curWrite - curRead));        \
	    if (entries == 0) {                                              \
		int pm4stat = INREG(R128_PM4_STAT);                          \
		if ((pm4stat & R128_PM4_FIFOCNT_MASK) ==                     \
		    r128scrn->CCEFifoSize &&                                 \
		    !(pm4stat & (R128_PM4_BUSY | R128_PM4_GUI_ACTIVE)))      \
		    entries = r128scrn->ringEntries;                         \
	    }                                                                \
	}                                                                    \
	if (n > entries) R128EngineReset(r128scrn);                          \
    } while (0)

/* End a sequence of CCE commands, but do not releases the lock. */
#define R128CCE_END_LOCKED()                                                 \
    do {                                                                     \
	r128ScreenPtr r128scrn = r128ctx->r128Screen;                        \
	int           newWrite = (r128scrn->ringWritePtr -                   \
				  r128scrn->ringStartPtr);                   \
	if (r128scrn->ringWritePtr == (int *)-1) break;                      \
	R128FlushWCMemory();                                                 \
	if (r128scrn->ringWrapped) {                                         \
	    /* We've wrapped around the end of the ring buffer, so we        \
               need to copy the first 32 DWORDs in the ring to the end       \
               of the ring to work around a problem in some early Rage       \
               128 ASIC spins */                                             \
	    memcpy(r128scrn->ringEndPtr,                                     \
		   r128scrn->ringStartPtr,                                   \
		   32 * sizeof(int));                                        \
	    r128scrn->ringWrapped = GL_FALSE;                                \
	    R128FlushWCMemory();                                             \
	}                                                                    \
	r128scrn->SAREA->ringWrite = newWrite;                               \
	/* FIXME: Requires access to secure registers */                     \
	OUTREG(R128_PM4_BUFFER_DL_WPTR, newWrite);                           \
	r128scrn->ringWritePtr = (int *)-1;                                  \
    } while (0)
#endif
#endif

/* Insert a type-[0123] packet header into the ring buffer */
#define R128CCE0(p,r,n)   R128CCE((p) | ((n) << 16) | ((r) >> 2))
#define R128CCE1(p,r1,r2) R128CCE((p) | (((r2) >> 2) << 11) | ((r1) >> 2))
#define R128CCE2(p)       R128CCE((p))
#define R128CCE3(p,n)     R128CCE((p) | ((n) << 16))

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
