
#ifndef I810DMA_H
#define I810DMA_H

#include "i810lib.h"
#include "i810_init.h"
#include "mm.h"


#if I810_USE_BATCH


/* Vertex data does not use these macros.
 */
#define BEGIN_BATCH( imesa, n )						\
   unsigned int outbatch;						\
   volatile char *virt;							\
   if (I810_DEBUG & DEBUG_VERBOSE_RING)					\
      fprintf(stderr, "BEGIN_BATCH(%d) in %s\n", n, __FUNCTION__);	\
   if (imesa->dma_buffer->total - imesa->dma_buffer->used < n*4) {	\
      i810FlushGeneralLocked( imesa );					\
      i810GetGeneralDmaBufferLocked( imesa );					\
   }									\
   outbatch = imesa->dma_buffer->used;					\
   virt = imesa->dma_buffer->address;			


#define OUT_BATCH(val) do {				\
   *(volatile unsigned int *)(virt + outbatch) = val;	\
   if (I810_DEBUG & DEBUG_VERBOSE_RING)			\
      fprintf(stderr, "OUT_BATCH %x: %x\n",		\
              (int)(outbatch/4), (int)(val));		\
   outbatch += 4;					\
} while (0)
   

#define ADVANCE_BATCH() do {					\
   if (I810_DEBUG & DEBUG_VERBOSE_RING)				\
      fprintf(stderr, "ADVANCE_BATCH(%.1f) in %s\n",		\
                  (outbatch - imesa->dma_buffer->used) / 4.0,	\
                  __FUNCTION__);				\
   imesa->dma_buffer->used = outbatch;				\
} while(0)

#define FINISH_PRIM()

#else


/* As an alternate path to dma, we can export the registers (and hence
 * ringbuffer) to the client.  
 *
 * This is also only performed with the lock held.
 */
extern void _I810RefreshLpRing( i810ContextPtr imesa, int update );
extern int _I810WaitLpRing( i810ContextPtr imesa, int n, int timeout_usec );
extern int _I810Sync( i810ContextPtr imesa );


#define OUT_RING(n) {					\
   if (I810_DEBUG & DEBUG_VERBOSE_RING)			\
      fprintf(stderr, "OUT_RING %x: %x\n", outring, (int)(n));	\
   if (!(I810_DEBUG & DEBUG_NO_OUTRING)) {		\
      *(volatile unsigned int *)(virt + outring) = n;	\
      outring += 4;					\
      outring &= ringmask;				\
   }							\
}

#define ADVANCE_LP_RING() {			\
    i810glx.LpRing.tail = outring;		\
    OUTREG(LP_RING + RING_TAIL, outring);	\
}

#define BEGIN_LP_RING(imesa, n)						\
   unsigned int outring, ringmask;					\
   volatile char *virt;							\
   if ((I810_DEBUG&DEBUG_ALWAYS_SYNC) && n>2) _I810Sync( imesa );	\
   if (i810glx.LpRing.space < n*4) _I810WaitLpRing( imesa, n*4, 0);	\
   i810glx.LpRing.space -= n*4;						\
   if (I810_DEBUG & DEBUG_VERBOSE_RING) 				\
      fprintf(stderr, "BEGIN_LP_RING %d in %s\n", n, __FUNCTION__);	\
   if (I810_DEBUG & DEBUG_VALIDATE_RING) { 				\
      CARD32 tail = INREG(LP_RING+RING_TAIL);				\
      if (tail != i810glx.LpRing.tail) {				\
	 fprintf(stderr, "tail %x pI810->LpRing.tail %x\n",		\
		    (int) tail, (int) i810glx.LpRing.tail);		\
         exit(1);							\
      }									\
   }									\
   i810glx.LpRing.synced = 0;						\
   outring = i810glx.LpRing.tail;					\
   ringmask = i810glx.LpRing.tail_mask;					\
   virt = i810glx.LpRing.virtual_start;			


#define INREG(addr)         *(volatile CARD32 *)(i810glx.MMIOBase + (addr))
#define INREG16(addr)       *(volatile CARD16 *)(i810glx.MMIOBase + (addr))
#define INREG8(addr)        *(volatile CARD8  *)(i810glx.MMIOBase + (addr))

#define OUTREG(addr, val) do {					\
   if (I810_DEBUG&DEBUG_VERBOSE_OUTREG)				\
      fprintf(stderr, "OUTREG(%x, %x)\n", addr, val);		\
   if (!(I810_DEBUG&DEBUG_NO_OUTREG))				\
      *(volatile CARD32 *)(i810glx.MMIOBase + (addr)) = (val);	\
} while (0)


#define BEGIN_BATCH(imesa, n) BEGIN_LP_RING(imesa, n)
#define ADVANCE_BATCH() ADVANCE_LP_RING()
#define OUT_BATCH(val) OUT_RING(val)
#define FINISH_PRIM() OUTREG(LP_RING + RING_TAIL, i810glx.LpRing.tail)

#endif



#endif
