/* -*- mode: C; c-basic-offset:8 -*- */
/*
 * GLX Hardware Device Driver for Intel i810
 * Copyright (C) 1999 Keith Whitwell
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * KEITH WHITWELL, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM, 
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR 
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE 
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * based on the original mgadma.c by Jeff Hartmann <slicer@ionet.net>
 * as rewritten by John Carmack <johnc@idsoftware.com>
 */

#include <stdlib.h>
#include <errno.h>
#include <unistd.h>
#include <sys/mman.h>
#include <stdio.h>
#include <sys/time.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <fcntl.h>
#include <signal.h>

#include "mm.h"
#include "i810dd.h"
#include "i810lib.h"
#include "i810log.h"
#include "i810tris.h"
#include "i810state.h"

#include "pb.h"



/* This will be overwritten from the default values when glx.so is
 * loaded on the client.
 */
void i810ServerDmaFlush( int wait );
GLuint i810ActiveDmaBuffer = 0;	



#ifndef I810_DEBUG
int I810_DEBUG = (0
/*     		  | DEBUG_ALWAYS_SYNC  */
/*    		  | DEBUG_VERBOSE_ACCEL  */
/*  		  | DEBUG_VERBOSE_SYNC */
/*  		  | DEBUG_VERBOSE_VGA */
/*  		  | DEBUG_VERBOSE_RING    */
/*  		  | DEBUG_VERBOSE_OUTREG  */
/*  		  | DEBUG_VERBOSE_MEMORY */
/*  		  | DEBUG_ALWAYS_SYNC */
/*  		  | DEBUG_VERBOSE_MSG */
/*  		  | DEBUG_NO_OUTRING */
/*  		  | DEBUG_NO_OUTREG */
/*  		  | DEBUG_VERBOSE_API */
		  );
#endif

/*
 * i810DmaResetBuffer
 */
#if 0
void i810DmaResetBuffer( void ) {

	i810glx.dma_buffer = dmaBuffers[ i810ActiveDmaBuffer ];
	i810glx.dma_buffer->head = 0;
	i810glx.dma_buffer->space = 0;
	i810glx.dma_buffer->additional_space = 
		i810glx.dma_buffer->mem.Size - 256;
	
	i810DmaOverflow( 0 );

	if (i810glx.dma_buffer_age < i810glx.dma_buffer->texture_age) 
		i810glx.dma_buffer_age = i810glx.dma_buffer->texture_age; 
}
#endif





/*
 * i810DmaFlush
 */
void i810DmaFlush( void ) {
#if 0
	i810glx.dma_buffer->texture_age = ++i810glx.current_texture_age;

	if ( i810Ctx && i810Ctx->CurrentTexObj[0] ) 
		i810Ctx->CurrentTex0Obj->age = ++i810glx.current_texture_age; 

	if ( i810Ctx && i810Ctx->CurrentTexObj[1] ) 
		i810Ctx->CurrentTex1Obj->age = ++i810glx.current_texture_age; 
		
	i810ServerDmaFlush( 0 );
#endif
}




/*
 * i810DmaFinish
 */
void i810DmaFinish( void ) {
#if 0
	i810ServerDmaFlush( 1 );

	i810glx.dma_buffer_age = ++i810glx.current_texture_age;
  
	if ( i810Ctx && i810Ctx->CurrentTexObj[0] ) 
		i810Ctx->CurrentTex0Obj->age = ++i810glx.current_texture_age; 

	if ( i810Ctx && i810Ctx->CurrentTexObj[1] ) 
		i810Ctx->CurrentTex1Obj->age = ++i810glx.current_texture_age; 
#else
	_I810Sync();
#endif
}


/*
 * i810DmaOverflow
 * This is called when I810DMAGETPTR is at the end of the buffer
 */
void i810DmaOverflow( int newDwords ) {

#if 0
	if (i810glx.dma_buffer->additional_space) {
		GLuint incr = MAX_BATCH;

		if (i810glx.dma_buffer->additional_space < incr) 
			incr = i810glx.dma_buffer->additional_space;

		while (i810glx.dma_buffer->head & (MAX_BATCH - 1)) {
			GLuint outbatch = i810glx.dma_buffer->head; 
			GLubyte *virt = i810glx.dma_buffer->virtual_start; 

			*(volatile unsigned int *)(virt + outbatch) = 0; 
			i810glx.dma_buffer->head += 4;
		}

		i810glx.dma_buffer->space += incr;
		i810glx.dma_buffer->additional_space -= incr;

		if (0)
		fprintf(stderr, "overflow, head %x space %x\n",
			i810glx.dma_buffer->head,
			i810glx.dma_buffer->space);
		return;
	}
	
	i810Msg( 9, "i810DmaOverflow(%i)\n", newDwords );

	/* flush all the current commands so we will have another
           empty buffer */
	i810DmaFlush();

	i810glx.c_overflows++;

	if ( newDwords > i810glx.dma_buffer->space ) {
 		i810Error("i810DmaOverflow > maxPrimaryDwords");
		exit(1);
	}
#endif
}



static void 
I810PrintErrorState( void )
{
   fprintf(stderr,  "pgetbl_ctl: 0x%lx pgetbl_err: 0x%lx\n", 
	   INREG(PGETBL_CTL),
	   INREG(PGE_ERR));

   fprintf(stderr,  "ipeir: %lx iphdr: %lx\n", 
	   INREG(IPEIR),
	   INREG(IPEHR));

   fprintf(stderr,  "LP ring tail: %lx head: %lx len: %lx start %lx\n",
	   INREG(LP_RING + RING_TAIL),
	   INREG(LP_RING + RING_HEAD) & HEAD_ADDR,
	   INREG(LP_RING + RING_LEN),
	   INREG(LP_RING + RING_START));

   fprintf(stderr,  "eir: %x esr: %x emr: %x\n",
	   INREG16(EIR),
	   INREG16(ESR),
	   INREG16(EMR));

   fprintf(stderr,  "instdone: %x instpm: %x\n",
	   INREG16(INST_DONE),
	   INREG8(INST_PM));

   fprintf(stderr,  "memmode: %lx instps: %lx\n",
	   INREG(MEMMODE),
	   INREG(INST_PS));

   fprintf(stderr,  "hwstam: %x ier: %x imr: %x iir: %x\n",
	   INREG16(HWSTAM),
	   INREG16(IER),
	   INREG16(IMR),
	   INREG16(IIR));
}




static int
I810USec( void ) 
{
   struct timeval tv;
   struct timezone tz;	
   gettimeofday( &tv, &tz );
   return (tv.tv_sec & 2047) * 1000000 + tv.tv_usec;
}



void
_I810RefreshLpRing( int needed )
{
	struct i810_ring_buffer *ring = &(i810glx.LpRing);
	struct i810_ring_buffer old = i810glx.LpRing;
	
	ring->head = INREG(LP_RING + RING_HEAD) & HEAD_ADDR;
	ring->tail = INREG(LP_RING + RING_TAIL);
	ring->space = ring->head - (ring->tail+8);
	if (ring->space < 0) 
		ring->space += ring->mem.Size;
	
	if (!needed && old.tail != ring->tail) {
		fprintf(stderr, 
			"_I810RefreshLpRing, "
			"needed %d old (%x,%x) new (%x,%x)\n", 
			needed, 
			old.head, old.tail,
			ring->head, ring->tail);
	}
}

int
_I810WaitLpRing( int n, int timeout_usec )
{
	struct i810_ring_buffer *ring = &(i810glx.LpRing);
	int iters = 0;
	int startTime = 0;
	int curTime = 0;
   
	if (timeout_usec == 0)
		timeout_usec = 3000000;

	if (I810_DEBUG & DEBUG_VERBOSE_ACCEL)
		fprintf(stderr, "I810WaitLpRing %d\n", n);

	while (ring->space < n) 
	{
		int i;

		ring->head = INREG(LP_RING + RING_HEAD) & HEAD_ADDR;
		ring->space = ring->head - (ring->tail+8);

		if (ring->space < 0) 
			ring->space += ring->mem.Size;
      
		iters++;
		curTime = I810USec();
		if ( startTime == 0 || curTime < startTime /*wrap case*/) {
			startTime = curTime;
		} else if ( curTime - startTime > timeout_usec ) { 
			I810PrintErrorState();
			fprintf(stderr, "space: %d wanted %d\n", 
				ring->space, n );
			UNLOCK_HARDWARE();
			exit(1);
		}

		for (i = 0 ; i < 2000 ; i++)
			;
	}

	return iters;
}

int
_I810Sync( void ) 
{
   if (I810_DEBUG & (DEBUG_VERBOSE_ACCEL|DEBUG_VERBOSE_SYNC))
      fprintf(stderr, "I810Sync\n");
   
   /* Send a flush instruction and then wait till the ring is empty.
    * This is stronger than waiting for the blitter to finish as it also
    * flushes the internal graphics caches.
    */
   {
      BEGIN_LP_RING(2);   
      OUT_RING( INST_PARSER_CLIENT | INST_OP_FLUSH );
      OUT_RING( 0 );		/* pad to quadword */
      ADVANCE_LP_RING();
   }

   return _I810WaitLpRing( i810glx.LpRing.mem.Size - 8, 0 );	
}
