/*
  GLX Hardware Device Driver for Matrox Millenium G200
  Copyright (C) 1999  Stephen Crowley (crow@debian.org)
  
  This program is free software; you can redistribute it and/or modify
  it under the terms of the GNU General Public License as published by
  the Free Software Foundation; either version 2 of the License, or
  any later version.
  
  This program is distributed in the hope that it will be useful,
  but WITHOUT ANY WARRANTY; without even the implied warranty of
  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
  GNU General Public License for more details.
  
  You should have received a copy of the GNU General Public License
  along with this program; if not, write to the Free Software
  Foundation, Inc., 675 Mass Ave, Cambridge, MA 02139, USA.
  
 original by Jeff Hartmann <slicer@ionet.net>
  6/16/99: rewrite by John Carmack <johnc@idsoftware.com>
*/

#ifndef MGADMA_H
#define MGADMA_H

#include "mgacommon.h"
#include "mm.h"
#include "os.h"
#include <stdio.h>



/* the main initialization of the entire mga hardware driver */
GLboolean mgaInitGLX( void );

/* a flush command will guarantee that all data added to the dma
 * buffer is on its way to the card, and will eventually complete with
 * no more intervention.  
 *
 * Specifically it means that it has been handed over to the kernel
 * queue.
 */
void mgaDmaFlush( void );

/* The overflow function is called when a block can't be allocated in
 * the current dma buffer.  It flushes the current buffer and records
 * some information 
 */
void mgaDmaSecondaryOverflow( int newDwords );

/*
  mgaAllocSecondaryBuffer will allocate space in the secondary dma
  buffer, flushing the buffers if there isn't enough room.  The
  pointer returned is a normal virtual address, but it is in physical
  memory so it can be sent to the dma engine.  This is used for WARP
  vertexes.  
*/
extern  mgaUI32 *mgaAllocSecondaryBuffer( int dwords );


/* a finish command will guarantee that all dma commands have actually
 * been consumed by the card.  Note that there may still be a couple
 * primitives that have not yet been executed out of the internal
 * FIFO, so this does not guarantee that the drawing engine is
 * idle. 
 */
void mgaDmaFinish( void );


/* mgaWaitDrawingEngine() will guarantee that the framebuffer is safe
 * to read or write for software rendering 
 */
int mgaWaitDrawingEngine( void );


/* All primary dma is done by the kernel via various ioctls and the
 * sarea.  The driver fills secondary buffers with vertex data or
 * texture uploads, and despatches them by more ioctls.  
 */
typedef struct _dma_buffer {
	mgaUI32	physicalAddress;
	mgaUI32 *virtualAddress;
	mgaUI32	secondaryDwords; 
	mgaUI32	maxSecondaryDwords;
} mgaDma_buffer;




/* cardHeap is the 8 / 16 / 32 megs of memory on the video card */
extern	memHeap_t	*cardHeap;
extern	mgaUI32		cardPhysical;
extern	unsigned char	*cardVirtual;

/* sysmemHeap is system memory we have been given after the area used
 * by the kernel */
extern	memHeap_t	*sysmemHeap;
extern	mgaUI32		sysmemPhysical;	/* 0 if we don't have a
                                           physical mapping */
extern	unsigned char	*sysmemVirtual;

/* textureHeap will point to either cardHeap or sysmemHeap 
 */
extern	memHeap_t	*textureHeap;
extern	mgaUI32		textureHeapPhysical; /* 0 if we aren't using
                                                PCI texturing */
extern	unsigned char	*textureHeapVirtual; /* correct for either
                                                local or PCI heaps */

extern mgaDma_buffer	*dma_buffer;

extern int mgaWaitForDmaCompletion( void );
extern void mgaDmaResetBuffer( void );






#endif
