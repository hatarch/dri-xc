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

#include "mach64_context.h"
#include "mach64_state.h"
#include "mach64_ioctl.h"

#include "mem.h"


/* =============================================================
 * Hardware vertex buffer handling
 */

/* Get a new VB from the pool of vertex buffers in AGP space.
 */
drmBufPtr mach64GetBufferLocked( mach64ContextPtr mmesa )
{
   return NULL;
}

void mach64FlushVerticesLocked( mach64ContextPtr mmesa )
{
}

/* Allocate some space in the current vertex buffer.  If the current
 * buffer is full, flush it and grab another one.
 */
CARD32 *mach64AllocVertexDwords( mach64ContextPtr mmesa, int dwords )
{
   return mach64AllocVertexDwordsInline( mmesa, dwords );
}



/* ================================================================
 * Texture uploads
 */

void mach64FireBlitLocked( mach64ContextPtr mmesa, drmBufPtr buffer,
			   GLint offset, GLint pitch, GLint format,
			   GLint x, GLint y, GLint width, GLint height )
{
}


/* ================================================================
 * SwapBuffers with client-side throttling
 */

static void delay( void ) {
/* Prevent an optimizing compiler from removing a spin loop */
}

#define MACH64_MAX_OUTSTANDING	2

/* Throttle the frame rate -- only allow one pending swap buffers
 * request at a time.
 * GH: We probably don't want a timeout here, as we can wait as
 * long as we want for a frame to complete.  If it never does, then
 * the card has locked.
 */
static int mach64WaitForFrameCompletion( mach64ContextPtr mmesa )
{
   return 0;
}

/* Copy the back color buffer to the front color buffer.
 */
void mach64SwapBuffers( mach64ContextPtr mmesa )
{
   GLint nbox = mmesa->numClipRects;
   GLint i;
   GLint ret;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "\n********************************\n" );
      fprintf( stderr, "\n%s( %p )\n\n",
	       __FUNCTION__, mmesa->glCtx );
      fflush( stderr );
   }

   /* Flush any outstanding vertex buffers */
   FLUSH_BATCH( mmesa );

   LOCK_HARDWARE( mmesa );

#if 0
   /* Throttle the frame rate -- only allow one pending swap buffers
    * request at a time.
    */
   if ( !mach64WaitForFrameCompletion( mmesa ) ) {
      mmesa->hardwareWentIdle = 1;
   } else {
      mmesa->hardwareWentIdle = 0;
   }
#endif

   for ( i = 0 ; i < nbox ; ) {
      GLint nr = MIN2( i + MACH64_NR_SAREA_CLIPRECTS , nbox );
      XF86DRIClipRectPtr box = mmesa->pClipRects;
      XF86DRIClipRectPtr b = mmesa->sarea->boxes;
      GLint n = 0;

      for ( ; i < nr ; i++ ) {
	 *b++ = *(XF86DRIClipRectRec *)&box[i];
	 n++;
      }
      mmesa->sarea->nbox = n;

      ret = drmMach64SwapBuffers( mmesa->driFd );

      if ( ret ) {
	 fprintf( stderr, "drmMach64SwapBuffers: return = %d\n", ret );
	 exit( 1 );
      }
   }

#if 0
   if ( MACH64_DEBUG & DEBUG_ALWAYS_SYNC ) {
      drmMACH64WaitForIdleCCE( mmesa->driFd );
   }
#endif

   UNLOCK_HARDWARE( mmesa );

#if 0
   mmesa->new_state |= MACH64_NEW_CONTEXT;
   mmesa->dirty |= (MACH64_UPLOAD_CONTEXT |
		    MACH64_UPLOAD_MASKS |
		    MACH64_UPLOAD_CLIPRECTS);
#endif
}


/* ================================================================
 * Buffer clear
 */

static GLbitfield mach64DDClear( GLcontext *ctx,
				 GLbitfield mask, GLboolean all,
				 GLint cx, GLint cy, GLint cw, GLint ch )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT( ctx );
   __DRIdrawablePrivate *dPriv = mmesa->driDrawable;
   GLuint flags = 0;
   GLint ret;
   int i;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s: all=%d %d,%d %dx%d\n",
	       __FUNCTION__, all, cx, cy, cw, ch );
   }

   FLUSH_BATCH( mmesa );

   if ( mmesa->new_state )
      mach64DDUpdateHWState( ctx );

   if ( mask & DD_FRONT_LEFT_BIT ) {
      flags |= DRM_MACH64_FRONT;
      mask &= ~DD_FRONT_LEFT_BIT;
   }

   if ( mask & DD_BACK_LEFT_BIT ) {
      flags |= DRM_MACH64_BACK;
      mask &= ~DD_BACK_LEFT_BIT;
   }

   if ( ( mask & DD_DEPTH_BIT ) && ctx->Depth.Mask ) {
      flags |= DRM_MACH64_DEPTH;
      mask &= ~DD_DEPTH_BIT;
   }


   if ( !flags )
      return mask;

   /* Flip top to bottom */
   cx += dPriv->x;
   cy  = dPriv->y + dPriv->h - cy - ch;

   LOCK_HARDWARE( mmesa );

#if 0
   if ( mmesa->dirty & ~MMESA_UPLOAD_CLIPRECTS ) {
      mach64EmitHwStateLocked( mmesa );
   }
#endif

   for ( i = 0 ; i < mmesa->numClipRects ; ) {
      int nr = MIN2( i + MACH64_NR_SAREA_CLIPRECTS, mmesa->numClipRects );
      XF86DRIClipRectPtr box = mmesa->pClipRects;
      XF86DRIClipRectPtr b = mmesa->sarea->boxes;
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

      mmesa->sarea->nbox = n;

      if ( MACH64_DEBUG & DEBUG_VERBOSE_IOCTL ) {
	 fprintf( stderr,
		  "drmMach64Clear: flag 0x%x color %x depth %x nbox %d\n",
		  flags,
		  (GLuint)mmesa->ClearColor,
		  (GLuint)mmesa->ClearDepth,
		  mmesa->sarea->nbox );
      }

      ret = drmMach64Clear( mmesa->driFd, flags,
			    cx, cy, cw, ch,
			    mmesa->ClearColor, mmesa->ClearDepth,
			    0xffffffff, 0xffffffff );

      if ( ret ) {
	 fprintf( stderr, "drmMach64Clear: return = %d\n", ret );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( mmesa );
   mmesa->dirty |= MACH64_UPLOAD_CLIPRECTS;

   return mask;
}


void mach64WaitForIdleLocked( mach64ContextPtr mmesa )
{
   int fd = mmesa->driFd;
   int to = 0;
   int ret;

   ret = drmMach64WaitForIdle( fd );

   if ( ret < 0 ) {
      fprintf( stderr, "drmMach64WaitForIdle: return = %d\n", ret );
      exit( -1 );
   }
}


void mach64DDInitIoctlFuncs( GLcontext *ctx )
{
    ctx->Driver.Clear = mach64DDClear;
}
