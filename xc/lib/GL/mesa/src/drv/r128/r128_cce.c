/* $XFree86: xc/lib/GL/mesa/src/drv/r128/r128_cce.c,v 1.2 2000/06/26 05:41:29 martin Exp $ */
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

#include "r128_init.h"
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_state.h"
#include "r128_reg.h"
#include "r128_cce.h"

#include "mem.h"

#define R128_TIMEOUT        2000000

typedef void (*r128_fire_vertices_func)( r128ContextPtr r128ctx, int discard );

r128_get_buffer_func		r128GetBufferLocked;
r128_fire_vertices_func		r128FireVerticesLocked;


static void r128RingStatus( r128ContextPtr r128ctx )
{
   r128ScreenPtr r128scrn = r128ctx->r128Screen;
   unsigned char *R128MMIO = r128scrn->mmio;

   fprintf( stderr, "GUI_STAT           = 0x%08x\n",
	    (unsigned int) INREG( R128_GUI_STAT ) );
   fprintf( stderr, "PM4_STAT           = 0x%08x\n",
	    (unsigned int) INREG( R128_PM4_STAT ) );
   fprintf( stderr, "PM4_BUFFER_DL_WPTR = 0x%08x\n",
	    (unsigned int) INREG( R128_PM4_BUFFER_DL_WPTR ) );
   fprintf( stderr, "PM4_BUFFER_DL_RPTR = 0x%08x\n",
	    (unsigned int) INREG( R128_PM4_BUFFER_DL_RPTR ) );
   fprintf( stderr, "ringWrite          = 0x%08x\n",
	    r128ctx->sarea->ringWrite );
   fprintf( stderr, "*ringReadPtr       = 0x%08x\n",
	    *r128scrn->ringReadPtr );
}



/* =============================================================
 * State upload - can be placed directly in kernel module
 */

static void r128DDPrintUpload( const char *msg, GLuint flags )
{
   fprintf( stderr,
	    "%s: (0x%x) %s%s%s%s%s%s%s%s%s\n",
	    msg,
	    flags,
	    (flags & R128_UPLOAD_CORE)		? "core, " : "",
	    (flags & R128_UPLOAD_CONTEXT)	? "context, " : "",
	    (flags & R128_UPLOAD_SETUP)		? "setup, " : "",
	    (flags & R128_UPLOAD_TEX0)		? "tex0, " : "",
	    (flags & R128_UPLOAD_TEX1)		? "tex1, " : "",
	    (flags & R128_UPLOAD_MASKS)		? "masks, " : "",
	    (flags & R128_UPLOAD_WINDOW)	? "window, " : "",
	    (flags & R128_UPLOAD_CLIPRECTS)	? "cliprects, " : "",
	    (flags & R128_REQUIRE_QUIESCENCE)	? "quiescence, " : "" );
}

/* Upload the hardware state.  This will be done inside the kernel
 * module, but we break it out to get the SAREA state communication
 * channel open.
 * NOTE: This will NOT submit the command packet to the hardware.
 */
void r128UploadHwStateLocked( r128ContextPtr r128ctx )
{
   R128SAREAPrivPtr sarea = r128ctx->sarea;
   r128_context_regs_t *regs = &sarea->ContextState;
   r128_texture_regs_t *tex0 = &sarea->TexState[0];
   r128_texture_regs_t *tex1 = &sarea->TexState[1];
   int i;

   if ( R128_DEBUG & DEBUG_VERBOSE_MSG ) {
      r128DDPrintUpload( "r128UploadHwState", sarea->dirty );
   }

   if ( sarea->dirty & R128_UPLOAD_CORE ) {
      R128CCE0( R128_CCE_PACKET0, R128_SCALE_3D_CNTL, 0 );
      R128CCE( regs->scale_3d_cntl );
      sarea->dirty &= ~R128_UPLOAD_CORE;
   }

   if ( sarea->dirty & R128_UPLOAD_CONTEXT ) {
      R128CCE0( R128_CCE_PACKET0, R128_DST_PITCH_OFFSET_C, 11 );
      R128CCE( regs->dst_pitch_offset_c );
      R128CCE( regs->dp_gui_master_cntl_c );
      R128CCE( regs->sc_top_left_c );
      R128CCE( regs->sc_bottom_right_c );
      R128CCE( regs->z_offset_c );
      R128CCE( regs->z_pitch_c );
      R128CCE( regs->z_sten_cntl_c );
      R128CCE( regs->tex_cntl_c );
      R128CCE( regs->misc_3d_state_cntl_reg );
      R128CCE( regs->texture_clr_cmp_clr_c );
      R128CCE( regs->texture_clr_cmp_msk_c );
      R128CCE( regs->fog_color_c );
      sarea->dirty &= ~R128_UPLOAD_CONTEXT;
   }

   if ( sarea->dirty & R128_UPLOAD_SETUP ) {
      R128CCE1( R128_CCE_PACKET1, R128_PM4_VC_FPU_SETUP, R128_SETUP_CNTL );
      R128CCE( regs->pm4_vc_fpu_setup );
      R128CCE( regs->setup_cntl );
      sarea->dirty &= ~R128_UPLOAD_SETUP;
   }

   if ( sarea->dirty & R128_UPLOAD_MASKS ) {
      R128CCE0( R128_CCE_PACKET0, R128_DP_WRITE_MASK, 0 );
      R128CCE( regs->dp_write_mask );
      R128CCE0( R128_CCE_PACKET0, R128_STEN_REF_MASK_C, 1 );
      R128CCE( regs->sten_ref_mask_c );
      R128CCE( regs->plane_3d_mask_c );
      sarea->dirty &= ~R128_UPLOAD_MASKS;
   }

   if ( sarea->dirty & R128_UPLOAD_WINDOW ) {
      R128CCE0( R128_CCE_PACKET0, R128_WINDOW_XY_OFFSET, 0 );
      R128CCE( regs->window_xy_offset );
      sarea->dirty &= ~R128_UPLOAD_WINDOW;
   }

   if ( sarea->dirty & R128_UPLOAD_TEX0 ) {
      R128CCE0( R128_CCE_PACKET0, R128_PRIM_TEX_CNTL_C,
		R128_TEX_MAXLEVELS + 2 );
      R128CCE( tex0->tex_cntl );
      R128CCE( tex0->tex_combine_cntl );
      R128CCE( regs->tex_size_pitch_c );
      for ( i = 0 ; i < R128_TEX_MAXLEVELS ; i++ ) {
	 R128CCE( tex0->tex_offset[i] );
      }
      R128CCE0( R128_CCE_PACKET0, R128_CONSTANT_COLOR_C, 1 );
      R128CCE( regs->constant_color_c );
      R128CCE( tex0->tex_border_color );
      sarea->dirty &= ~R128_UPLOAD_TEX0;
   }

   if ( sarea->dirty & R128_UPLOAD_TEX1 ) {
      R128CCE0( R128_CCE_PACKET0, R128_SEC_TEX_CNTL_C,
		R128_TEX_MAXLEVELS + 1 );
      R128CCE( tex1->tex_cntl );
      R128CCE( tex1->tex_combine_cntl );
      for ( i = 0 ; i < R128_TEX_MAXLEVELS ; i++ ) {
	 R128CCE( tex1->tex_offset[i] );
      }
      R128CCE0( R128_CCE_PACKET0, R128_SEC_TEXTURE_BORDER_COLOR_C, 0 );
      R128CCE( tex1->tex_border_color );
      sarea->dirty &= ~R128_UPLOAD_TEX1;
   }

   /* Turn off the texture cache flushing */
   sarea->ContextState.tex_cntl_c &= ~R128_TEX_CACHE_FLUSH;
}

/* Upload up to three of the given cliprects.
 * NOTE: This will NOT submit the command packet to the hardware.
 */
static void r128UploadClipRectsLocked( r128ContextPtr r128ctx,
				       XF86DRIClipRectPtr pc, int nc )
{
   CARD32 aux_sc_cntl = 0x00000000;

   if ( R128_DEBUG & DEBUG_VERBOSE_MSG ) {
      fprintf( stderr, "%s:\n", __FUNCTION__ );
   }

   if ( !pc ) return;

   if ( nc >= 1 ) {
      R128CCE0( R128_CCE_PACKET0, R128_AUX1_SC_LEFT, 3 );
      R128CCE( pc[0].x1   + r128ctx->drawX );
      R128CCE( pc[0].x2-1 + r128ctx->drawX );
      R128CCE( pc[0].y1   + r128ctx->drawY );
      R128CCE( pc[0].y2-1 + r128ctx->drawY );

      aux_sc_cntl |= R128_AUX1_SC_EN | R128_AUX1_SC_MODE_OR;

      if ( R128_DEBUG & DEBUG_VERBOSE_MSG ) {
	 fprintf( stderr, "    box %d,%d - %d,%d\n",
		  pc[0].x1, pc[0].y1, pc[0].x2, pc[0].y2 );
      }
   }
   if ( nc >= 2 ) {
      R128CCE0( R128_CCE_PACKET0, R128_AUX2_SC_LEFT, 3 );
      R128CCE( pc[1].x1   + r128ctx->drawX );
      R128CCE( pc[1].x2-1 + r128ctx->drawX );
      R128CCE( pc[1].y1   + r128ctx->drawY );
      R128CCE( pc[1].y2-1 + r128ctx->drawY );

      aux_sc_cntl |= R128_AUX2_SC_EN | R128_AUX2_SC_MODE_OR;

      if ( R128_DEBUG & DEBUG_VERBOSE_MSG ) {
	 fprintf( stderr, "    box %d,%d - %d,%d\n",
		  pc[1].x1, pc[1].y1, pc[1].x2, pc[1].y2 );
      }
   }
   if ( nc >= 3 ) {
      R128CCE0( R128_CCE_PACKET0, R128_AUX3_SC_LEFT, 3 );
      R128CCE( pc[2].x1   + r128ctx->drawX );
      R128CCE( pc[2].x2-1 + r128ctx->drawX );
      R128CCE( pc[2].y1   + r128ctx->drawY );
      R128CCE( pc[2].y2-1 + r128ctx->drawY );

      aux_sc_cntl |= R128_AUX3_SC_EN | R128_AUX3_SC_MODE_OR;

      if ( R128_DEBUG & DEBUG_VERBOSE_MSG ) {
	 fprintf( stderr, "    box %d,%d - %d,%d\n",
		  pc[2].x1, pc[2].y1, pc[2].x2, pc[2].y2 );
      }
   }

   R128CCE0( R128_CCE_PACKET0, R128_AUX_SC_CNTL, 0 );
   R128CCE( aux_sc_cntl );
}


/* =============================================================
 * Hardware vertex buffer handling
 */

/* Get a new VB from the pool of vertex buffers in AGP space.
 */
static drmBufPtr r128_get_buffer_locked( r128ContextPtr r128ctx )
{
   int fd = r128ctx->r128Screen->driScreen->fd;
   int ret = 0;
   int index = 0;
   int to = 0;
   drmBufPtr buf = NULL;

   while ( !buf && ( to++ < r128ctx->CCEtimeout ) ) {
      ret = drmR128VertexBuffer( fd, &index, 0, 0, 0, 1 );

      if ( ret == 0 ) {
	 buf = &r128ctx->r128Screen->vbBufs->list[index];
	 buf->used = 0;
#if ENABLE_PERF_BOXES
	 /* Bump the performance counter */
	 r128ctx->c_vertexBuffers++;
#endif
	 return buf;
      }
   }

   if ( !buf ) {
      drmR128EngineReset( fd );
      fprintf( stderr, "Error: Could not get new VB... exiting\n" );
      exit( -1 );
   }

   return buf;
}

static void r128_fire_vertices_locked( r128ContextPtr r128ctx, int discard )
{
#if 0
   r128ScreenPtr r128scrn = r128ctx->r128Screen;
   int vertsize = r128ctx->vertsize;
   int format = r128ctx->vc_format;
   int index = r128ctx->vert_buf->idx;
   int offset = r128scrn->vbOffset + index * r128scrn->vbBufSize;
   int size = r128ctx->vert_buf->used / (vertsize * sizeof(GLuint));
   int fd = r128scrn->driScreen->fd;
   int to = 0;
   int ret, i = 0;
   CARD32 prim;
#else
   r128ScreenPtr r128scrn = r128ctx->r128Screen;
   int fd = r128scrn->driScreen->fd;
   int index = r128ctx->vert_buf->idx;
   int used = r128ctx->vert_buf->used;
#endif

   if ( R128_DEBUG & DEBUG_VERBOSE_MSG ) {
      fprintf( stderr, "%s: nbox=%d nc=%d\n",
	       __FUNCTION__, r128ctx->sarea->nbox,
	       r128ctx->numClipRects );
   }

   drmR128VertexBuffer( fd, &index, used, 1, discard, 0 );


#if 0
   prim = R128_CCE_VC_CNTL_PRIM_TYPE_TRI_LIST;

   /* Upload the cliprects in sets of three
    */
   do {
      if ( i < r128ctx->sarea->nbox ) {
	 r128UploadClipRectsLocked( r128ctx,
				    &r128ctx->sarea->boxes[i],
				    r128ctx->sarea->nbox - i );
      }

      /* Render the vertex buffer
       */
      R128CCE3( R128_CCE_PACKET3_3D_RNDR_GEN_INDX_PRIM, 3 );
      R128CCE( offset );
      R128CCE( size );
      R128CCE( format );
      R128CCE( prim | R128_CCE_VC_CNTL_PRIM_WALK_LIST |
	       (size << R128_CCE_VC_CNTL_NUM_SHIFT) );

      R128CCE_SUBMIT_PACKET();

      i += 3;
   } while ( i < r128ctx->sarea->nbox );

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
#endif

   r128ctx->vert_buf = NULL;
}

static drmBufPtr r128_get_ring_locked( r128ContextPtr r128ctx )
{
   r128ScreenPtr r128scrn = r128ctx->r128Screen;
   drmBufPtr buf = NULL;

   buf = (drmBufPtr) MALLOC( sizeof(*buf) );

   buf->idx = -666;
   buf->total = r128scrn->vbBufSize;
   buf->used = 0;
   buf->address = (drmAddress *) MALLOC( r128scrn->vbBufSize );

#if ENABLE_PERF_BOXES
   /* Bump the performance counter */
   r128ctx->c_vertexBuffers++;
#endif

   return buf;
}

static void r128_fire_ring_locked( r128ContextPtr r128ctx, int discard )
{
   int vertsize = r128ctx->vertsize;
   int format = r128ctx->vc_format;
   int size = r128ctx->vert_buf->used / (vertsize * sizeof(GLuint));
   drmBufPtr buf = r128ctx->vert_buf;
   int dwords = buf->used >> 2;
   CARD32 prim;

   prim = R128_CCE_VC_CNTL_PRIM_TYPE_TRI_LIST;

   /* Send the vertex buffer to the hardware */
   BEGIN_CLIP_LOOP( r128ctx );
   {
      R128CCE3( R128_CCE_PACKET3_3D_RNDR_GEN_PRIM, dwords + 1 );
      R128CCE( format );
      R128CCE( prim | R128_CCE_VC_CNTL_PRIM_WALK_RING |
	       (size << R128_CCE_VC_CNTL_NUM_SHIFT) );

      memcpy( &r128ctx->CCEbuf[r128ctx->CCEcount], buf->address, buf->used );
      r128ctx->CCEcount += dwords;

      R128CCE_SUBMIT_PACKET();
   }
   END_CLIP_LOOP( r128ctx );

   FREE( buf->address );
   FREE( buf );

   r128ctx->vert_buf = NULL;
}

void r128FlushVerticesLocked( r128ContextPtr r128ctx )
{
   XF86DRIClipRectPtr pbox = r128ctx->pClipRects;
   int nbox = r128ctx->numClipRects;
   drmBufPtr buffer = r128ctx->vert_buf;
   int i;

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

      r128FireVerticesLocked( r128ctx, 1 );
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

	 r128FireVerticesLocked( r128ctx, discard );
      }
   }

   r128ctx->dirty &= ~R128_UPLOAD_CLIPRECTS;
}


/* Allocate some space in the current vertex buffer.  If the current
 * buffer is full, flush it and grab another one.
 */
CARD32 *r128AllocVertexDwords( r128ContextPtr r128ctx, int dwords )
{
   return r128AllocVertexDwordsInline( r128ctx, dwords );
}


/* ================================================================ */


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
   r128ctx->elt_buf = r128_get_buffer_locked( r128ctx );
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


void r128VertexBuffersInit( r128ScreenPtr r128scrn )
{
   if ( !r128scrn->IsPCI ) {
      r128GetBufferLocked = r128_get_buffer_locked;
      r128FireVerticesLocked = r128_fire_vertices_locked;
   } else {
      r128GetBufferLocked = r128_get_ring_locked;
      r128FireVerticesLocked = r128_fire_ring_locked;
   }

   /* Provide a fallback for Rage 128 Pro cards until we fix the lockups */
   if (getenv("LIBGL_USE_RING_VB")) {
      r128GetBufferLocked = r128_get_ring_locked;
      r128FireVerticesLocked = r128_fire_ring_locked;
   }
}
