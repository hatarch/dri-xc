/* -*- mode: C; c-basic-offset:8 -*- */
/*
 * GLX Hardware Device Driver for Matrox G200/G400
 * Copyright (C) 1999 Jeff Hartmann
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
 * JEFF HARTMANN, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM, 
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR 
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE 
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 *
 * original by Jeff Hartmann <slicer@ionet.net>
 * 6/16/99: rewrite by John Carmack <johnc@idsoftware.com>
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
#if defined(HAVE_ASM_SIGCONTEXT_H)
# include <asm/sigcontext.h>
#endif

#include "mm.h"
#include "mgabuf.h"
#include "mgadd.h"
#include "g200_mac.h"
#include "mgalib.h"
#include "mgalog.h"
#include "mgadirect.h"
#include "mgawarp.h"
#include "mgastate.h"
#include "mgaglx.h"

#include "pb.h"

/* public vars */
mgaDma_buffer	*dma_buffer;			/* dmaBuffers[ activeDmaBuffer ] */


/* This will be overwritten from the default values when glx.so is
 * loaded on the client.
 */
mgaUI32	mgaActiveDmaBuffer = 0;	
void mgaDmaResetBuffer( void );



#ifndef MGA_DEBUG
int MGA_DEBUG = (0
/*  		  | MGA_DEBUG_OUTREG */
/*  		  | MGA_DEBUG_ALWAYS_SYNC */
/*  		  | MGA_DEBUG_VERBOSE_MSG */
		  );
#endif



/*
 * mgaDmaResetBuffer
 */
void mgaDmaResetBuffer( void ) {
	dma_buffer = dmaBuffers[ mgaActiveDmaBuffer ];
	dma_buffer->primaryDwords = 0;
	dma_buffer->secondaryDwords = 0;

	mgaglx.warp_serieStart = (dma_buffer->virtualAddress + 
				  dma_buffer->maxPrimaryDwords);

	/* This is required because each dma buffer is finished by a
	 * return to 2d state, as expected by the X server.  Could
	 * alternately do the stuff to make the fallback inside the
	 * signal handler, but this way is nicer if we ever support
	 * multiple direct clients.
	 */
	if (mgaCtx) {		
		if (MESA_VERBOSE&VERBOSE_DRIVER)
			fprintf(stderr, "needEnter3D and ENTER3D in mgaDmaResetBuffer\n");
		if ((MGA_DEBUG & MGA_DEBUG_ALWAYS_SYNC) == 0)
			mgaCtx->new_state |= MGA_NEW_CONTEXT;
	}
	
}


/*
 * mgaFlushRealDma
 */
static void mgaFlushRealDma( void ) {
	int		count;
	mgaUI32	dmaEnd;

	if ( mgaglx.skipDma ) {
		return;
	}
	mgaMsg( 11, "mgaFlushRealDma()\n" );

#ifndef	NO_MTRR
	/* make sure any write combining data is flushed */
	FlushWriteCombining();
#endif

	/* if we are using a card memory buffer, do a read to 
	   guarantee the store buffer is flushed */
	xchangeDummy = dma_buffer->virtualAddress[dma_buffer->primaryDwords];

	/* program the physical registers to start dma going */
	count = dma_buffer->primaryDwords;
	dmaEnd = dma_buffer->physicalAddress + count*4;

	OUTREG( MGAREG_PRIMADDRESS, dma_buffer->physicalAddress );
	OUTREG( MGAREG_PRIMEND, dmaEnd | mgaglx.use_agp);

	if (MGA_DEBUG & MGA_DEBUG_OUTREG)       
		fprintf(stderr, 
			"Flush 0x%x..0x%x\n",
			dma_buffer->physicalAddress,
			dmaEnd);


	/* if we are going to run async, throw a signal if X tries to use
	the hardware registers */
	if ( mgaglx.dmaDriver == 3 ) {
		LockRegisters();
	}
}

/*
 * mgaDmaFlush
 * Send all pending commands off to the hardware.
 * If we are running async, the hardware will be drawing
 * while we return to do other things.
 */
void mgaServerDmaFlush( int wait ) {
	int		start, end;

	/* if the buffer doesn't contain any data, just change in place */
	if ( !dma_buffer->primaryDwords ) {
		if (wait) {
			mgaWaitForDmaCompletion();
		}

		mgaDmaResetBuffer();
		return;
	}

	mgaglx.c_dmaFlush++;
	

	/* Add the commands at the end of the buffer to go back to
	 * drawing on the front buffer the way the X server expects.
	 * These commands aren't added with the normal macros, because that
	 * might trigger a recursive overflow.  Enough space should have
	 * been left for all this after any overflow check.
	 *
	 * DEBUG_ALWAYS_SYNC requires X server acceleration be turned off,
	 * so don't do this.
	 */
	if ((MGA_DEBUG&MGA_DEBUG_ALWAYS_SYNC) == 0) {
		memcpy(dma_buffer->virtualAddress + dma_buffer->primaryDwords, 
		       mgaFrontBuffer->Setup, 
		       sizeof(mgaUI32) * mgaFrontBuffer->SetupSize);
		dma_buffer->primaryDwords += mgaFrontBuffer->SetupSize;
	}

	/* add a draw sync command at the end so we can tell when dma is done */
	dma_buffer->virtualAddress[ dma_buffer->primaryDwords ] =
		MGA_ADDRGEN( MGAREG_DMAPAD, MGAREG_DMAPAD, MGAREG_DMAPAD, 
			     MGAREG_DWGSYNC );
	dma_buffer->virtualAddress[ dma_buffer->primaryDwords + 1 ] = 0;
	dma_buffer->virtualAddress[ dma_buffer->primaryDwords + 2 ] = 0;
	dma_buffer->virtualAddress[ dma_buffer->primaryDwords + 3 ] = 0;
	dma_buffer->virtualAddress[ dma_buffer->primaryDwords + 4 ] = 0;
	
	dma_buffer->primaryDwords += 5;
	
	/* if we overran the buffers, there is buggy code! */
	if ( dma_buffer->primaryDwords > dma_buffer->maxPrimaryDwords ) {
		FatalError( "Primary dma buffer overflowed by %i dwords!", 
		dma_buffer->primaryDwords - dma_buffer->maxPrimaryDwords );
	}
	if ( dma_buffer->secondaryDwords > dma_buffer->maxSecondaryDwords ) {
		FatalError( "Secondary dma buffer overflowed by %i dwords!",
		dma_buffer->secondaryDwords - dma_buffer->maxSecondaryDwords );
	}
	
	/* completely skip doing the dma if we are on another VT */
	if ( xf86VTSema ) {
		/* we are going to intentionally touch the registers, so don't
		 * trip the signal handler
		 */
		if ( registersLocked ) {
			UnlockRegisters();
		}

		/* wait for the last buffer to complete */
		if ( !mgaWaitForDmaCompletion() ) {
			mgaglx.hardwareWentIdle = 1;
		}

		MgaSetSyncBusy();

		/* collect timing information if we are going syncronously */
		if ( mgaglx.dmaDriver != 3 ) {
 			start = usec();
 		} else {
 			start = end = 0;
 		}
 	
 	
	 	/* actually send the data to the card */
	 	if ( mgaglx.dmaDriver < 2 ) {
		 	mgaFlushPseudoDma();
		 } else {
	 		mgaFlushRealDma();
			if ( mgaglx.dmaDriver == 2 || wait ) {
				/* wait until the dma completes */
				mgaWaitForDmaCompletion();
			}
	 	}
 	
	 	if ( mgaglx.dmaDriver != 3 ) {
			end = usec();
		}

	} else {
		start = end = 0;
	}
 

	mgaMsg(9, "flushmode %i, buffer %i: prim dwords:%i  sec dwords:%i  usec:%i\n", 
		mgaglx.dmaDriver,  mgaActiveDmaBuffer,
		dma_buffer->primaryDwords,
		dma_buffer->secondaryDwords, end - start );	

	/* swap to using the other buffer */
	mgaActiveDmaBuffer ^= 1;

	mgaDmaResetBuffer();	
}

/*
 * mgaDmaFlush
 */
void mgaDmaFlush( void ) {
	mgaWarpFinishSerie();
	mgaServerDmaFlush( 0 );
}

/*
 * mgaDmaFinish
 */
void mgaDmaFinish( void ) {
	mgaWarpFinishSerie();
	mgaServerDmaFlush( 1 );
}



/*
 * mgaDmaOverflow
 * This is called when MGADMAGETPTR is at the end of the buffer
 */
void mgaDmaOverflow( int newDwords ) {
	static int	recursive;
	int	oldOverflow;
	
	mgaMsg( 9, "mgaDmaOverflow(%i)\n", newDwords );

	/* we are so dead if this happens recursively */
	if ( recursive ) {
		FatalError( "recursive mgaDmaOverflow\n" );
	}
	recursive = 1;
	
	/* temporarily remove the overflow padding so the WARP
	 * secondary dma can be started */
	oldOverflow = dma_buffer->primaryOverflowPoint;
	dma_buffer->primaryOverflowPoint = dma_buffer->maxPrimaryDwords;
	 
	/* finish any unsent warp triangles */
	mgaWarpFinishSerie();

	/* put the overflow marker back */
	dma_buffer->primaryOverflowPoint = oldOverflow;
	
	/* flush all the current commands so we will have another
           empty buffer.  If we are direct rendering, this will go to
           the server */
	mgaDoDmaFlush( 0 );

	/* Overflow can happen anywhere, so normal update mechanisms
	 * aren't sufficient.  We can't just call mgaDDUpdateHwState,
	 * because we may have overflowed from inside that (especially
	 * with texture uploads), and the recursion would be Bad.
	 */
	 if ( mgaDB ) {
		mgaUpdateRegs( ~0 );
	}

	mgaglx.c_overflows++;
	
	/* if something was asking for more dwords than an empty buffer
	   holds, we are completely screwed */
	if ( dma_buffer->primaryDwords + newDwords > 
	     dma_buffer->primaryOverflowPoint ) {
 		FatalError("mgaDmaOverflow > maxPrimaryDwords");
	}
	
	recursive = 0;
}

void mgaDmaSecondaryOverflow( int newDwords ) {
	/* if something was asking for more dwords than an empty buffer
	   holds, we are completely screwed */
	if ( newDwords > dma_buffer->maxSecondaryDwords ) {
 		FatalError("mgaDmaSecondaryOverflow > maxPrimaryDwords");
	}

	mgaDmaOverflow( 0 );	/* no check on primary */
}


void dmaRegisterOverrun( void ) {
	/* this is only when I am adding debugging code to the DMA macros */
	FatalError( "dmaRegisterOverrun\n" );
}


/*
 * mgaWaitDrawingEngine
 * This will not return until the drawing engine has completed
 * drawing pixels and it is safe to read or write the framebuffer
 * for software rendering.
 */
int mgaWaitDrawingEngine( void ) {
	/* note this for the performance block display */
	mgaglx.c_drawWaits++;

	/* make sure all pending dma has completed */
	mgaDmaFinish();

	return 0;
}



/* secondary dma is for ILOAD and VERTEX transfers, and can be properly
   simulated with pseudo dma if needed.  The data pointer should be from
   a previous mgaAllocSecondaryBuffer() */
void mgaSecondaryDma( transferType_t transferType, mgaUI32 *data, int dwords ) {
	int		base;
	int		offset;
	DMALOCALS;

	if ( data < 
	     dma_buffer->virtualAddress + dma_buffer->maxPrimaryDwords ) {
		FatalError( "mgaSecondaryDma error: below start\n" );
	}
	
	if ( dwords <= 0 ) {
		FatalError( "mgaSecondaryDma error: dwords <= 0\n" );
	}

	if ( transferType & ~3 ) {
		FatalError( "mgaSecondaryDma error: bad transferType\n" );
	}
	
	if ( data - dma_buffer->virtualAddress + dwords > 
	     dma_buffer->maxSecondaryDwords + dma_buffer->maxPrimaryDwords ) {
		FatalError( "mgaSecondaryDma error: past end\n" );
	}
	
	/* add dma commands to start a secondary dma channel */

	offset = (char *)data - (char *)dma_buffer->virtualAddress;
	mgaMsg( 9, "mgaSecondaryDma: %i, %i\n", offset, dwords * 4 );
	
	base = dma_buffer->physicalAddress + offset;
	
	/* DRI stuff: 
	 *     - Check the cliprect list is uptodate.
	 *     - Loop over cliprects
	 *           - set clip rect if necessary, 
	 *           - fire secondary dma buffer
	 */
	BEGIN_CLIP_LOOP() 
		{
			/* this cannot be allowed to overflow, because
			   the secondary buffer has already been
			   allocated in this block */
			MGADMAGETPTR_NO_OVERFLOW(5);
			
			DMAOUTREG( MGAREG_SECADDRESS, ( base | transferType ) );
			DMAOUTREG( MGAREG_SECEND, 
				   ( ( base + dwords*4 ) | mgaglx.use_agp ) );

			/* don't pad the extra registers, because when
			   secondary dma ends, it will always fetch a
			   new quad */
			DMAADVANCECHOP();
		}
	END_CLIP_LOOP();
	
	/* now check for overflow */
	if( dma_buffer->primaryDwords > dma_buffer->primaryOverflowPoint ) {
		mgaDmaOverflow( 0 );
	}
}



void mgaSetupDma( mgaUI32 *data, int dwords ) 
{
	int		base;
	int		offset;
	DMALOCALS;

	if ( data < dma_buffer->virtualAddress + dma_buffer->maxPrimaryDwords )
		FatalError( "mgaSetupDma error: below start\n" );
	
	if ( dwords <= 0 ) 
		FatalError( "mgaSetupDma error: dwords <= 0\n" );
	
	if ( data - dma_buffer->virtualAddress + dwords > 
	     dma_buffer->maxSecondaryDwords + dma_buffer->maxPrimaryDwords ) {
		FatalError( "mgaSetupDma error: past end\n" );
	}	

	offset = (char *)data - (char *)dma_buffer->virtualAddress;
	
	base = dma_buffer->physicalAddress + offset;

	if (MGA_DEBUG&MGA_DEBUG_OUTREG)
		fprintf(stderr, 
			"mgaSetupDma: virt %p, offset %x, phys %x, bytes %i\n",
			data, offset, base, dwords * 4 );

	
	BEGIN_CLIP_LOOP() 
		{
			/* this cannot be allowed to overflow, because
			   the setup buffer has already been allocated
			   in this block */
			MGADMAGETPTR_NO_OVERFLOW(5);
			
			DMAOUTREG( MGAREG_SETUPADDRESS, 
				   ( base | SETADD_mode_vertlist ) );
			DMAOUTREG( MGAREG_SETUPEND, 
				   ( ( base + dwords*4 ) | mgaglx.use_agp ) );

			/* don't pad the extra registers, because when
			   secondary dma ends, it will always fetch a
			   new quad */
			DMAADVANCECHOP();
		}
	END_CLIP_LOOP();

	/* now check for overflow */
	if( dma_buffer->primaryDwords > dma_buffer->primaryOverflowPoint ) 
		mgaDmaOverflow( 0 );	
}


/*
 * mgaAllocPrimaryAndSecondaryBuffer
 */
mgaUI32 *mgaAllocPrimaryAndSecondaryBuffer( int primaryDwords, 
					    int secondaryDwords ) {
	/* if we won't be able to allocate enough of either kind, overflow now */
	if ( dma_buffer->secondaryDwords + secondaryDwords > 
	     dma_buffer->maxSecondaryDwords ) {
		mgaDmaSecondaryOverflow( secondaryDwords );
	}
	if ( dma_buffer->primaryDwords + primaryDwords > 
	     dma_buffer->primaryOverflowPoint ) {
		mgaDmaOverflow( primaryDwords );
	}
	
	return mgaAllocSecondaryBuffer( secondaryDwords );
}





/* Setup DMA needs to get the physical address of the start of the
 * region returned.  The vertex data will be placed in the first
 * section of the buffer, followed directly by the elements (which are
 * really just pointers into the vertex data).  Only the elements will
 * be sent by the driver as dma - the vertices will be fetched in turn
 * by the card (I think).  
 *
 * Maybe we should be putting the vertices directly into card
 * memory to cut down host->card traffic...
 */
mgaUI32	*mgaAllocSetupBuffer( int dwords, mgaUI32 *phys_start ) 
{
	mgaUI32	*buf, start;

	mgaWarpFinishSerie();

	if (mgaCtx->new_state) 
		FatalError("mgaAllocSetupBuffer: mgaCtx->new_state == %x\n",
			   mgaCtx->new_state);

	/* make sure there is room */	
	if ( dma_buffer->secondaryDwords + dwords + 7 > 
	     dma_buffer->maxSecondaryDwords ) 
		mgaDmaSecondaryOverflow( dwords + 7 );
       	
	start = dma_buffer->maxPrimaryDwords + dma_buffer->secondaryDwords;

	if (start & 3) {
		int bump = 4 - (start & 3);
		dma_buffer->secondaryDwords += bump;
		start += bump;
	}

	if (dwords & 3) {
		int bump = 4 - (dwords & 3);
		dwords += bump;
	}

	*phys_start = dma_buffer->physicalAddress + start * 4;
	buf = dma_buffer->virtualAddress + start;
	dma_buffer->secondaryDwords += dwords;
	 
	if (MGA_DEBUG&MGA_DEBUG_OUTREG)
		fprintf(stderr, "allocated setup buffer, %d dwords, "
			"start %x (phys %x, virt %p)\n",
			dwords, start, *phys_start, buf);
	
	mgaglx.warp_serieStart = buf + dwords;
	return buf;
}

