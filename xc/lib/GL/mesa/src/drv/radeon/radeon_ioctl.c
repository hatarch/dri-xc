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

#include "radeon_context.h"
#include "radeon_state.h"
#include "radeon_ioctl.h"

#include "mem.h"

#define RADEON_TIMEOUT        2000000


/* =============================================================
 * Hardware vertex buffer handling
 */

/* Get a new VB from the pool of vertex buffers in AGP space.
 */
drmBufPtr radeonGetBufferLocked( radeonContextPtr radeon_ctx )
{
   int fd = radeon_ctx->radeonScreen->driScreen->fd;
   int index = 0;
   int size = 0;
   drmDMAReq dma;
   drmBufPtr buf = NULL;
   int to = 0;
   int ret;

   dma.context = radeon_ctx->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = 1;
   dma.request_size = RADEON_BUFFER_SIZE;
   dma.request_list = &index;
   dma.request_sizes = &size;
   dma.granted_count = 0;

   while ( !buf && ( to++ < radeon_ctx->CPtimeout ) ) {
      ret = drmDMA( fd, &dma );

      if ( ret == 0 ) {
	 buf = &radeon_ctx->radeonScreen->buffers->list[index];
	 buf->used = 0;
#if ENABLE_PERF_BOXES
	 /* Bump the performance counter */
	 radeon_ctx->c_vertexBuffers++;
#endif
	 return buf;
      }
      fprintf( stderr, "hmmmm... trying again\n" );
   }

   if ( !buf ) {
      drmRadeonEngineReset( fd );
      fprintf( stderr, "Error: Could not get new VB... exiting\n" );
      exit( -1 );
   }

   return buf;
}

void radeonFlushVerticesLocked( radeonContextPtr radeon_ctx )
{
   XF86DRIClipRectPtr pbox = radeon_ctx->pClipRects;
   int nbox = radeon_ctx->numClipRects;
   drmBufPtr buffer = radeon_ctx->vert_buf;
   int count = radeon_ctx->num_verts;
   int prim = RADEON_TRIANGLES;
   int fd = radeon_ctx->driScreen->fd;
   int i;

   radeon_ctx->num_verts = 0;
   radeon_ctx->vert_buf = NULL;

   if ( !buffer ) {
      return;
   }

   if ( radeon_ctx->dirty & ~RADEON_UPLOAD_CLIPRECTS ) {
      radeonEmitHwStateLocked( radeon_ctx );
   }

   if ( !nbox ) {
      count = 0;
   }
   if ( nbox >= RADEON_NR_SAREA_CLIPRECTS ) {
      radeon_ctx->dirty |= RADEON_UPLOAD_CLIPRECTS;
   }

   if ( !count || !(radeon_ctx->dirty & RADEON_UPLOAD_CLIPRECTS) )
   {
      if ( nbox < 3 ) {
	 radeon_ctx->sarea->nbox = 0;
      } else {
	 radeon_ctx->sarea->nbox = nbox;
      }

      drmRadeonFlushVertexBuffer( fd, prim, buffer->idx, count, 1 );
   }
   else
   {
      for (i = 0 ; i < nbox ; ) {
	 int nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS, nbox );
	 XF86DRIClipRectPtr b = radeon_ctx->sarea->boxes;
	 int discard = 0;

	 radeon_ctx->sarea->nbox = nr - i;
	 for ( ; i < nr ; i++) {
	    *b++ = pbox[i];
	 }

	 /* Finished with the buffer?
	  */
	 if ( nr == nbox ) {
	    discard = 1;
	 }

	 radeon_ctx->sarea->dirty |= RADEON_UPLOAD_CLIPRECTS;
	 drmRadeonFlushVertexBuffer( fd, prim, buffer->idx, count, discard );
      }
   }

   radeon_ctx->dirty &= ~RADEON_UPLOAD_CLIPRECTS;
}



/* ================================================================
 * Indexed vertex buffer handling
 */

void radeonGetEltBufLocked( radeonContextPtr radeon_ctx )
{
   radeon_ctx->elt_buf = radeonGetBufferLocked( radeon_ctx );
}

void radeonFireEltsLocked( radeonContextPtr radeon_ctx,
			 GLuint start, GLuint end,
			 GLuint discard )
{
   XF86DRIClipRectPtr pbox = radeon_ctx->pClipRects;
   int nbox = radeon_ctx->numClipRects;
   drmBufPtr buffer = radeon_ctx->elt_buf;
   int prim = RADEON_TRIANGLES;
   int fd = radeon_ctx->driScreen->fd;
   int i;

   fprintf( stderr, "%s: start=%d end=%d discard=%d\n",
	    __FUNCTION__, start, end, discard );

   if ( !buffer ) {
      return;
   }

   if ( radeon_ctx->dirty & ~RADEON_UPLOAD_CLIPRECTS ) {
      radeonEmitHwStateLocked( radeon_ctx );
   }

   if ( !nbox ) {
      end = start;
   }
   if ( nbox >= RADEON_NR_SAREA_CLIPRECTS ) {
      radeon_ctx->dirty |= RADEON_UPLOAD_CLIPRECTS;
   }

   if ( start == end || !(radeon_ctx->dirty & RADEON_UPLOAD_CLIPRECTS) )
   {
      if ( nbox < 3 ) {
	 radeon_ctx->sarea->nbox = 0;
      } else {
	 radeon_ctx->sarea->nbox = nbox;
      }

      drmRadeonFlushIndices( fd, prim, buffer->idx, start, end, discard );
   }
   else
   {
      for (i = 0 ; i < nbox ; ) {
	 int nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS, nbox );
	 XF86DRIClipRectPtr b = radeon_ctx->sarea->boxes;
	 int d = 0;

	 radeon_ctx->sarea->nbox = nr - i;
	 for ( ; i < nr ; i++) {
	    *b++ = pbox[i];
	 }

	 /* Finished with the buffer?
	  */
	 if ( nr == nbox ) {
	    d = discard;
	 }

	 radeon_ctx->sarea->dirty |= RADEON_UPLOAD_CLIPRECTS;
	 drmRadeonFlushIndices( fd, prim, buffer->idx, start, end, discard );
      }
   }

   radeon_ctx->dirty &= ~RADEON_UPLOAD_CLIPRECTS;
}

void radeonFlushEltsLocked( radeonContextPtr radeon_ctx )
{
   if ( radeon_ctx->first_elt != radeon_ctx->next_elt ) {
      radeonFireEltsLocked( radeon_ctx,
			    ((GLuint)radeon_ctx->first_elt -
			     (GLuint)radeon_ctx->elt_buf->address),
			    ((GLuint)radeon_ctx->next_elt -
			     (GLuint)radeon_ctx->elt_buf->address),
			    0 );
      radeon_ctx->first_elt = radeon_ctx->next_elt;
   }
}

void radeonReleaseBufLocked( radeonContextPtr radeon_ctx, drmBufPtr buffer )
{
   int fd = radeon_ctx->driScreen->fd;

   if ( !buffer )
      return;

   drmRadeonFlushVertexBuffer( fd, RADEON_TRIANGLES, buffer->idx, 0, 1 );
}


/* Allocate some space in the current vertex buffer.  If the current
 * buffer is full, flush it and grab another one.
 */
CARD32 *radeonAllocVertices( radeonContextPtr radeon_ctx, int count )
{
   return radeonAllocVerticesInline( radeon_ctx, count );
}



/* ================================================================
 * Texture uploads
 */
static int blit_index[RADEON_MAX_BLIT_BUFFERS];
static int blit_sizes[RADEON_MAX_BLIT_BUFFERS];

void radeonGetBlitBuffersLocked( radeonContextPtr radeon_ctx, GLint count )
{
   int fd = radeon_ctx->radeonScreen->driScreen->fd;
   drmDMAReq dma;
   drmBufPtr buf = NULL;
   int i, to = 0;
   int ret;

   dma.context = radeon_ctx->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = count;
   dma.request_size = RADEON_BUFFER_SIZE;
   dma.request_list = blit_index;
   dma.request_sizes = blit_sizes;
   dma.granted_count = 0;

   while ( to++ < radeon_ctx->CPtimeout ) {
      ret = drmDMA( fd, &dma );

      if ( ret == 0 ) {
	 for ( i = 0 ; i < dma.granted_count ; i++ ) {
	    buf = &radeon_ctx->radeonScreen->buffers->list[blit_index[i]];
	    buf->used = 0;

	    radeon_ctx->BlitRects[i].index = blit_index[i];
	    radeon_ctx->BlitRects[i].x = 0;
	    radeon_ctx->BlitRects[i].y = 0;
	    radeon_ctx->BlitRects[i].width = 0;
	    radeon_ctx->BlitRects[i].height = 0;

	    radeon_ctx->BlitBuffers[i] = buf;
	 }
	 radeon_ctx->numBlitBuffers = dma.granted_count;
	 return;
      }
   }

   drmRadeonEngineReset( fd );
   fprintf( stderr, "Error: Could not get blit buffers... exiting\n" );
   exit( -1 );
}

void radeonFireBlitLocked( radeonContextPtr radeon_ctx,
			   GLint offset, GLint pitch, GLint format )
{
   GLint ret;

   ret = drmRadeonTextureBlit( radeon_ctx->driFd, offset, pitch, format,
			       radeon_ctx->BlitRects,
			       radeon_ctx->numBlitBuffers );

   if ( ret ) {
      fprintf( stderr, "drmRadeonTextureBlit: return = %d\n", ret );
      exit( 1 );
   }
}


/* ================================================================
 * SwapBuffers with client-side throttling
 */

static void delay( void ) {
/* Prevent an optimizing compiler from removing a spin loop */
}

#define RADEON_MAX_OUTSTANDING	4

/* Throttle the frame rate -- only allow one pending swap buffers
 * request at a time.
 * GH: We probably don't want a timeout here, as we can wait as
 * long as we want for a frame to complete.  If it never does, then
 * the card has locked.
 */
static int radeonWaitForFrameCompletion( radeonContextPtr radeon_ctx )
{
   unsigned char *RADEONMMIO = radeon_ctx->radeonScreen->mmio;
   CARD32 frame;
   int i;
   int wait = 0;

   while ( 1 ) {
      frame = INREG( RADEON_LAST_FRAME_REG );
      if ( radeon_ctx->sarea->last_frame - frame <= RADEON_MAX_OUTSTANDING ) {
	 break;
      }

      if ( RADEON_DEBUG & DEBUG_VERBOSE_MSG ) {
	fprintf( stderr, "%s: frame = %d last_frame = %d\n",
		 __FUNCTION__, frame, radeon_ctx->sarea->last_frame );
      }

      /* Spin in place a bit so we aren't hammering the register */
      wait++;
      for ( i = 0 ; i < 1024 ; i++ ) {
	 delay();
      }
   }

   return wait;
}

/* Copy the back color buffer to the front color buffer */
void radeonSwapBuffers( radeonContextPtr radeon_ctx )
{
   GLint nbox = radeon_ctx->numClipRects;
   GLint i;
   GLint ret;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "\n%s( %p )\n\n", __FUNCTION__, radeon_ctx->glCtx );
   }

   /* Flush any outstanding vertex buffers */
   FLUSH_BATCH( radeon_ctx );

   LOCK_HARDWARE( radeon_ctx );

   /* Throttle the frame rate -- only allow one pending swap buffers
    * request at a time.
    */
   if ( !radeonWaitForFrameCompletion( radeon_ctx ) ) {
      radeon_ctx->hardwareWentIdle = 1;
   } else {
      radeon_ctx->hardwareWentIdle = 0;
   }

   for ( i = 0 ; i < nbox ; ) {
      GLint nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS , nbox );
      XF86DRIClipRectPtr box = radeon_ctx->pClipRects;
      XF86DRIClipRectPtr b = radeon_ctx->sarea->boxes;
      GLint n = 0;

      for ( ; i < nr ; i++ ) {
	 *b++ = *(XF86DRIClipRectRec *)&box[i];
	 n++;
      }
      radeon_ctx->sarea->nbox = n;

      ret = drmRadeonSwapBuffers( radeon_ctx->driFd );

      if ( ret ) {
	 fprintf( stderr, "drmRadeonSwapBuffers: return = %d\n", ret );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( radeon_ctx );

   radeon_ctx->new_state |= RADEON_NEW_CONTEXT;
   radeon_ctx->dirty |= (RADEON_UPLOAD_CONTEXT |
			 RADEON_UPLOAD_MASKS |
			 RADEON_UPLOAD_CLIPRECTS);

#if ENABLE_PERF_BOXES
   /* Log the performance counters if necessary */
   radeonPerformanceCounters( radeon_ctx );
#endif
}


/* ================================================================
 * Buffer clear
 */

static GLbitfield radeonDDClear( GLcontext *ctx, GLbitfield mask,
				 GLboolean all,
				 GLint cx, GLint cy, GLint cw, GLint ch )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = radeon_ctx->driDrawable;
   GLuint flags = 0;
   GLint i;
   GLint ret;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s:\n", __FUNCTION__ );
   }

   FLUSH_BATCH( radeon_ctx );

   /* Update and emit any new state.  We need to do this here to catch
    * changes to the masks.
    * FIXME: Just update the masks?
    */
   if ( radeon_ctx->new_state )
      radeonDDUpdateHWState( ctx );

   if ( mask & DD_FRONT_LEFT_BIT ) {
      flags |= DRM_RADEON_FRONT;
      mask &= ~DD_FRONT_LEFT_BIT;
   }

   if ( mask & DD_BACK_LEFT_BIT ) {
      flags |= DRM_RADEON_BACK;
      mask &= ~DD_BACK_LEFT_BIT;
   }

   if ( ( mask & DD_DEPTH_BIT ) && ctx->Depth.Mask ) {
      flags |= DRM_RADEON_DEPTH;
      mask &= ~DD_DEPTH_BIT;
   }
#if 0
   /* FIXME: Add stencil support */
   if ( mask & DD_STENCIL_BIT ) {
      flags |= DRM_RADEON_DEPTH;
      mask &= ~DD_STENCIL_BIT;
   }
#endif

   /* Flip top to bottom */
   cx += dPriv->x;
   cy  = dPriv->y + dPriv->h - cy - ch;

   LOCK_HARDWARE( radeon_ctx );

   if ( radeon_ctx->dirty & ~RADEON_UPLOAD_CLIPRECTS ) {
      radeonEmitHwStateLocked( radeon_ctx );
   }

   for ( i = 0 ; i < radeon_ctx->numClipRects ; ) {
      GLint nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS,
		       radeon_ctx->numClipRects );
      XF86DRIClipRectPtr box = radeon_ctx->pClipRects;
      XF86DRIClipRectPtr b = radeon_ctx->sarea->boxes;
      GLint n = 0;

      if ( !all ) {
	 for ( ; i < nr ; i++ ) {
	    GLint x = box[i].x1;
	    GLint y = box[i].y1;
	    GLint w = box[i].x2 - x;
	    GLint h = box[i].y2 - y;

	    if ( x < cx ) w -= cx - x, x = cx;
	    if ( y < cy ) h -= cy - y, y = cy;
	    if ( x + w > cx + cw ) w = cx + cw - x;
	    if ( y + h > cy + ch ) h = cy + ch - y;
	    if ( w <= 0 ) continue;
	    if ( h <= 0 ) continue;

	    b->x1 = x;
	    b->y1 = y;
	    b->x2 = x + w;
	    b->y2 = y + h;
	    b++;
	    n++;
	 }
      } else {
	 for ( ; i < nr ; i++ ) {
	    *b++ = *(XF86DRIClipRectRec *)&box[i];
	    n++;
	 }
      }

      radeon_ctx->sarea->nbox = n;

      if ( RADEON_DEBUG & DEBUG_VERBOSE_IOCTL ) {
	 fprintf( stderr,
		  "drmRadeonClear: flag 0x%x color %x depth %x nbox %d\n",
		  flags,
		  (GLuint)radeon_ctx->ClearColor,
		  (GLuint)radeon_ctx->ClearDepth,
		  radeon_ctx->sarea->nbox );
      }

      ret = drmRadeonClear( radeon_ctx->driFd, flags,
			    cx, cy, cw, ch,
			    radeon_ctx->ClearColor, radeon_ctx->ClearDepth,
			    0xffffffff, 0xffffffff );

      if ( ret ) {
	 fprintf( stderr, "drmRadeonClear: return = %d\n", ret );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( radeon_ctx );

   radeon_ctx->dirty |= RADEON_UPLOAD_CLIPRECTS;

   return mask;
}



/* ================================================================
 * Deprecated function...
 */
void radeonSubmitPacketLocked( radeonContextPtr radeon_ctx,
			       CARD32 *buf, GLuint count )
{
   CARD32 *b;
   int c = count;
   int fd = radeon_ctx->radeonScreen->driScreen->fd;
   int to = 0;
   int ret;

   do {
      b = buf + (count - c);
      ret = drmRadeonSubmitPacket( fd, b, &c, 0 );
   } while ( ( ret == -EBUSY ) && ( to++ < radeon_ctx->CPtimeout ) );

   if ( ret < 0 ) {
      drmRadeonEngineReset( fd );
      fprintf( stderr, "Error: Could not submit packet... exiting\n" );
      exit( -1 );
   }
}



void radeonWaitForIdleLocked( radeonContextPtr radeon_ctx )
{
    int fd = radeon_ctx->radeonScreen->driScreen->fd;
    int to = 0;
    int ret;

    do {
	ret = drmRadeonWaitForIdleCP( fd );
    } while ( ( ret == -EBUSY ) && ( to++ < radeon_ctx->CPtimeout ) );

    if ( ret < 0 ) {
	drmRadeonEngineReset( fd );
	fprintf( stderr, "Error: Radeon timed out... exiting\n" );
	exit( -1 );
    }
}


void radeonDDInitIoctlFuncs( GLcontext *ctx )
{
    ctx->Driver.Clear	= radeonDDClear;
}
