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
 * 1/13/00: rewrite for DRI by Keith Whitwell <keithw@precisioninsight.com>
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
#include "mgabuf.h"
#include "mgadd.h"
#include "mgalib.h"
#include "mgalog.h"
#include "mgastate.h"
#include "mgaglx.h"

#include "pb.h"

/* public vars */
mgaDma_buffer	*dma_buffer;


#ifndef MGA_DEBUG
int MGA_DEBUG = (0
/*  		  | MGA_DEBUG_OUTREG */
/*  		  | MGA_DEBUG_ALWAYS_SYNC */
/*  		  | MGA_DEBUG_VERBOSE_MSG */
		  );
#endif

void mgaDmaResetBuffer( void ) {
	dma_buffer->secondaryDwords = 0;
	mgaglx.warp_serieStart = dma_buffer->virtualAddress; 
}

void mgaDmaFlush( void ) {
	mgaFlushVertexDma();
}

void mgaDmaFinish( void ) {
	mgaFlushVertexDma();
	mgaDmaFinishIoctl();
}

int mgaWaitDrawingEngine( void ) {
	mgaglx.c_drawWaits++;
	mgaDmaFinish();
	return 0;
}

void mgaDmaSecondaryOverflow( int newDwords ) {
	if ( newDwords > dma_buffer->maxSecondaryDwords ) 
 		FatalError("mgaDmaSecondaryOverflow > maxPrimaryDwords");
	
	mgaFlushVertexDma();
}


void mgaFlushVertexDma( void ) 
{
	int		base;
	int		offset;
	mgaUI32 *data = mgaglx.warp_serieStart;
	mgaUI32 *dwords = (dma_buffer->virtualAddress + 
			   dma_buffer->maxPrimaryDwords + 
			   dma_buffer->secondaryDwords - data);
	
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
	 *
	 *     - Grab drawable lock
	 *     - Check the cliprect list is uptodate.
	 *         - if not, send a vendor private request to X for a new one.
	 *     - Grab hardware lock
	 *     - Check if hardware state has been changed under us
	 *         - if so, push our state into sarea, and maybe upload 
	 *           some textures
	 *     - Loop over cliprects
	 *           - push clip rects into sarea if necessary
	 *           - fire secondary dma buffer
	 *     - Release hardware lock
	 *     - Release drawable lock
	 *
	 * This is screwy as the X server grabs the hardware lock whenever
	 * it becomes active ...  A bug in the x server.
	 */
	BEGIN_CLIP_LOOP() 
		{
			fire_vertex_ioctl( base, dwords );
		}
	END_CLIP_LOOP();

	/* Do we get a new buffer now?  Or do we get to cram them in?
	 *
	 * Cramming them in would be nice, especially if you get lots of
	 * half-assed state changes.
	 */
	mgaDmaResetBuffer();
}




mgaUI32 *mgaAllocSecondaryBuffer( int dwords ) {
	mgaUI32	*buf;

	/* make sure there is room */	
	if ( dma_buffer->secondaryDwords + dwords > 
	     dma_buffer->maxSecondaryDwords ) {
		mgaDmaSecondaryOverflow( dwords );
	}
	
	buf = dma_buffer->virtualAddress + dma_buffer->secondaryDwords;
	dma_buffer->secondaryDwords += dwords;

	if (0)
	   fprintf(stderr, "AllocSecondary dwords %d virt %p phys %x\n",
		   dwords, buf, 
		   dma_buffer->physicalAddress + 
		   dma_buffer->maxPrimaryDwords*4 + 
		   dma_buffer->secondaryDwords*4);
	
	return buf;
}



