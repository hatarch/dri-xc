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
#include "macros.h"

#include "swrast/swrast.h"

#define MACH64_TIMEOUT        2048


/* =============================================================
 * Hardware vertex buffer handling
 */

/* Get a new VB from the pool of vertex buffers in AGP space.
 */
drmBufPtr mach64GetBufferLocked( mach64ContextPtr mmesa )
{
   int fd = mmesa->mach64Screen->driScreen->fd;
   int index = 0;
   int size = 0;
   drmDMAReq dma;
   drmBufPtr buf = NULL;
   int to = 0;
   int ret;

   dma.context = mmesa->hHWContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = 1;
   dma.request_size = MACH64_BUFFER_SIZE;
   dma.request_list = &index;
   dma.request_sizes = &size;
   dma.granted_count = 0;

   while ( !buf && ( to++ < MACH64_TIMEOUT ) ) {
      ret = drmDMA( fd, &dma );

      if ( ret == 0 ) {
	 buf = &mmesa->mach64Screen->buffers->list[index];
	 buf->used = 0;
	 return buf;
      }
   }

   if ( !buf ) {
      drmMach64EngineReset( fd );
      UNLOCK_HARDWARE( mmesa );
      fprintf( stderr, "Error: Could not get new VB... exiting\n" );
      exit( -1 );
   }

   return buf;
}

#if 0
void mach64FlushVerticesLocked( mach64ContextPtr mmesa )
{
   if( mmesa->vert_buf && mmesa->vert_buf->address ) {
      CARD32 * p = mmesa->vert_buf->address;
      unsigned used = mmesa->vert_buf->used >> 2;
      
      /* HACK!!!  This is evil shit...
       */
      if ( mmesa->dirty ) {
	 mach64EmitHwStateLocked( mmesa );
      }
      if ( mmesa->sarea->dirty ) {
	 mach64UploadHwStateLocked( mmesa );
      }

      while(used)
      {
	 unsigned reg, count;

	 reg = *p & 0xffff;
	 count = (*p >> 16) + 1;

	 p++;
	 used--;
	 
	 while(count && used)
	 {
	    unsigned data;

	    data = *p;

	    MACH64_WRITE( reg, data );
	    
	    p++;
	    used--;
	    count--;
	 }
      }
   }
}
#else
void mach64FlushVerticesLocked( mach64ContextPtr mmesa )
{
   XF86DRIClipRectPtr pbox = mmesa->pClipRects;
   int nbox = mmesa->numClipRects;
   drmBufPtr buffer = mmesa->vert_buf;
   int count = mmesa->num_verts;
   int prim = mmesa->hw_primitive;
   int fd = mmesa->driScreen->fd;
   int i;

   mmesa->num_verts = 0;
   mmesa->vert_buf = NULL;

   if ( !buffer )
      return;

#if 0
   if ( mmesa->dirty & ~MACH64_UPLOAD_CLIPRECTS )
      mach64EmitHwStateLocked( mmesa );

   if ( !nbox )
      count = 0;

   if ( nbox >= MACH64_NR_SAREA_CLIPRECTS )
      mmesa->dirty |= MACH64_UPLOAD_CLIPRECTS;

   if ( !count || !(mmesa->dirty & MACH64_UPLOAD_CLIPRECTS) )
   {
      if ( nbox < 3 ) {
	 mmesa->sarea->nbox = 0;
      } else {
	 mmesa->sarea->nbox = nbox;
      }

      drmMach64FlushVertexBuffer( fd, prim, buffer->idx, count, 1 );
   }
   else
   {
      for ( i = 0 ; i < nbox ; ) {
	 int nr = MIN2( i + MACH64_NR_SAREA_CLIPRECTS, nbox );
	 XF86DRIClipRectPtr b = mmesa->sarea->boxes;
	 int discard = 0;

	 mmesa->sarea->nbox = nr - i;
	 for ( ; i < nr ; i++ ) {
	    *b++ = pbox[i];
	 }

	 /* Finished with the buffer?
	  */
	 if ( nr == nbox ) {
	    discard = 1;
	 }

	 mmesa->sarea->dirty |= MACH64_UPLOAD_CLIPRECTS;
	 drmMach64FlushVertexBuffer( fd, prim, buffer->idx, count, discard );
      }
   }
#else
   /*fprintf(stderr, "idx = %u, offset=0x%08x, used=%u\n", buffer->idx, buffer->address, buffer->used );*/
   /* HACK!!!  This is evil shit...
    */
   if ( mmesa->dirty ) {
      mach64EmitHwStateLocked( mmesa );
   }
   if ( mmesa->sarea->dirty ) {
      mach64UploadHwStateLocked( mmesa );
   }

   drmMach64FlushVertexBuffer( fd, prim, buffer->idx, buffer->used, 1 );
#endif

   mmesa->dirty &= ~MACH64_UPLOAD_CLIPRECTS;
}
#endif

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
void mach64CopyBuffer( const __DRIdrawablePrivate *dPriv )
{
   mach64ContextPtr mmesa;
   GLint nbox, i, ret;
   XF86DRIClipRectPtr pbox;

   assert(dPriv);
   assert(dPriv->driContextPriv);
   assert(dPriv->driContextPriv->driverPrivate);

   mmesa = (mach64ContextPtr) dPriv->driContextPriv->driverPrivate;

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

   /* use front buffer cliprects */
   nbox = dPriv->numClipRects;
   pbox = dPriv->pClipRects;

   for ( i = 0 ; i < nbox ; ) {
      GLint nr = MIN2( i + MACH64_NR_SAREA_CLIPRECTS , nbox );
      XF86DRIClipRectPtr b = mmesa->sarea->boxes;
      GLint n = 0;

      for ( ; i < nr ; i++ ) {
	 *b++ = pbox[i];
	 n++;
      }
      mmesa->sarea->nbox = n;

      ret = drmMach64SwapBuffers( mmesa->driFd );

      if ( ret ) {
	 fprintf( stderr, "drmMach64SwapBuffers: return = %d\n", ret );
	 exit( 1 );
      }
   }

   if ( MACH64_DEBUG & DEBUG_ALWAYS_SYNC ) {
      drmMach64WaitForIdle( mmesa->driFd );
   }

   UNLOCK_HARDWARE( mmesa );

   mmesa->dirty |= (MACH64_UPLOAD_CONTEXT |
		    MACH64_UPLOAD_MISC |
		    MACH64_UPLOAD_CLIPRECTS);
}


/* ================================================================
 * Buffer clear
 */

static void mach64DDClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
			   GLint cx, GLint cy, GLint cw, GLint ch )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT( ctx );
   __DRIdrawablePrivate *dPriv = mmesa->driDrawable;
   GLuint flags = 0;
   GLint i;
   GLint ret;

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

   if ( flags ) {
   
      /* Flip top to bottom */
      cx += mmesa->drawX;
      cy  = mmesa->drawY + dPriv->h - cy - ch;
   
      LOCK_HARDWARE( mmesa );
   
      /* HACK!!!
       */
      if ( mmesa->dirty & ~MACH64_UPLOAD_CLIPRECTS ) {
         mach64EmitHwStateLocked( mmesa );
      }
   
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
	       *b++ = box[i];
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
   			    mmesa->ClearColor, mmesa->ClearDepth );
   
         if ( ret ) {
   	 fprintf( stderr, "drmMach64Clear: return = %d\n", ret );
   	 exit( 1 );
         }
      }
   
      UNLOCK_HARDWARE( mmesa );
   
      mmesa->dirty |= (MACH64_UPLOAD_CONTEXT |
   		    MACH64_UPLOAD_MISC |
   		    MACH64_UPLOAD_CLIPRECTS);
   }

   if ( mask )
      _swrast_Clear( ctx, mask, all, cx, cy, cw, ch );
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



static void mach64DDPrintDirty( const char *msg, GLuint state )
{
   fprintf( stderr,
	    "%s: (0x%x) %s%s%s%s%s%s%s%s%s%s%s%s\n",
	    msg,
	    state,
	    (state & MACH64_UPLOAD_DST_OFF_PITCH) ? "dst_off_pitch, " : "",
	    (state & MACH64_UPLOAD_Z_ALPHA_CNTL)  ? "z_alpha_cntl, " : "",
	    (state & MACH64_UPLOAD_SCALE_3D_CNTL) ? "scale_3d_cntl, " : "",
	    (state & MACH64_UPLOAD_DP_FOG_CLR)    ? "dp_fog_clr, " : "",
	    (state & MACH64_UPLOAD_DP_WRITE_MASK) ? "dp_write_mask, " : "",
	    (state & MACH64_UPLOAD_DP_PIX_WIDTH)  ? "dp_pix_width, " : "",
	    (state & MACH64_UPLOAD_SETUP_CNTL)    ? "setup_cntl, " : "",
	    (state & MACH64_UPLOAD_TEXTURE)       ? "texture, " : "",
	    (state & MACH64_UPLOAD_MISC)          ? "misc, " : "",
	    (state & MACH64_UPLOAD_TEX0IMAGE)     ? "tex0 image, " : "",
	    (state & MACH64_UPLOAD_TEX1IMAGE)     ? "tex1 image, " : "",
	    (state & MACH64_UPLOAD_CLIPRECTS)     ? "cliprects, " : "" );
}

void mach64UploadHwStateLocked( mach64ContextPtr mmesa )
{
   ATISAREAPrivPtr sarea = mmesa->sarea;
   mach64_context_regs_t *regs = &(sarea->ContextState);

   if ( MACH64_DEBUG & DEBUG_VERBOSE_MSG & 0) {
      mach64DDPrintDirty( "mach64UploadHwStateLocked", sarea->dirty );
   }

   if ( sarea->dirty & MACH64_UPLOAD_MISC ) {
      MACH64_WRITE( MACH64_DP_MIX, regs->dp_mix );
      MACH64_WRITE( MACH64_DP_SRC, regs->dp_src );
      MACH64_WRITE( MACH64_CLR_CMP_CNTL, regs->clr_cmp_cntl );
      MACH64_WRITE( MACH64_GUI_TRAJ_CNTL, regs->gui_traj_cntl );
      sarea->dirty &= ~MACH64_UPLOAD_MISC;
   }

   if ( sarea->dirty & MACH64_UPLOAD_DST_OFF_PITCH ) {
      MACH64_WRITE( MACH64_DST_OFF_PITCH, regs->dst_off_pitch );
      sarea->dirty &= ~MACH64_UPLOAD_DST_OFF_PITCH;
   }
   if ( sarea->dirty & MACH64_UPLOAD_Z_OFF_PITCH ) {
      MACH64_WRITE( MACH64_Z_OFF_PITCH, regs->z_off_pitch );
      sarea->dirty &= ~MACH64_UPLOAD_Z_OFF_PITCH;
   }
   if ( sarea->dirty & MACH64_UPLOAD_Z_ALPHA_CNTL ) {
      MACH64_WRITE( MACH64_Z_CNTL, regs->z_cntl );
      MACH64_WRITE( MACH64_ALPHA_TST_CNTL, regs->alpha_tst_cntl );
      sarea->dirty &= ~MACH64_UPLOAD_Z_ALPHA_CNTL;
   }
   if ( sarea->dirty & MACH64_UPLOAD_SCALE_3D_CNTL ) {
      MACH64_WRITE( MACH64_SCALE_3D_CNTL, regs->scale_3d_cntl );
      sarea->dirty &= ~MACH64_UPLOAD_SCALE_3D_CNTL;
   }
   if ( sarea->dirty & MACH64_UPLOAD_DP_FOG_CLR ) {
      MACH64_WRITE( MACH64_DP_FOG_CLR, regs->dp_fog_clr );
      sarea->dirty &= ~MACH64_UPLOAD_DP_FOG_CLR;
   }
   if ( sarea->dirty & MACH64_UPLOAD_DP_WRITE_MASK ) {
      MACH64_WRITE( MACH64_DP_WRITE_MASK, regs->dp_write_mask );
      sarea->dirty &= ~MACH64_UPLOAD_DP_WRITE_MASK;
   }
   if ( sarea->dirty & MACH64_UPLOAD_DP_PIX_WIDTH ) {
      MACH64_WRITE( MACH64_DP_PIX_WIDTH, regs->dp_pix_width );
      sarea->dirty &= ~MACH64_UPLOAD_DP_PIX_WIDTH;
   }
   if ( sarea->dirty & MACH64_UPLOAD_SETUP_CNTL ) {
      MACH64_WRITE( MACH64_SETUP_CNTL, regs->setup_cntl );
      sarea->dirty &= ~MACH64_UPLOAD_SETUP_CNTL;
   }

   if ( sarea->dirty & MACH64_UPLOAD_TEXTURE ) {
      GLuint offset = ((regs->tex_size_pitch & 0xf0) >> 2);

      MACH64_WRITE( MACH64_TEX_SIZE_PITCH, regs->tex_size_pitch );
      MACH64_WRITE( MACH64_TEX_CNTL, regs->tex_cntl );
      MACH64_WRITE( MACH64_SECONDARY_TEX_OFF, regs->secondary_tex_off );
      MACH64_WRITE( MACH64_TEX_0_OFF + offset, regs->tex_offset );

      sarea->dirty &= ~MACH64_UPLOAD_TEXTURE;
   }

   if ( sarea->dirty & MACH64_UPLOAD_CLIPRECTS ) {
      MACH64_WRITE( MACH64_SC_LEFT_RIGHT, regs->sc_left_right );
      MACH64_WRITE( MACH64_SC_TOP_BOTTOM, regs->sc_top_bottom );
      sarea->dirty &= ~MACH64_UPLOAD_CLIPRECTS;
   }

   sarea->dirty = 0;
}



void mach64DDInitIoctlFuncs( GLcontext *ctx )
{
    ctx->Driver.Clear = mach64DDClear;
}
