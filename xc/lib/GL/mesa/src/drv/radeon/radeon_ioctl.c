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
 *   Keith Whitwell <keithw@tungstengraphics.com>
 *
 */

#include "radeon_context.h"
#include "radeon_state.h"
#include "radeon_ioctl.h"
#include "radeon_tcl.h"

#include "mem.h"
#include "macros.h"
#include "swrast/swrast.h"
#include "simple_list.h"


static void radeonWaitForIdle( radeonContextPtr rmesa );

/* =============================================================
 * Kernel command buffer handling
 */

static void print_state_atom( struct radeon_state_atom *state )
{
   int i;

   fprintf(stderr, "emit %s/%d\n", state->name, state->cmd_size);
   for (i = 0 ; i < state->cmd_size ; i++) 
      fprintf(stderr, "\t%s[%d]: %x\n", state->name, i, state->cmd[i]);
}

static void emit_state( radeonContextPtr rmesa )
{
   struct radeon_state_atom *state, *tmp;

   if (RADEON_DEBUG & (DEBUG_STATE|DEBUG_PRIMS))
      fprintf(stderr, "%s\n", __FUNCTION__);

   /* Somewhat overkill:
    */
   if (rmesa->lost_context) {
      if (RADEON_DEBUG & (DEBUG_STATE|DEBUG_PRIMS|DEBUG_IOCTL))
	 fprintf(stderr, "%s - lost context\n", __FUNCTION__); 
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.ctx) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.set) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lin) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.msk) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.vpt) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.msc) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.tex[0]) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.tex[1]) );
      move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.zbs) );
      if (!(rmesa->TclFallback & RADEON_TCL_FALLBACK_TCL_DISABLE)) {
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.mtl) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.tcl) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.mat[0]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.mat[1]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.mat[2]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.mat[3]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.mat[4]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.eye) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.e2c) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.fog) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.glt) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.grd) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[0]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[1]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[2]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[3]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[4]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[5]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[6]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.lit[7]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.ucp[0]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.ucp[1]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.ucp[2]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.ucp[3]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.ucp[4]) );
	 move_to_tail(&(rmesa->hw.dirty), &(rmesa->hw.ucp[5]) );
      }
      rmesa->lost_context = 0;
   }

   /* Todo: don't maintain this state when tcl is disabled:
    */
   if (rmesa->TclFallback & RADEON_TCL_FALLBACK_TCL_DISABLE) {
      foreach_s( state, tmp, &(rmesa->hw.dirty) ) 
	 if (state->is_tcl) 
	    move_to_head( &(rmesa->hw.clean), state );
   }


   {    
      GLuint sz = 0;
      char *dest;

      foreach( state, &(rmesa->hw.dirty) ) 
	 sz += state->cmd_size;

      dest = radeonAllocCmdBuf( rmesa, sz * 4, __FUNCTION__);

      foreach_s( state, tmp, &(rmesa->hw.dirty) ) {
	 memcpy( dest, state->cmd, state->cmd_size * 4);
	 dest += state->cmd_size * 4;
	 move_to_head( &(rmesa->hw.clean), state );
	 if (RADEON_DEBUG & DEBUG_STATE)
	    fprintf(stderr, "emit %s/%d\n", state->name, state->cmd_size); 
      }      
   }
}


void radeonEmitCurrentPrim( radeonContextPtr rmesa, const char *caller )
{
   char *dest;
   drmRadeonCmdHeader *cmd;
   drmRadeonTclPrim *prim;
   GLuint low, last_prim, num_verts;
   
   if (RADEON_DEBUG & DEBUG_STATE)
      fprintf(stderr, "%s from %s\n", __FUNCTION__, caller); 

   /* Need to do this to prevent recursion:
    */
   low = rmesa->dma.low;
   last_prim = rmesa->dma.last_prim;
   num_verts = rmesa->dma.num_verts;
   rmesa->dma.low = (rmesa->dma.low + 0x7) & ~0x7;  /* alignment */
   rmesa->dma.last_prim = rmesa->dma.low;
   rmesa->dma.num_verts = 0;

   emit_state( rmesa );
   
   dest = radeonAllocCmdBuf( rmesa, sizeof(*cmd) + sizeof(*prim), 
			     __FUNCTION__ );

   cmd = (drmRadeonCmdHeader *)dest;
   cmd->primitive.cmd_type = RADEON_CMD_PRIMITIVE;
   cmd->primitive.buf_idx = rmesa->dma.current.buf->buf->idx;
   dest += sizeof(*cmd);
   

   prim = (drmRadeonTclPrim *)dest;
   prim->prim = rmesa->hw_primitive;
   prim->start = last_prim;
   prim->finish = low;
   prim->vc_format = rmesa->vertex_format;

   if (rmesa->hw_primitive & RADEON_CP_VC_CNTL_PRIM_WALK_IND) {
      prim->numverts = (rmesa->dma.indexed_verts.start - 
			rmesa->dma.area_start) / 64;
   }
   else {
      prim->numverts = num_verts;
   }

   if (RADEON_DEBUG & DEBUG_PRIMS)
      fprintf(stderr, "%s: hwprim 0x%x vfmt 0x%x %d..%d %d verts \n",
	      __FUNCTION__,
	      prim->prim,
	      prim->vc_format,
	      prim->start,
	      prim->finish,
	      (prim->prim & RADEON_CP_VC_CNTL_PRIM_WALK_IND) 
	      ? ((prim->finish-prim->start-20)/2)
	      : prim->numverts);

   if (0)
      if (RADEON_DEBUG & DEBUG_VERTS) {
	 GLubyte *head = rmesa->dma.address + prim->start;
	 GLuint i;
	 for (i = prim->start ; i < rmesa->vertex_size*4*3 ; i += 4, head += 4)
	    fprintf(stderr, "\t%d: %x\n", i, *(int *)head);
      }

/*     radeonFlushCmdBuf( rmesa, __FUNCTION__ ); */
}



/* Fire a section of the retained (indexed_verts) buffer as a regular
 * primtive.  
 */
void radeonEmitArrayPrim( radeonContextPtr rmesa,
			  GLuint bufidx,
			  GLuint hwprim,
			  GLuint start, 
			  GLuint finish, 
			  GLuint numverts )
{
   char *dest;
   drmRadeonCmdHeader *cmd;
   drmRadeonTclPrim *prim;
   
/*     fprintf(stderr, "%s\n", __FUNCTION__); */

   RADEON_NEWPRIM(rmesa);
   emit_state( rmesa );
   
   dest = radeonAllocCmdBuf( rmesa, sizeof(*cmd) + sizeof(*prim), 
			     __FUNCTION__ );

   cmd = (drmRadeonCmdHeader *)dest;
   cmd->primitive.cmd_type = RADEON_CMD_PRIMITIVE;
   cmd->primitive.buf_idx = bufidx;
   dest += sizeof(*cmd);
   
   prim = (drmRadeonTclPrim *)dest;
   prim->prim = hwprim;
   prim->start = start;
   prim->finish = finish;
   prim->vc_format = rmesa->vertex_format;
   prim->numverts = numverts;

   assert(!(rmesa->hw_primitive & RADEON_CP_VC_CNTL_PRIM_WALK_IND));

   if (RADEON_DEBUG & DEBUG_PRIMS)
      fprintf(stderr, "%s: hwprim 0x%x vfmt 0x%x %d..%d %d verts \n",
	      __FUNCTION__,
	      prim->prim,
	      prim->vc_format,
	      prim->start,
	      prim->finish,
	      (prim->prim & RADEON_CP_VC_CNTL_PRIM_WALK_IND) 
	      ? ((prim->finish-prim->start-20)/2)
	      : prim->numverts);

}

/* Note: does not emit any commands to avoid recursion on
 * radeonAllocCmdBuf.
 */
void radeonFlushCmdBuf( radeonContextPtr rmesa, const char *caller )
{
   if (RADEON_DEBUG & DEBUG_IOCTL)
      fprintf(stderr, "%s from %s\n", __FUNCTION__, caller); 

   LOCK_HARDWARE( rmesa );

   if (rmesa->state.scissor.enabled) 
      drmRadeonCmdBuffer( rmesa->dri.fd, 
			  rmesa->store.cmd_used,
			  rmesa->store.cmd_buf,
			  rmesa->state.scissor.numClipRects,
			  (drmClipRectPtr) rmesa->state.scissor.pClipRects);
   else
      drmRadeonCmdBuffer( rmesa->dri.fd, 
			  rmesa->store.cmd_used,
			  rmesa->store.cmd_buf,
			  rmesa->numClipRects,
			  (drmClipRectPtr) rmesa->pClipRects);


   rmesa->store.primnr = 0;
   rmesa->store.statenr = 0;
   rmesa->store.cmd_used = 0;
   rmesa->dma.nr_released_bufs = 0;
   rmesa->lost_context = 1;	

   UNLOCK_HARDWARE( rmesa );

/*     radeonWaitForIdle( rmesa ); */
}


/* =============================================================
 * Hardware vertex buffer handling
 */


void radeonRefillCurrentDmaRegion( radeonContextPtr rmesa )
{
   struct radeon_dma_buffer *dmabuf;
   int fd = rmesa->dri.fd;
   int index = 0;
   int size = 0;
   drmDMAReq dma;
   int ret;

   if (RADEON_DEBUG & DEBUG_IOCTL)
      fprintf(stderr, "%s\n", __FUNCTION__);  

   if (rmesa->dma.low != rmesa->dma.last_prim)
      radeonEmitCurrentPrim( rmesa, __FUNCTION__ );

   if (rmesa->dma.current.buf)
      radeonReleaseDmaRegion( rmesa, &rmesa->dma.current );

   if (rmesa->dma.nr_released_bufs > 4)
      radeonFlushCmdBuf( rmesa, __FUNCTION__ );

   dma.context = rmesa->dri.hwContext;
   dma.send_count = 0;
   dma.send_list = NULL;
   dma.send_sizes = NULL;
   dma.flags = 0;
   dma.request_count = 1;
   dma.request_size = RADEON_BUFFER_SIZE;
   dma.request_list = &index;
   dma.request_sizes = &size;
   dma.granted_count = 0;

   LOCK_HARDWARE(rmesa);
   ret = drmDMA( fd, &dma );
    
   if ( ret != 0 ) {
      UNLOCK_HARDWARE( rmesa );
      fprintf( stderr, "Error: Could not get dma buffer... exiting\n" );
      exit( -1 );
   }
   UNLOCK_HARDWARE(rmesa);

   dmabuf = CALLOC_STRUCT( radeon_dma_buffer );
   dmabuf->buf = &rmesa->radeonScreen->buffers->list[index];
   dmabuf->refcount = 1;

   rmesa->dma.current.buf = dmabuf;
   rmesa->dma.current.start = dmabuf->buf->address;

   rmesa->dma.address = dmabuf->buf->address;
   rmesa->dma.high = dmabuf->buf->total;
   rmesa->dma.low = 0;
   rmesa->dma.last_prim = 0;
   rmesa->dma.num_verts = 0;

   rmesa->c_vertexBuffers++;
}

void radeonReleaseDmaRegion( radeonContextPtr rmesa,
			     struct radeon_dma_region *region )
{
   if (RADEON_DEBUG & DEBUG_IOCTL)
      fprintf(stderr, "%s\n", __FUNCTION__); 

   if (rmesa->dma.low != rmesa->dma.last_prim)
      radeonEmitCurrentPrim( rmesa, __FUNCTION__ );

   if (--region->buf->refcount == 0) {
      drmRadeonCmdHeader *cmd;

      if (RADEON_DEBUG & DEBUG_IOCTL)
	 fprintf(stderr, "%s -- DISCARD BUF\n", __FUNCTION__);  

      cmd = (drmRadeonCmdHeader *)radeonAllocCmdBuf( rmesa, sizeof(*cmd), 
						     __FUNCTION__ );
      cmd->dma.cmd_type = RADEON_CMD_DMA_DISCARD;
      cmd->dma.buf_idx = region->buf->buf->idx;
      FREE(region->buf);
      rmesa->dma.nr_released_bufs++;
   }

   region->buf = 0;
   region->start = 0;
}

/* Allocates a region from rmesa->dma.current.  If there isn't enough
 * space in current, grab a new buffer (and discard what was left of current)
 */
void radeonAllocDmaRegion( radeonContextPtr rmesa, 
			   struct radeon_dma_region *region,
			   int bytes,
			   int alignment )
{
   if (rmesa->dma.low != rmesa->dma.last_prim)
      radeonEmitCurrentPrim( rmesa, __FUNCTION__ );

   if (region->buf)
      radeonReleaseDmaRegion( rmesa, region );

   alignment--;
   rmesa->dma.low = (rmesa->dma.low + alignment) & ~alignment;
   rmesa->dma.last_prim = rmesa->dma.low;

   if ( rmesa->dma.low + bytes > rmesa->dma.high ) 
      radeonRefillCurrentDmaRegion( rmesa );

   region->start = rmesa->dma.address + rmesa->dma.low;
   region->start_offset = rmesa->dma.low;
   region->buf = rmesa->dma.current.buf;
   region->buf->refcount++;

   rmesa->dma.low += bytes;
   rmesa->dma.low = (rmesa->dma.low + 0x7) & ~0x7;  
   rmesa->dma.last_prim = rmesa->dma.low;
}


/* ================================================================
 * SwapBuffers with client-side throttling
 */

#define RADEON_MAX_OUTSTANDING	2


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
      for ( i = 0 ; i < 10000 ; i++ ) {
      }
   }

/*     fprintf(stderr, "%d\n", wait); */
   return wait;
}

/* Copy the back color buffer to the front color buffer.
 */
void radeonCopyBuffer( const __DRIdrawablePrivate *dPriv )
{
   radeonContextPtr rmesa;
   GLint nbox, i, ret;

   assert(dPriv);
   assert(dPriv->driContextPriv);
   assert(dPriv->driContextPriv->driverPrivate);

   rmesa = (radeonContextPtr) dPriv->driContextPriv->driverPrivate;

   if ( RADEON_DEBUG & DEBUG_IOCTL ) {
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

   nbox = rmesa->dri.drawable->numClipRects; /* must be in locked region */

   for ( i = 0 ; i < nbox ; ) {
      GLint nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS , nbox );
      XF86DRIClipRectPtr box = rmesa->dri.drawable->pClipRects;
      XF86DRIClipRectPtr b = rmesa->sarea->boxes;
      GLint n = 0;

      for ( ; i < nr ; i++ ) {
	 *b++ = box[i];
	 n++;
      }
      rmesa->sarea->nbox = n;

      ret = drmRadeonSwapBuffers( rmesa->dri.fd );

      if ( ret ) {
	 fprintf( stderr, "drmRadeonSwapBuffers: return = %d\n", ret );
	 UNLOCK_HARDWARE( rmesa );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( rmesa );
}

void radeonPageFlip( const __DRIdrawablePrivate *dPriv )
{
   radeonContextPtr rmesa;
   GLint ret;

   assert(dPriv);
   assert(dPriv->driContextPriv);
   assert(dPriv->driContextPriv->driverPrivate);

   rmesa = (radeonContextPtr) dPriv->driContextPriv->driverPrivate;

   if ( RADEON_DEBUG & DEBUG_IOCTL ) {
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
   ret = drmRadeonSwapBuffers( rmesa->dri.fd );

   UNLOCK_HARDWARE( rmesa );

   if ( ret ) {
      fprintf( stderr, "drmRadeonSwapBuffers: return = %d\n", ret );
      exit( 1 );
   }

   if ( rmesa->currentPage == 0 ) {
	 rmesa->state.color.drawOffset = rmesa->radeonScreen->frontOffset;
	 rmesa->state.color.drawPitch  = rmesa->radeonScreen->frontPitch;
	 rmesa->currentPage = 1;
   } else {
	 rmesa->state.color.drawOffset = rmesa->radeonScreen->backOffset;
	 rmesa->state.color.drawPitch  = rmesa->radeonScreen->backPitch;
	 rmesa->currentPage = 0;
   }

   RADEON_STATECHANGE( rmesa, ctx );
   rmesa->hw.ctx.cmd[CTX_RB3D_COLOROFFSET] = rmesa->state.color.drawOffset;
   rmesa->hw.ctx.cmd[CTX_RB3D_COLORPITCH]  = rmesa->state.color.drawPitch;
}


/* ================================================================
 * Buffer clear
 */
#define RADEON_MAX_CLEARS	256

static void radeonClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
			 GLint cx, GLint cy, GLint cw, GLint ch )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = rmesa->dri.drawable;
   RADEONSAREAPrivPtr sarea = rmesa->sarea;
   unsigned char *RADEONMMIO = rmesa->radeonScreen->mmio.map;
   CARD32 clear;
   GLuint flags = 0;
   GLuint color_mask = 0;
   GLint ret, i;

   if ( RADEON_DEBUG & DEBUG_IOCTL ) {
      fprintf( stderr, "%s:  all=%d cx=%d cy=%d cw=%d ch=%d\n",
	       __FUNCTION__, all, cx, cy, cw, ch );
   }

   /* Need to cope with lostcontext here as kernel relies on
    * some residual state:
    */
   RADEON_FIREVERTICES( rmesa ); 

   if ( mask & DD_FRONT_LEFT_BIT ) {
      flags |= RADEON_FRONT;
      color_mask = rmesa->hw.msk.cmd[MSK_RB3D_PLANEMASK];
      mask &= ~DD_FRONT_LEFT_BIT;
   }

   if ( mask & DD_BACK_LEFT_BIT ) {
      flags |= RADEON_BACK;
      color_mask = rmesa->hw.msk.cmd[MSK_RB3D_PLANEMASK];
      mask &= ~DD_BACK_LEFT_BIT;
   }

   if ( mask & DD_DEPTH_BIT ) {
      if ( ctx->Depth.Mask ) flags |= RADEON_DEPTH; /* FIXME: ??? */
      mask &= ~DD_DEPTH_BIT;
   }

   if ( (mask & DD_STENCIL_BIT) && rmesa->state.stencil.hwBuffer ) {
      flags |= RADEON_STENCIL;
      mask &= ~DD_STENCIL_BIT;
   }

   if ( mask )
      _swrast_Clear( ctx, mask, all, cx, cy, cw, ch );

   if ( !flags ) 
      return;


   /* Flip top to bottom */
   cx += dPriv->x;
   cy  = dPriv->y + dPriv->h - cy - ch;

   LOCK_HARDWARE( rmesa );

   /* Throttle the number of clear ioctls we do.
    */
   while ( 1 ) {
      clear = INREG( RADEON_LAST_CLEAR_REG );
      if ( sarea->last_clear - clear <= RADEON_MAX_CLEARS ) {
	 break;
      }
      /* Spin in place a bit so we aren't hammering the bus */
      for ( i = 0 ; i < 1024 ; i++ ) {
      }
   }

   for ( i = 0 ; i < dPriv->numClipRects ; ) {
      GLint nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS, dPriv->numClipRects );
      XF86DRIClipRectPtr box = dPriv->pClipRects;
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
	    *b++ = box[i];
	    n++;
	 }
      }

      rmesa->sarea->nbox = n;

      ret = drmRadeonClear( rmesa->dri.fd, flags,
			    rmesa->state.color.clear,
			    rmesa->state.depth.clear,
			    rmesa->hw.msk.cmd[MSK_RB3D_PLANEMASK],
			    rmesa->state.stencil.clear,
			    rmesa->sarea->boxes, rmesa->sarea->nbox );

      if ( ret ) {
	 UNLOCK_HARDWARE( rmesa );
	 fprintf( stderr, "drmRadeonClear: return = %d\n", ret );
	 exit( 1 );
      }
   }

   UNLOCK_HARDWARE( rmesa );
}

#define RADEON_TIMEOUT             512

void radeonWaitForIdleLocked( radeonContextPtr rmesa )
{
    int fd = rmesa->dri.fd;
    int to = 0;
    int ret;

    rmesa->c_drawWaits++;

    do {
	ret = drmRadeonWaitForIdleCP( fd );
    } while ( ( ret == -EBUSY ) && ( to++ < RADEON_TIMEOUT ) );

    if ( ret < 0 ) {
	UNLOCK_HARDWARE( rmesa );
	fprintf( stderr, "Error: Radeon timed out... exiting\n" );
	exit( -1 );
    }
}


static void radeonWaitForIdle( radeonContextPtr rmesa )
{
    LOCK_HARDWARE(rmesa);
    radeonWaitForIdleLocked( rmesa );
    UNLOCK_HARDWARE(rmesa);
}

void radeonFlush( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );

   if (RADEON_DEBUG & DEBUG_IOCTL)
      fprintf(stderr, "%s\n", __FUNCTION__);

   if (rmesa->dma.low != rmesa->dma.last_prim)
      radeonEmitCurrentPrim( rmesa, __FUNCTION__ );
   else if (!is_empty_list(&rmesa->hw.dirty)) 
      emit_state( rmesa );
   
   if (rmesa->store.cmd_used)
      radeonFlushCmdBuf( rmesa, __FUNCTION__ );
}

/* Make sure all commands have been sent to the hardware and have
 * completed processing.
 */
void radeonFinish( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   radeonFlush( ctx );
   radeonWaitForIdle( rmesa );
}


void radeonInitIoctlFuncs( GLcontext *ctx )
{
    ctx->Driver.Clear = radeonClear;
    ctx->Driver.Finish			= radeonFinish;
    ctx->Driver.Flush			= radeonFlush;
}

