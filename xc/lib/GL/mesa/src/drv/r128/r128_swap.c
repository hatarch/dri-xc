/* $XFree86: xc/lib/GL/mesa/src/drv/r128/r128_swap.c,v 1.2 2000/08/25 13:42:30 dawes Exp $ */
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

#include "r128_init.h"
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_reg.h"
#include "r128_cce.h"
#include "r128_state.h"
#include "r128_vb.h"
#include "r128_tex.h"
#include "r128_swap.h"


#if ENABLE_PERF_BOXES

/*
 * Add hardware commands to draw a filled box for the debugging display.
 */
static void r128ClearBoxLocked( r128ContextPtr r128ctx,
				int x, int y, int w, int h,
				int r, int g, int b )
{
   int dst_bpp;
   int color;
   CARD32 pitch, offset;

   switch ( r128ctx->BufferSize ) {
   case 16:
      dst_bpp = R128_GMC_DST_16BPP;
      break;
   case 24:
      dst_bpp = R128_GMC_DST_24BPP;
      break;
   case 32:
   default:
      dst_bpp = R128_GMC_DST_32BPP;
      break;
   }

   offset = r128ctx->drawOffset;
   pitch  = r128ctx->drawPitch >> 3;

   x += r128ctx->driDrawable->x;
   y += r128ctx->driDrawable->y;

   color = r128PackColor( r128ctx->BufferSize, r, g, b, 0 );

   R128CCE3( R128_CCE_PACKET3_CNTL_PAINT_MULTI, 4 );

   R128CCE( R128_GMC_DST_PITCH_OFFSET_CNTL
	    | R128_GMC_BRUSH_SOLID_COLOR
	    | dst_bpp
	    | R128_GMC_SRC_DATATYPE_COLOR
	    | R128_ROP3_P
	    | R128_GMC_CLR_CMP_CNTL_DIS
	    | R128_GMC_AUX_CLIP_DIS );

   R128CCE( (pitch << 21) | (offset >> 5) );
   R128CCE( color );

   R128CCE( (x << 16) | y );
   R128CCE( (w << 16) | h );

   R128CCE_SUBMIT_PACKET();

   r128ctx->new_state |= R128_NEW_CONTEXT;
   r128ctx->dirty |= R128_UPLOAD_CONTEXT | R128_UPLOAD_MASKS;
}

/*
 * Draw some small boxes in the corner of the buffer based on some
 * performance information.
 */
void r128PerformanceBoxesLocked( r128ContextPtr r128ctx )
{
   int		w, t;

   if ( !r128ctx->boxes ) {
      return;
   }

   /* Draw a box to show we are active, so if it is't seen
    * it means that it is completely software based rendering
    */
   if ( R128CCE_USE_RING_BUFFER( r128ctx->r128Screen->CCEMode ) ) {
      r128ClearBoxLocked( r128ctx, 4, 4, 8, 8, 255, 0, 255 );
   } else {
      r128ClearBoxLocked( r128ctx, 4, 4, 8, 8, 255, 255, 255 );
   }

   /* Draw a red box if we had to wait for drawing to complete
    * (software render or texture swap)
    */
   if ( r128ctx->c_drawWaits ) {
      r128ClearBoxLocked( r128ctx, 16, 4, 8, 8, 255, 0, 0 );
   }

   /* Draw a yellow box if textures were swapped */
   if ( r128ctx->c_textureSwaps ) {
      r128ClearBoxLocked( r128ctx, 40, 4, 8, 8, 255, 255, 0 );
   }

   /* Draw a green box if we had to wait for the previous frame
    * to complete (full utilization)
    */
   if ( !r128ctx->hardwareWentIdle ) {
      r128ClearBoxLocked( r128ctx, 64, 4, 8, 8, 0, 255, 0 );
   }

   /* Draw bars to represent the utilization of the vertex buffers */
   r128ClearBoxLocked( r128ctx, 4, 16, 252, 4, 32, 32, 32 );
   t = r128ctx->r128Screen->vbMapSize / r128ctx->r128Screen->vbBufSize;
   w = 252 * r128ctx->c_vertexBuffers / t;
   if ( w < 1 ) {
      w = 1;
   }
   if ( r128ctx->c_vertexBuffers > t ) {
      r128ClearBoxLocked( r128ctx, 4, 16, 252, 4, 255, 32, 32 );
   } else {
      r128ClearBoxLocked( r128ctx, 4, 16, w, 4, 196, 128, 128 );
   }
}

#endif /* ENABLE_PERF_BOXES */


static void delay( void ) {
/* Prevent an optimizing compiler from removing a spin loop */
}

#define R128_MAX_OUTSTANDING	1

/* Throttle the frame rate -- only allow one pending swap buffers
 * request at a time.
 * GTH: We probably don't want a timeout here, as we can wait as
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

#if 0
      fprintf( stderr, "%s: frame=%d last=%d diff=%d",
	       __FUNCTION__, frame, r128ctx->sarea->last_frame,
	       r128ctx->sarea->last_frame - frame );
      if ( r128ctx->sarea->last_frame - frame <= R128_MAX_OUTSTANDING ) {
	 fprintf( stderr, " done!\n" );
	 break;
      }
      fprintf( stderr, "\n" );
#else
      if ( r128ctx->sarea->last_frame - frame <= R128_MAX_OUTSTANDING ) {
	 break;
      }
#endif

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
   __DRIdrawablePrivate *dPriv = r128ctx->driDrawable;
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
