/* $XFree86: xc/lib/GL/mesa/src/drv/r128/r128_cce.c,v 1.3 2000/08/25 13:42:27 dawes Exp $ */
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
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "r128_context.h"
#include "r128_state.h"
#include "r128_ioctl.h"

#include "mem.h"

#define R128_TIMEOUT        2000000


/* =============================================================
 * Hardware vertex buffer handling
 */

/* Get a new VB from the pool of vertex buffers in AGP space.
 */
drmBufPtr r128GetBufferLocked( r128ContextPtr r128ctx )
{
   int fd = r128ctx->r128Screen->driScreen->fd;
   int index = 0;
   int size = 0;
   drmDMAReq dma;
   drmBufPtr buf = NULL;
   int to = 0;
   int ret;

   dma.context = r128ctx->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = 1;
   dma.request_size = R128_BUFFER_SIZE;
   dma.request_list = &index;
   dma.request_sizes = &size;
   dma.granted_count = 0;

   while ( !buf && ( to++ < r128ctx->CCEtimeout ) ) {
      ret = drmDMA( fd, &dma );

      if ( ret == 0 ) {
	 buf = &r128ctx->r128Screen->buffers->list[index];
	 buf->used = 0;
#if ENABLE_PERF_BOXES
	 /* Bump the performance counter */
	 r128ctx->c_vertexBuffers++;
#endif
	 return buf;
      }
      fprintf( stderr, "hmmmm... trying again\n" );
   }

   if ( !buf ) {
      drmR128EngineReset( fd );
      fprintf( stderr, "Error: Could not get new VB... exiting\n" );
      exit( -1 );
   }

   return buf;
}

void r128FlushVerticesLocked( r128ContextPtr r128ctx )
{
   XF86DRIClipRectPtr pbox = r128ctx->pClipRects;
   int nbox = r128ctx->numClipRects;
   drmBufPtr buffer = r128ctx->vert_buf;
   int prim = R128_TRIANGLES;
   int fd = r128ctx->driScreen->fd;
   int i;

   r128ctx->vert_buf = NULL;

   if ( !buffer ) {
      return;
   }

   if ( r128ctx->dirty & ~R128_UPLOAD_CLIPRECTS ) {
      r128EmitHwStateLocked( r128ctx );
   }

   if ( !nbox ) {
      buffer->used = 0;
   }
   if ( nbox >= R128_NR_SAREA_CLIPRECTS ) {
      r128ctx->dirty |= R128_UPLOAD_CLIPRECTS;
   }

   if ( !buffer->used || !(r128ctx->dirty & R128_UPLOAD_CLIPRECTS) )
   {
      if ( nbox == 1 ) {
	 r128ctx->sarea->nbox = 0;
      } else {
	 r128ctx->sarea->nbox = nbox;
      }

      drmR128FlushVertexBuffer( fd, prim, buffer->idx, buffer->used, 1 );
   }
   else
   {
      for (i = 0 ; i < nbox ; ) {
	 int nr = MIN2( i + R128_NR_SAREA_CLIPRECTS, nbox );
	 XF86DRIClipRectPtr b = r128ctx->sarea->boxes;
	 int discard = 0;

	 r128ctx->sarea->nbox = nr - i;
	 for ( ; i < nr ; i++) {
	    *b++ = pbox[i];
	 }

	 /* Finished with the buffer?
	  */
	 if ( nr == nbox ) {
	    discard = 1;
	 }

	 r128ctx->sarea->dirty |= R128_UPLOAD_CLIPRECTS;
	 drmR128FlushVertexBuffer( fd, prim, buffer->idx,
				   buffer->used, discard );
      }
   }

   r128ctx->dirty &= ~R128_UPLOAD_CLIPRECTS;
}



/* ================================================================
 * Indexed vertex buffer handling
 */

static drmBufPtr r128_get_index_locked( r128ContextPtr r128ctx )
{
   drmBufPtr buf = NULL;

   buf = (drmBufPtr) MALLOC( sizeof(*buf) );

   buf->idx = -666;
   buf->total = 16 * 1024;
   buf->used = 0;
   buf->address = (drmAddress *) MALLOC( 16 * 1024 );

#if ENABLE_PERF_BOXES
   /* Bump the performance counter */
   r128ctx->c_vertexBuffers++;
#endif

   return buf;
}

void r128GetEltBufLocked( r128ContextPtr r128ctx )
{
   r128ctx->elt_buf = r128GetBufferLocked( r128ctx );
   r128ctx->index_buf = r128_get_index_locked( r128ctx );
}

void r128FireEltsLocked( r128ContextPtr r128ctx,
			 GLuint num_elts, GLuint discard )
{
#if 0
   r128ScreenPtr r128scrn = r128ctx->r128Screen;
   int vertsize = r128ctx->vertsize;
   int format = r128ctx->vc_format;
   int index = r128ctx->elt_buf->idx;
   int offset = r128scrn->vbOffset;
   int size = r128ctx->elt_buf->total / (vertsize * sizeof(GLuint));
   int total = r128scrn->vbRgn.size / (vertsize * sizeof(GLuint));
   int dwords = (num_elts + 1) >> 1;
   int fd = r128scrn->driScreen->fd;
   int to = 0;
   int ret;
   CARD32 prim;

   fprintf( stderr, "%s: ofs=0x%x sz=%d tot=%d elts=%d dw=%d discard=%d\n",
	    __FUNCTION__, offset, size, total, num_elts, dwords, discard );

   prim = R128_CCE_VC_CNTL_PRIM_TYPE_TRI_LIST;

   /* Send the vertex buffer to the hardware */
   BEGIN_CLIP_LOOP( r128ctx );
   {
      R128CCE3( R128_CCE_PACKET3_3D_RNDR_GEN_INDX_PRIM, dwords + 3 );
      R128CCE( offset );
      R128CCE( total );
      R128CCE( format );
      R128CCE( prim | R128_CCE_VC_CNTL_PRIM_WALK_IND |
	       (num_elts << R128_CCE_VC_CNTL_NUM_SHIFT) );

      memcpy( &r128ctx->CCEbuf[r128ctx->CCEcount],
	      r128ctx->index_buf->address, dwords * sizeof(CARD32) );
      r128ctx->CCEcount += dwords;

      R128CCE_SUBMIT_PACKET();
   }
   END_CLIP_LOOP( r128ctx );

   if ( discard ) {
      /* Tell the kernel to release the vertex buffer */
      do {
	 ret = drmR128FlushVertexBuffers( fd, 1, &index, &size );
      } while ( ( ret == -EBUSY ) && ( to++ < r128ctx->CCEtimeout ) );

      if ( ret < 0 ) {
	 drmR128EngineReset( fd );
	 fprintf( stderr, "Error: Could not flush VB... exiting\n" );
	 exit( -1 );
      }
   }

   to = 0;

   do {
      ret = drmR128WaitForIdle( fd );
   } while ( ( ret == -EBUSY ) && ( to++ < r128ctx->CCEtimeout ) );

   if ( ret < 0 ) {
      drmR128EngineReset( fd );
      fprintf( stderr, "Error: Could not wait for idle... exiting\n" );
      exit( -1 );
   }

   FREE( r128ctx->index_buf->address );
   FREE( r128ctx->index_buf );

   r128ctx->elt_buf = NULL;
   r128ctx->index_buf = NULL;

#endif
}

void r128FlushEltsLocked( r128ContextPtr r128ctx )
{
   if ( r128ctx->first_elt != r128ctx->next_elt ) {
      r128FireEltsLocked( r128ctx,
			  (GLuint)r128ctx->next_elt -
			  (GLuint)r128ctx->first_elt,
			  0 );
      r128ctx->first_elt = r128ctx->next_elt;
   }
}

void r128ReleaseBufLocked( r128ContextPtr r128ctx, drmBufPtr buffer )
{
#if 0
   int index;
   int size;
   int fd = r128ctx->r128Screen->driScreen->fd;
   int to = 0;
   int ret;

   if ( !buffer ) return;

   index = buffer->idx;
   size = buffer->used = 0;

   /* Tell the kernel to release the vertex buffer */
   do {
      ret = drmR128FlushVertexBuffers( fd, 1, &index, &size );
   } while ( ( ret == -EBUSY ) && ( to++ < r128ctx->CCEtimeout ) );

   if ( ret < 0 ) {
      drmR128EngineReset( fd );
      fprintf( stderr, "Error: Could not release VB... exiting\n" );
      exit( -1 );
   }
#endif
}


/* Allocate some space in the current vertex buffer.  If the current
 * buffer is full, flush it and grab another one.
 */
CARD32 *r128AllocVertexDwords( r128ContextPtr r128ctx, int dwords )
{
   return r128AllocVertexDwordsInline( r128ctx, dwords );
}



/* ================================================================
 * Texture uploads
 */

void r128GetBlitBuffersLocked( r128ContextPtr r128ctx, GLint count )
{
   int fd = r128ctx->r128Screen->driScreen->fd;
   int index[R128_MAX_BLIT_BUFFERS];
   int sizes[R128_MAX_BLIT_BUFFERS];
   drmDMAReq dma;
   drmBufPtr buf = NULL;
   int i, to = 0;
   int ret;

   dma.context = r128ctx->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = count;
   dma.request_size = R128_BUFFER_SIZE;
   dma.request_list = index;
   dma.request_sizes = sizes;
   dma.granted_count = 0;

   while ( to++ < r128ctx->CCEtimeout ) {
      ret = drmDMA( fd, &dma );

      if ( ret == 0 ) {
	 for ( i = 0 ; i < dma.granted_count ; i++ ) {
	    buf = &r128ctx->r128Screen->buffers->list[index[i]];
	    buf->used = 0;

	    r128ctx->BlitRects[i].index = index[i];
	    r128ctx->BlitRects[i].x = 0;
	    r128ctx->BlitRects[i].y = 0;
	    r128ctx->BlitRects[i].width = 0;
	    r128ctx->BlitRects[i].height = 0;

	    r128ctx->BlitBuffers[i] = buf;
	 }
	 r128ctx->numBlitBuffers = dma.granted_count;
	 return;
      }
   }

   drmR128EngineReset( fd );
   fprintf( stderr, "Error: Could not get blit buffers... exiting\n" );
   exit( -1 );
}

void r128FireBlitLocked( r128ContextPtr r128ctx,
			 GLint offset, GLint pitch, GLint format )
{
   GLint ret;

   ret = drmR128TextureBlit( r128ctx->driFd, offset, pitch, format,
			     r128ctx->BlitRects, r128ctx->numBlitBuffers );

   if ( ret ) {
      fprintf( stderr, "drmR128TextureBlit: return = %d\n", ret );
      exit( 1 );
   }
}


/* ================================================================
 * SwapBuffers with client-side throttling
 */

static void delay( void ) {
/* Prevent an optimizing compiler from removing a spin loop */
}

#define R128_MAX_OUTSTANDING	4

/* Throttle the frame rate -- only allow one pending swap buffers
 * request at a time.
 * GH: We probably don't want a timeout here, as we can wait as
 * long as we want for a frame to complete.  If it never does, then
 * the card has locked.
 */
static int r128WaitForFrameCompletion( r128ContextPtr r128ctx )
{
   unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
   CARD32 frame;
   int i;
   int wait = 0;

   while ( 1 ) {
      frame = INREG( R128_LAST_FRAME_REG );
      if ( r128ctx->sarea->last_frame - frame <= R128_MAX_OUTSTANDING ) {
	 break;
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
void r128SwapBuffers( r128ContextPtr r128ctx )
{
   GLint i;
   GLint ret;

   if ( R128_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "\n%s( %p )\n\n", __FUNCTION__, r128ctx->glCtx );
   }

   /* Flush any outstanding vertex buffers */
   FLUSH_BATCH( r128ctx );

   LOCK_HARDWARE( r128ctx );

   /* Throttle the frame rate -- only allow one pending swap buffers
    * request at a time.
    */
   if ( !r128WaitForFrameCompletion( r128ctx ) ) {
      r128ctx->hardwareWentIdle = 1;
   } else {
      r128ctx->hardwareWentIdle = 0;
   }

   for ( i = 0 ; i < r128ctx->numClipRects ; ) {
      GLint nr = MIN2( i + R128_NR_SAREA_CLIPRECTS , r128ctx->numClipRects );
      XF86DRIClipRectPtr box = r128ctx->pClipRects;
      XF86DRIClipRectPtr b = r128ctx->sarea->boxes;
      GLint n = 0;

      for ( ; i < nr ; i++ ) {
	 *b++ = *(XF86DRIClipRectRec *)&box[i];
	 n++;
      }
      r128ctx->sarea->nbox = n;

      ret = drmR128SwapBuffers( r128ctx->driFd );

      if ( ret ) {
	 fprintf( stderr, "drmR128SwapBuffers: return = %d\n", ret );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( r128ctx );

   r128ctx->new_state |= R128_NEW_CONTEXT;
   r128ctx->dirty |= (R128_UPLOAD_CONTEXT |
		      R128_UPLOAD_MASKS |
		      R128_UPLOAD_CLIPRECTS);

#if ENABLE_PERF_BOXES
   /* Log the performance counters if necessary */
   r128PerformanceCounters( r128ctx );
#endif
}


/* ================================================================
 * Buffer clear
 */

static GLbitfield r128DDClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
			       GLint cx, GLint cy, GLint cw, GLint ch )
{
   r128ContextPtr r128ctx = R128_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = r128ctx->driDrawable;
   GLuint flags = 0;
   GLint i;
   GLint ret;

   if ( R128_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s:\n", __FUNCTION__ );
   }

   FLUSH_BATCH( r128ctx );

   /* Update and emit any new state.  We need to do this here to catch
    * changes to the masks.
    * FIXME: Just update the masks?
    */
   if ( r128ctx->new_state )
      r128DDUpdateHWState( ctx );

   if ( mask & DD_FRONT_LEFT_BIT ) {
      flags |= DRM_R128_FRONT;
      mask &= ~DD_FRONT_LEFT_BIT;
   }

   if ( mask & DD_BACK_LEFT_BIT ) {
      flags |= DRM_R128_BACK;
      mask &= ~DD_BACK_LEFT_BIT;
   }

   if ( ( mask & DD_DEPTH_BIT ) && ctx->Depth.Mask ) {
      flags |= DRM_R128_DEPTH;
      mask &= ~DD_DEPTH_BIT;
   }
#if 0
   /* FIXME: Add stencil support */
   if ( mask & DD_STENCIL_BIT ) {
      flags |= DRM_R128_DEPTH;
      mask &= ~DD_STENCIL_BIT;
   }
#endif

   /* Flip top to bottom */
   cx += dPriv->x;
   cy  = dPriv->y + dPriv->h - cy - ch;

   LOCK_HARDWARE( r128ctx );

   if ( r128ctx->dirty & ~R128_UPLOAD_CLIPRECTS ) {
      r128EmitHwStateLocked( r128ctx );
   }

   for ( i = 0 ; i < r128ctx->numClipRects ; ) {
      GLint nr = MIN2( i + R128_NR_SAREA_CLIPRECTS , r128ctx->numClipRects );
      XF86DRIClipRectPtr box = r128ctx->pClipRects;
      XF86DRIClipRectPtr b = r128ctx->sarea->boxes;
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

      r128ctx->sarea->nbox = n;

      if ( R128_DEBUG & DEBUG_VERBOSE_IOCTL ) {
	 fprintf( stderr,
		  "drmR128Clear: flag 0x%x color %x depth %x nbox %d\n",
		  flags,
		  (GLuint)r128ctx->ClearColor,
		  (GLuint)r128ctx->ClearDepth,
		  r128ctx->sarea->nbox );
      }

      ret = drmR128Clear( r128ctx->driFd, flags,
			  cx, cy, cw, ch,
			  r128ctx->ClearColor, r128ctx->ClearDepth,
			  0xffffffff, 0xffffffff );

      if ( ret ) {
	 fprintf( stderr, "drmR128Clear: return = %d\n", ret );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( r128ctx );

   r128ctx->dirty |= R128_UPLOAD_CLIPRECTS;

   return mask;
}



/* ================================================================
 * Deprecated function...
 */
void r128SubmitPacketLocked( r128ContextPtr r128ctx,
			     CARD32 *buf, GLuint count )
{
   CARD32 *b;
   int c = count;
   int fd = r128ctx->r128Screen->driScreen->fd;
   int to = 0;
   int ret;

   do {
      b = buf + (count - c);
      ret = drmR128SubmitPacket( fd, b, &c, 0 );
   } while ( ( ret == -EBUSY ) && ( to++ < r128ctx->CCEtimeout ) );

   if ( ret < 0 ) {
      drmR128EngineReset( fd );
      fprintf( stderr, "Error: Could not submit packet... exiting\n" );
      exit( -1 );
   }
}



void r128WaitForIdleLocked( r128ContextPtr r128ctx )
{
    int fd = r128ctx->r128Screen->driScreen->fd;
    int to = 0;
    int ret;

    do {
	ret = drmR128WaitForIdleCCE( fd );
    } while ( ( ret == -EBUSY ) && ( to++ < r128ctx->CCEtimeout ) );

    if ( ret < 0 ) {
	drmR128EngineReset( fd );
	fprintf( stderr, "Error: Rage 128 timed out... exiting\n" );
	exit( -1 );
    }
}


void r128DDInitIoctlFuncs( GLcontext *ctx )
{
    ctx->Driver.Clear	= r128DDClear;
}
