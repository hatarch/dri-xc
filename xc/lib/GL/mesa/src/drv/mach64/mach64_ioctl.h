/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 Gareth Hughes
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * GARETH HUGHES BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */
/* $XFree86$ */

/*
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __MACH64_IOCTL_H__
#define __MACH64_IOCTL_H__

#ifdef GLX_DIRECT_RENDERING

#include "mach64_dri.h"
#include "mach64_reg.h"
#include "mach64_lock.h"

#include "xf86drm.h"
#include "xf86drmMach64.h"

#define MACH64_BUFFER_MAX_DWORDS	(MACH64_BUFFER_SIZE / sizeof(CARD32))

extern void mach64DDInitIoctlFuncs( GLcontext *ctx );


#define FLUSH_BATCH( mmesa )						\
do {									\
   if ( MACH64_DEBUG & DEBUG_VERBOSE_IOCTL )				\
      fprintf( stderr, "FLUSH_BATCH in %s\n", __FUNCTION__ );		\
   if ( mmesa->vertex_dma_buffer ) {					\
      mach64FlushVertices( mmesa );					\
   }									\
} while (0)

#define mach64FlushVertices( mmesa )					\
do {									\
   LOCK_HARDWARE( mmesa );						\
   mach64FlushVerticesLocked( mmesa );					\
   UNLOCK_HARDWARE( mmesa );						\
} while (0)

extern drmBufPtr mach64GetBufferLocked( mach64ContextPtr mmesa );
extern void mach64FlushVerticesLocked( mach64ContextPtr mmesa );


/* Make this available as both a regular and an inline function.
 */
extern CARD32 *mach64AllocVertexDwords( mach64ContextPtr mmesa, int dwords );
static __inline CARD32 *mach64AllocVertexDwordsInline( mach64ContextPtr mmesa,
						       int dwords )
{
    int bytes = dwords * sizeof(CARD32);
    CARD32 *head;

    if ( !mmesa->vertex_dma_buffer ) {
	LOCK_HARDWARE( mmesa );

	mmesa->vertex_dma_buffer = mach64GetBufferLocked( mmesa );

	UNLOCK_HARDWARE( mmesa );
    } else if ( mmesa->vertex_dma_buffer->used + bytes >
		mmesa->vertex_dma_buffer->total ) {
	LOCK_HARDWARE( mmesa );

	mach64FlushVerticesLocked( mmesa );
	mmesa->vertex_dma_buffer = mach64GetBufferLocked( mmesa );

	UNLOCK_HARDWARE( mmesa );
    }

    head = (CARD32 *)((char *)mmesa->vertex_dma_buffer->address +
		      mmesa->vertex_dma_buffer->used);

    mmesa->vertex_dma_buffer->used += bytes;
    return head;
}


extern void mach64FireBlitLocked( mach64ContextPtr mmesa, drmBufPtr buffer,
				  GLint offset, GLint pitch, GLint format,
				  GLint x, GLint y,
				  GLint width, GLint height );

extern void mach64CopyBuffer( const __DRIdrawablePrivate *dPriv );

#define mach64WaitForIdle( mmesa )		\
do {						\
   LOCK_HARDWARE( mmesa );			\
   mach64WaitForIdleLocked( mmesa );		\
   UNLOCK_HARDWARE( mmesa );			\
} while (0)

extern void mach64WaitForIdleLocked( mach64ContextPtr mmesa );

/* HACK: Do all register programming here for now until we get DMA
 * up and running.
 */
extern void mach64UploadHwStateLocked( mach64ContextPtr mmesa );

#endif
#endif /* __MACH64_IOCTL_H__ */
