/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
               VA Linux Systems Inc., Fremont, California.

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
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Gareth Hughes <gareth@valinux.com>
 *   Kevin E. Martin <martin@valinux.com>
 *
 */

#ifndef __RADEON_IOCTL_H__
#define __RADEON_IOCTL_H__

#ifdef GLX_DIRECT_RENDERING

#include "radeon_dri.h"
#include "radeon_lock.h"

#include "xf86drm.h"
#include "xf86drmRadeon.h"

#define RADEON_DEFAULT_TOTAL_CP_TIMEOUT 1000000 /* usecs */

#define RADEON_MAX_BLIT_BUFFERS	((2048 * 2048 * 4) / RADEON_BUFFER_SIZE)


#define FLUSH_BATCH( radeon_ctx )					\
do {									\
   if ( RADEON_DEBUG & DEBUG_VERBOSE_IOCTL )				\
      fprintf( stderr, "FLUSH_BATCH in %s\n", __FUNCTION__ );		\
   if ( radeon_ctx->vert_buf ) {					\
      radeonFlushVertices( radeon_ctx );				\
   } else if ( radeon_ctx->next_elt != radeon_ctx->first_elt ) {	\
      radeonFlushElts( radeon_ctx );					\
   }									\
} while (0)

#define radeonFlushVertices( radeon_ctx )				\
do {									\
   LOCK_HARDWARE( radeon_ctx );						\
   radeonFlushVerticesLocked( radeon_ctx );				\
   UNLOCK_HARDWARE( radeon_ctx );					\
} while (0)


extern drmBufPtr radeonGetBufferLocked( radeonContextPtr radeon_ctx );
extern void radeonFlushVerticesLocked( radeonContextPtr radeon_ctx );


#define radeonFlushElts( radeon_ctx )					\
do {									\
   LOCK_HARDWARE( radeon_ctx );						\
   radeonFlushEltsLocked( radeon_ctx );					\
   UNLOCK_HARDWARE( radeon_ctx );					\
} while (0)

extern void radeonGetEltBufLocked( radeonContextPtr radeon_ctx );
extern void radeonFlushEltsLocked( radeonContextPtr radeon_ctx );
extern void radeonFireEltsLocked( radeonContextPtr radeon_ctx,
				GLuint start, GLuint end,
				GLuint discard );
extern void radeonReleaseBufLocked( radeonContextPtr radeon_ctx,
				    drmBufPtr buffer );


/* Make this available as both a regular and an inline function.
 */
extern CARD32 *radeonAllocVertices( radeonContextPtr radeon_ctx, int count );

static __inline CARD32 *radeonAllocVerticesInline( radeonContextPtr radeon_ctx,
						   int count )
{
    int bytes = count * radeon_ctx->vertsize * 4;
    CARD32 *head;

    if ( !radeon_ctx->vert_buf ) {
	LOCK_HARDWARE( radeon_ctx );

	if ( radeon_ctx->first_elt != radeon_ctx->next_elt ) {
	    radeonFlushEltsLocked( radeon_ctx );
	}

	radeon_ctx->vert_buf = radeonGetBufferLocked( radeon_ctx );

	UNLOCK_HARDWARE( radeon_ctx );
    } else if ( radeon_ctx->vert_buf->used + bytes
		> radeon_ctx->vert_buf->total ) {
	LOCK_HARDWARE( radeon_ctx );

	radeonFlushVerticesLocked( radeon_ctx );
	radeon_ctx->vert_buf = radeonGetBufferLocked( radeon_ctx );

	UNLOCK_HARDWARE( radeon_ctx );
    }

    head = (CARD32 *)((char *)radeon_ctx->vert_buf->address +
		      radeon_ctx->vert_buf->used);

    radeon_ctx->num_verts += count;
    radeon_ctx->vert_buf->used += bytes;
    return head;
}


extern void radeonGetBlitBuffersLocked( radeonContextPtr radeon_ctx,
					GLint count );
extern void radeonFireBlitLocked( radeonContextPtr radeon_ctx,
				  GLint offset, GLint pitch, GLint format );

extern void radeonSwapBuffers( radeonContextPtr radeon_ctx );


#define radeonWaitForIdle( radeon_ctx )					\
do {									\
   LOCK_HARDWARE( radeon_ctx );						\
   radeonWaitForIdleLocked( radeon_ctx );				\
   UNLOCK_HARDWARE( radeon_ctx );					\
} while (0)

extern void radeonWaitForIdleLocked( radeonContextPtr radeon_ctx );


extern void radeonDDInitIoctlFuncs( GLcontext *ctx );



/* ================================================================
 * Deprecated functions:
 */

typedef union {
    float f;
    int   i;
} floatTOint;

/* Insert an integer value into the CP ring buffer. */
#define RADEONCP(v)							\
do {									\
   radeon_ctx->CPbuf[radeon_ctx->CPcount] = (v);			\
   radeon_ctx->CPcount++;						\
} while (0)

/* Insert an floating point value into the CP ring buffer. */
#define RADEONCPF(v)							\
do {									\
   floatTOint fTi;							\
   fTi.f = (v);								\
   radeon_ctx->CPbuf[radeon_ctx->CPcount] = fTi.i;			\
   radeon_ctx->CPcount++;						\
} while (0)

/* Insert a type-[0123] packet header into the ring buffer */
#define RADEONCP0(p,r,n)   RADEONCP((p) | ((n) << 16) | ((r) >> 2))
#define RADEONCP1(p,r1,r2) RADEONCP((p) | (((r2) >> 2) << 11) | ((r1) >> 2))
#define RADEONCP2(p)       RADEONCP((p))
#define RADEONCP3(p,n)     RADEONCP((p) | ((n) << 16))

#define RADEONCP_SUBMIT_PACKET()					\
do {									\
   radeonSubmitPacketLocked( radeon_ctx, radeon_ctx->CPbuf,		\
			     radeon_ctx->CPcount );			\
   radeon_ctx->CPcount = 0;						\
} while (0)

extern void radeonSubmitPacketLocked( radeonContextPtr radeon_ctx,
				      CARD32 *buf, GLuint count );

#endif
#endif /* __RADEON_IOCTL_H__ */
