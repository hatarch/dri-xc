/* $XFree86$ */
/**************************************************************************

Copyright 2000, 2001 ATI Technologies Inc., Ontario, Canada, and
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
 *   Kevin E. Martin <martin@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "radeon_context.h"
#include "radeon_state.h"
#include "radeon_ioctl.h"

#include "mem.h"
#include "macros.h"
#include "swrast/swrast.h"

#define RADEON_TIMEOUT             2048
#define USE_IN_MEMORY_SCRATCH_REGS 0


/* =============================================================
 * Hardware vertex buffer handling
 */

/* Get a new VB from the pool of vertex buffers in AGP space.
 */
drmBufPtr radeonGetBufferLocked( radeonContextPtr rmesa )
{
   int fd = rmesa->radeonScreen->driScreen->fd;
   int index = 0;
   int size = 0;
   drmDMAReq dma;
   drmBufPtr buf = NULL;
   int to = 0;
   int ret;

   dma.context = rmesa->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = 1;
   dma.request_size = RADEON_BUFFER_SIZE;
   dma.request_list = &index;
   dma.request_sizes = &size;
   dma.granted_count = 0;

   while ( !buf && ( to++ < RADEON_TIMEOUT ) ) {
      ret = drmDMA( fd, &dma );

      if ( ret == 0 ) {
	 buf = &rmesa->radeonScreen->buffers->list[index];
	 buf->used = 0;
	 /* Bump the performance counter */
	 rmesa->c_vertexBuffers++;
	 return buf;
      }
   }

   if ( !buf ) {
      drmRadeonEngineReset( fd );
      UNLOCK_HARDWARE( rmesa );
      fprintf( stderr, "Error: Could not get new VB... exiting\n" );
      exit( -1 );
   }

   return buf;
}

static GLboolean intersect_rect( XF86DRIClipRectPtr out,
				 XF86DRIClipRectPtr a,
				 XF86DRIClipRectPtr b )
{
   *out = *a;
   if ( b->x1 > out->x1 ) out->x1 = b->x1;
   if ( b->y1 > out->y1 ) out->y1 = b->y1;
   if ( b->x2 < out->x2 ) out->x2 = b->x2;
   if ( b->y2 < out->y2 ) out->y2 = b->y2;
   if ( out->x1 >= out->x2 ) return GL_FALSE;
   if ( out->y1 >= out->y2 ) return GL_FALSE;
   return GL_TRUE;
}



static void emit_prim( radeonContextPtr rmesa )
{
   GLuint prim = rmesa->primnr++;
   GLuint dirty = rmesa->dirty;   

   /* Make sure we keep a copy of the initial state.  
    */

   rmesa->prim[prim].prim = rmesa->hw_primitive;
   rmesa->prim[prim].start = rmesa->vertex_last_prim;
   rmesa->prim[prim].finish = rmesa->vertex_low;   
   rmesa->prim[prim].numverts = rmesa->num_verts;
   rmesa->prim[prim].stateidx = 0xff;
   rmesa->prim[prim].vc_format = rmesa->vc_format;
   rmesa->num_verts = 0;


   /* Copy some extra state, but don't necessarily emit it.
    */
   if (prim == 0) {
      dirty = RADEON_UPLOAD_CONTEXT_ALL;
      if (rmesa->texunit[0].texobj) dirty |= RADEON_UPLOAD_TEX0;
      if (rmesa->texunit[1].texobj) dirty |= RADEON_UPLOAD_TEX1;
   }


   if (dirty) 
   {
      GLuint state = rmesa->statenr++;

      rmesa->prim[prim].stateidx = state;
      rmesa->state[state].dirty = rmesa->dirty;

      if ( dirty & RADEON_UPLOAD_CONTEXT ) {
	 memcpy( &rmesa->state[state].context, 
		 &rmesa->s_context, 
		 sizeof(rmesa->s_context) );
      }

      if ( dirty & RADEON_UPLOAD_LINE ) {
	 memcpy( &rmesa->state[state].line, 
		 &rmesa->s_line, 
		 sizeof(rmesa->s_line) );
      }

      if ( dirty & RADEON_UPLOAD_BUMPMAP ) {
	 memcpy( &rmesa->state[state].bumpmap, 
		 &rmesa->s_bumpmap, 
		 sizeof(rmesa->s_bumpmap) );
      }

      if ( dirty & RADEON_UPLOAD_MASKS ) {
	 memcpy( &rmesa->state[state].mask, 
		 &rmesa->s_mask, 
		 sizeof(rmesa->s_mask) );
      }

      if ( dirty & RADEON_UPLOAD_VIEWPORT ) {
	 memcpy( &rmesa->state[state].viewport, 
		 &rmesa->s_viewport, 
		 sizeof(rmesa->s_viewport) );
      }

      if ( dirty & RADEON_UPLOAD_SETUP ) {
	 memcpy( &rmesa->state[state].setup, 
		 &rmesa->s_setup, 
		 sizeof(rmesa->s_setup) );
      }


      if ( dirty & RADEON_UPLOAD_MISC ) {
	 memcpy( &rmesa->state[state].misc, 
		 &rmesa->s_misc, 
		 sizeof(rmesa->s_misc) );
      }

      /* Assemble the texture state, combining the texture object and
       * texture environment state into the hardware texture unit state.
       */
      if ( dirty & RADEON_UPLOAD_TEX0 ) {
	 radeon_texture_regs_t *tex = &rmesa->state[state].texunit[0];
	 radeonTexObjPtr t0 = rmesa->texunit[0].texobj;

	 tex->pp_txfilter = t0->pp_txfilter | rmesa->texunit[0].pp_txfilter;
	 tex->pp_txformat = t0->pp_txformat | RADEON_TXF_ST_ROUTE_STQ0;
	 tex->pp_txoffset = t0->pp_txoffset;
	 tex->pp_border_color = t0->pp_border_color;
	 tex->pp_txcblend = rmesa->texunit[0].pp_txcblend;
	 tex->pp_txablend = rmesa->texunit[0].pp_txablend;
	 tex->pp_tfactor = rmesa->texunit[0].pp_tfactor;
      }

      if (rmesa->dirty & RADEON_UPLOAD_TEX1) {
	 radeon_texture_regs_t *tex = &rmesa->state[state].texunit[1];
	 radeonTexObjPtr t1 = rmesa->texunit[1].texobj;

	 tex->pp_txfilter = t1->pp_txfilter | rmesa->texunit[1].pp_txfilter;
	 tex->pp_txformat = t1->pp_txformat | RADEON_TXF_ST_ROUTE_STQ1;
	 tex->pp_txoffset = t1->pp_txoffset;
	 tex->pp_border_color = t1->pp_border_color;
	 tex->pp_txcblend = rmesa->texunit[1].pp_txcblend;
	 tex->pp_txablend = rmesa->texunit[1].pp_txablend;
	 tex->pp_tfactor = rmesa->texunit[1].pp_tfactor;
      }

      rmesa->state_tex[0][state] = rmesa->texunit[0].texobj;
      rmesa->state_tex[1][state] = rmesa->texunit[1].texobj;
      rmesa->dirty = 0;
   }

   rmesa->vertex_last_prim = rmesa->vertex_low;
}


void radeonFlushPrimsLocked( radeonContextPtr rmesa )
{
   XF86DRIClipRectPtr pbox = rmesa->pClipRects;
   int nbox = rmesa->numClipRects;
   drmBufPtr buffer = rmesa->vertex_buffer;
   RADEONSAREAPrivPtr sarea = rmesa->sarea;
   int fd = rmesa->driScreen->fd;
   int i;

/*     fprintf(stderr, "prims %d states %d dma %d\n",  */
/*  	   rmesa->primnr, rmesa->statenr, rmesa->vertex_low); */

   /* Copy internal state buffer to sarea (will be fixed with per-context
    * mappings).
    */
   memcpy(sarea->state, 
	  rmesa->state, 
	  rmesa->statenr * sizeof(rmesa->state[0]));

   memcpy(sarea->prim, 
	  rmesa->prim, 
	  rmesa->primnr * sizeof(rmesa->prim[0]));	
   sarea->primnr = rmesa->primnr;
	  
   if ( !nbox )
      sarea->primnr = 0;
   else if ( nbox >= RADEON_NR_SAREA_CLIPRECTS ) {
      rmesa->upload_cliprects = 1;
      for (i = 0 ; i < rmesa->statenr ; i++)
	 sarea->state[0].dirty |= sarea->state[i].dirty;
      if (!rmesa->state_tex[0][0]) sarea->state[0].dirty &= ~RADEON_UPLOAD_TEX0;
      if (!rmesa->state_tex[1][0]) sarea->state[0].dirty &= ~RADEON_UPLOAD_TEX1;
   }

   if ( !rmesa->upload_cliprects || !sarea->primnr )
   {
      if ( nbox == 1 ) {
	 sarea->nbox = 0;
      } else {
	 sarea->nbox = nbox;
      }

      fprintf(stderr, "case a %d boxes %d prims %d states\n",
	      sarea->nbox, sarea->primnr, rmesa->statenr);
      drmRadeonFlushPrims( fd, buffer->idx, 1 );
   }
   else
   {
      for ( i = 0 ; i < nbox ; ) {
	 int nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS, nbox );
	 XF86DRIClipRectPtr b = sarea->boxes;
	 int discard = 0;

	 /* TODO: Precalculate this intersection:
	  */
	 if ( rmesa->scissor ) {
	    sarea->nbox = 0;
	    
	    for ( ; i < nr ; i++ ) {
	       *b = pbox[i];
	       if ( intersect_rect( b, b, &rmesa->scissor_rect ) ) {
		  sarea->nbox++;
		  b++;
	       }
	    }

	    /* Culled?
	     */
	    if ( !sarea->nbox ) {
	       if ( nr < nbox ) continue;
	       sarea->primnr = 0;
	    }
	 } else {
	    sarea->nbox = nr - i;
	    for ( ; i < nr ; i++) {
	       *b++ = pbox[i];
	    }
	 }

	 /* Finished with the buffer?
	  */
	 if ( nr == nbox ) {
	    discard = 1;
	 }

	 fprintf(stderr, "case a %d boxes %d prims %d states, discard: %d\n",
		 sarea->nbox, sarea->primnr, rmesa->statenr, discard);
	 drmRadeonFlushPrims( fd, buffer->idx, discard );
      }
   }

   rmesa->vertex_buffer = 0;
   rmesa->vertex_addr = 0;
   rmesa->vertex_low = 0;
   rmesa->vertex_high = 0;
   rmesa->vertex_last_prim = 0;
   rmesa->primnr = 0;
   rmesa->statenr = 0;
   rmesa->upload_cliprects = 0;
   rmesa->num_verts = 0;
}

void radeonFlushPrimsGetBuffer( radeonContextPtr rmesa )
{
   if (rmesa->vertex_low != rmesa->vertex_last_prim)  
      emit_prim( rmesa );

   LOCK_HARDWARE(rmesa);

   if (rmesa->vertex_buffer)
      radeonFlushPrimsLocked( rmesa );      

   rmesa->vertex_buffer = radeonGetBufferLocked( rmesa );
   rmesa->vertex_high = rmesa->vertex_buffer->total;
   rmesa->vertex_addr = (char *)rmesa->vertex_buffer->address;
   rmesa->vertex_low = 0;
   rmesa->num_verts = 0;
   rmesa->vertex_last_prim = rmesa->vertex_low;
   UNLOCK_HARDWARE(rmesa);

/*     memset(rmesa->vertex_addr, 0, rmesa->vertex_high); */
}


void radeonFlushPrims( radeonContextPtr rmesa ) 
{
   if (rmesa->vertex_buffer) {
      if (rmesa->vertex_low != rmesa->vertex_last_prim)  
	 emit_prim( rmesa );

      LOCK_HARDWARE( rmesa );
      radeonFlushPrimsLocked( rmesa );
      UNLOCK_HARDWARE( rmesa );
   }
}

void radeonEmitPrim( radeonContextPtr rmesa )
{
   ASSERT(rmesa->vertex_buffer);
   emit_prim( rmesa );

   if (1 ||
       rmesa->primnr == RADEON_MAX_PRIMS || 
       rmesa->statenr == RADEON_MAX_STATES) {
      LOCK_HARDWARE(rmesa);
      radeonFlushPrimsLocked(rmesa);
      UNLOCK_HARDWARE(rmesa);
   }
   else {
#if 0
      if (rmesa->vertex_low & 0x4) {
	 (void) radeonAllocDmaLow( rmesa, 4 );  /* alignment */
	 rmesa->vertex_last_prim = rmesa->vertex_low;
      }
      (void) radeonAllocDmaLow( rmesa, 4 );	    /* header */
#endif
      rmesa->vertex_last_prim = rmesa->vertex_low;
      rmesa->num_verts = 0;
   }
}


/* ================================================================
 * Texture uploads
 */

void radeonFireBlitLocked( radeonContextPtr rmesa, drmBufPtr buffer,
			   GLint offset, GLint pitch, GLint format,
			   GLint x, GLint y, GLint width, GLint height )
{
   GLint ret;

   ret = drmRadeonTextureBlit( rmesa->driFd, buffer->idx,
			       offset, pitch, format,
			       x, y, width, height );

   if ( ret ) {
      UNLOCK_HARDWARE( rmesa );
      fprintf( stderr, "drmRadeonTextureBlit: return = %d\n", ret );
      exit( 1 );
   }
}


/* ================================================================
 * SwapBuffers with client-side throttling
 */

#define RADEON_MAX_OUTSTANDING	2

/* Throttle the frame rate -- only allow one pending swap buffers
 * request at a time.
 * GH: We probably don't want a timeout here, as we can wait as
 * long as we want for a frame to complete.  If it never does, then
 * the card has locked.
 */
#if USE_IN_MEMORY_SCRATCH_REGS
static int radeonWaitForFrameCompletion( radeonContextPtr rmesa )
{
   RADEONSAREAPrivPtr sarea = rmesa->sarea;
   __volatile__ CARD32 *scratch = rmesa->radeonScreen->scratch;
   CARD32 frame;
   int wait = 0;

   while ( 1 ) {
      /* Read the frame counter from the in-memory copy of the scratch
       * register.  Nifty, eh?  Should significantly reduce the bus
       * traffic for SwapBuffers-limited apps (generally pretty trivial
       * ones, but anyway).
       */
      frame = scratch[0];
      if ( sarea->last_frame - frame <= RADEON_MAX_OUTSTANDING ) {
	 break;
      }
      wait++;
   }

   return wait;
}
#else
static void delay( void ) {
/* Prevent an optimizing compiler from removing a spin loop */
}

static int radeonWaitForFrameCompletion( radeonContextPtr rmesa )
{
   unsigned char *RADEONMMIO = rmesa->radeonScreen->mmio.map;
   RADEONSAREAPrivPtr sarea = rmesa->sarea;
   CARD32 frame;
   int wait = 0;
   int i;

   while ( 1 ) {
      frame = INREG( RADEON_LAST_FRAME_REG );
      if ( sarea->last_frame - frame <= RADEON_MAX_OUTSTANDING ) {
	 break;
      }
      wait++;
      /* Spin in place a bit so we aren't hammering the bus */
      for ( i = 0 ; i < 1024 ; i++ ) {
	 delay();
      }
   }

   return wait;
}
#endif

/* Copy the back color buffer to the front color buffer.
 */
void radeonSwapBuffers( radeonContextPtr rmesa )
{
   GLint nbox = rmesa->numClipRects;
   GLint i;
   GLint ret;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "\n%s( %p )\n\n", __FUNCTION__, rmesa->glCtx );
   }

   RADEON_FIREVERTICES( rmesa );

   LOCK_HARDWARE( rmesa );

   /* Throttle the frame rate -- only allow one pending swap buffers
    * request at a time.
    */
   if ( !radeonWaitForFrameCompletion( rmesa ) ) {
      rmesa->hardwareWentIdle = 1;
   } else {
      rmesa->hardwareWentIdle = 0;
   }

   for ( i = 0 ; i < nbox ; ) {
      GLint nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS , nbox );
      XF86DRIClipRectPtr box = rmesa->pClipRects;
      XF86DRIClipRectPtr b = rmesa->sarea->boxes;
      GLint n = 0;

      for ( ; i < nr ; i++ ) {
	 *b++ = *(XF86DRIClipRectRec *)&box[i];
	 n++;
      }
      rmesa->sarea->nbox = n;

      ret = drmRadeonSwapBuffers( rmesa->driFd );

      if ( ret ) {
	 fprintf( stderr, "drmRadeonSwapBuffers: return = %d\n", ret );
	 UNLOCK_HARDWARE( rmesa );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( rmesa );

   RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_MASKS);
   rmesa->upload_cliprects = 1;

   /* Log the performance counters if necessary */
   radeonPerformanceCounters( rmesa );
}

void radeonPageFlip( radeonContextPtr rmesa )
{
   GLint ret;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "\n%s( %p ): page=%d\n\n",
	       __FUNCTION__, rmesa->glCtx, rmesa->currentPage );
   }

   RADEON_FIREVERTICES( rmesa );

   LOCK_HARDWARE( rmesa );

   /* Throttle the frame rate -- only allow one pending swap buffers
    * request at a time.
    */
   if ( !radeonWaitForFrameCompletion( rmesa ) ) {
      rmesa->hardwareWentIdle = 1;
   } else {
      rmesa->hardwareWentIdle = 0;
   }

   /* The kernel will have been initialized to perform page flipping
    * on a swapbuffers ioctl.
    */
   ret = drmRadeonSwapBuffers( rmesa->driFd );

   UNLOCK_HARDWARE( rmesa );

   if ( ret ) {
      fprintf( stderr, "drmRadeonSwapBuffers: return = %d\n", ret );
      exit( 1 );
   }

   if ( rmesa->currentPage == 0 ) {
	 rmesa->drawOffset = rmesa->radeonScreen->frontOffset;
	 rmesa->drawPitch  = rmesa->radeonScreen->frontPitch;
	 rmesa->currentPage = 1;
   } else {
	 rmesa->drawOffset = rmesa->radeonScreen->backOffset;
	 rmesa->drawPitch  = rmesa->radeonScreen->backPitch;
	 rmesa->currentPage = 0;
   }

   RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
   rmesa->s_context.rb3d_coloroffset = rmesa->drawOffset;
   rmesa->s_context.rb3d_colorpitch = rmesa->drawPitch;

   /* Log the performance counters if necessary */
   radeonPerformanceCounters( rmesa );
}

void radeonPerformanceCounters( radeonContextPtr rmesa )
{
}

void radeonPerformanceBoxesLocked( radeonContextPtr rmesa )
{
}

/* ================================================================
 * Buffer clear
 */
#define RADEON_MAX_CLEARS	256

static void radeonClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
			 GLint cx, GLint cy, GLint cw, GLint ch )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = rmesa->driDrawable;
   RADEONSAREAPrivPtr sarea = rmesa->sarea;
#if USE_IN_MEMORY_SCRATCH_REGS
   __volatile__ CARD32 *scratch = rmesa->radeonScreen->scratch;
#else
   unsigned char *RADEONMMIO = rmesa->radeonScreen->mmio.map;
#endif
   CARD32 clear;
   GLuint flags = 0;
   GLint ret, i;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s:  all=%d cx=%d cy=%d cw=%d ch=%d\n",
	       __FUNCTION__, all, cx, cy, cw, ch );
   }

   RADEON_FIREVERTICES( rmesa );

   if ( mask & DD_FRONT_LEFT_BIT ) {
      flags |= DRM_RADEON_FRONT;
      mask &= ~DD_FRONT_LEFT_BIT;
   }

   if ( mask & DD_BACK_LEFT_BIT ) {
      flags |= DRM_RADEON_BACK;
      mask &= ~DD_BACK_LEFT_BIT;
   }

   if ( mask & DD_DEPTH_BIT ) {
      if ( ctx->Depth.Mask ) {
	 flags |= DRM_RADEON_DEPTH;
      }
      mask &= ~DD_DEPTH_BIT;
   }
#if 0
   /* FIXME: Add stencil support */
   if ( mask & DD_STENCIL_BIT ) {
      flags |= DRM_RADEON_DEPTH;
      mask &= ~DD_STENCIL_BIT;
   }
#endif

   if ( flags ) {
      /* Flip top to bottom */
      cx += dPriv->x;
      cy  = dPriv->y + dPriv->h - cy - ch;

      LOCK_HARDWARE( rmesa );

      /* Throttle the number of clear ioctls we do.
       */
#if USE_IN_MEMORY_SCRATCH_REGS
      while ( 1 ) {
	 clear = scratch[2];
	 if ( sarea->last_clear - clear <= RADEON_MAX_CLEARS ) {
	    break;
	 }
      }
#else
      while ( 1 ) {
	 clear = INREG( RADEON_LAST_CLEAR_REG );
	 if ( sarea->last_clear - clear <= RADEON_MAX_CLEARS ) {
	    break;
	 }
	 /* Spin in place a bit so we aren't hammering the bus */
	 for ( i = 0 ; i < 1024 ; i++ ) {
	    delay();
	 }
      }
#endif

/*        if ( rmesa->dirty ) { */
/*  	 radeonEmitHwStateLocked( rmesa ); */
/*        } */

      for ( i = 0 ; i < rmesa->numClipRects ; ) {
	 GLint nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS, rmesa->numClipRects );
	 XF86DRIClipRectPtr box = rmesa->pClipRects;
	 XF86DRIClipRectPtr b = rmesa->sarea->boxes;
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

	 rmesa->sarea->nbox = n;

	    fprintf( stderr,
		     "drmRadeonClear: flag 0x%x color %x depth %x nbox %d\n",
		     flags,
		     (GLuint)rmesa->ClearColor,
		     (GLuint)rmesa->ClearDepth,
		     rmesa->sarea->nbox );
	 if ( RADEON_DEBUG & DEBUG_VERBOSE_IOCTL ) {
	 }

	 ret = drmRadeonClear( rmesa->driFd, flags,
			       cx, cy, cw, ch,
			       rmesa->ClearColor, 
			       rmesa->s_mask.rb3d_planemask,
			       rmesa->ClearDepth );

	 if ( ret ) {
	    UNLOCK_HARDWARE( rmesa );
	    fprintf( stderr, "drmRadeonClear: return = %d\n", ret );
	    exit( 1 );
	 }
      }

      UNLOCK_HARDWARE( rmesa );
      rmesa->upload_cliprects = 1;
   }
 
   if (mask)
      _swrast_Clear( ctx, mask, all, cx, cy, cw, ch );
}


void radeonWaitForIdleLocked( radeonContextPtr rmesa )
{
    int fd = rmesa->radeonScreen->driScreen->fd;
    int to = 0;
    int ret;

    do {
	ret = drmRadeonWaitForIdleCP( fd );
    } while ( ( ret == -EBUSY ) && ( to++ < RADEON_TIMEOUT ) );

    if ( ret < 0 ) {
	drmRadeonEngineReset( fd );
	UNLOCK_HARDWARE( rmesa );
	fprintf( stderr, "Error: Radeon timed out... exiting\n" );
	exit( -1 );
    }
}


void radeonInitIoctlFuncs( GLcontext *ctx )
{
    ctx->Driver.Clear = radeonClear;
}



/* 64-bit align the next element address, and then make room for the
 * next indexed prim packet header.
 */
#define ALIGN_NEXT_ELT( rmesa )						\
do {									\
   rmesa->next_elt = (GLushort *)					\
      (((GLuint)rmesa->next_elt + 7) & ~0x7);				\
   rmesa->next_elt = (GLushort *)					\
      ((GLubyte *)rmesa->next_elt + RADEON_INDEX_PRIM_OFFSET);		\
} while (0)

