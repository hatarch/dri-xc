/* $XFree86$ */
/**************************************************************************

Copyright 2002 ATI Technologies Inc., Ontario, Canada, and
               Tungsten Graphics Inc., Austin, Texas.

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
ATI, TUNGSTEN GRAPHICS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Keith Whitwell <keith@tungstengraphics.com>
 *
 */

#include "radeon_context.h"
#include "radeon_state.h"
#include "radeon_ioctl.h"
#include "mem.h"

/* Pull apart the cmd_buffer the driver built earlier, and send it to
 * the kernel via radeon drm 1.1 ioctls.  This must all be done
 * holding the lock.  
 */

typedef struct radeon_cmd_buffer {
   int bufsz;
   char *buf;
   int nbox;
   XF86DRIClipRectPtr boxes;
} radeon_cmd_buffer_t;

static struct { 
	int start; 
	int len; 
	const char *name;
} packet[RADEON_MAX_STATE_PACKETS] = {
	{ RADEON_PP_MISC,7,"RADEON_PP_MISC" },
	{ RADEON_PP_CNTL,3,"RADEON_PP_CNTL" },
	{ RADEON_RB3D_COLORPITCH,1,"RADEON_RB3D_COLORPITCH" },
	{ RADEON_RE_LINE_PATTERN,2,"RADEON_RE_LINE_PATTERN" },
	{ RADEON_SE_LINE_WIDTH,1,"RADEON_SE_LINE_WIDTH" },
	{ RADEON_PP_LUM_MATRIX,1,"RADEON_PP_LUM_MATRIX" },
	{ RADEON_PP_ROT_MATRIX_0,2,"RADEON_PP_ROT_MATRIX_0" },
	{ RADEON_RB3D_STENCILREFMASK,3,"RADEON_RB3D_STENCILREFMASK" },
	{ RADEON_SE_VPORT_XSCALE,6,"RADEON_SE_VPORT_XSCALE" },
	{ RADEON_SE_CNTL,2,"RADEON_SE_CNTL" },
	{ RADEON_SE_CNTL_STATUS,1,"RADEON_SE_CNTL_STATUS" },
	{ RADEON_RE_MISC,1,"RADEON_RE_MISC" },
	{ RADEON_PP_TXFILTER_0,6,"RADEON_PP_TXFILTER_0" },
	{ RADEON_PP_BORDER_COLOR_0,1,"RADEON_PP_BORDER_COLOR_0" },
	{ RADEON_PP_TXFILTER_1,6,"RADEON_PP_TXFILTER_1" },
	{ RADEON_PP_BORDER_COLOR_1,1,"RADEON_PP_BORDER_COLOR_1" },
	{ RADEON_PP_TXFILTER_2,6,"RADEON_PP_TXFILTER_2" },
	{ RADEON_PP_BORDER_COLOR_2,1,"RADEON_PP_BORDER_COLOR_2" },
	{ RADEON_SE_ZBIAS_FACTOR,2,"RADEON_SE_ZBIAS_FACTOR" },
	{ RADEON_SE_TCL_OUTPUT_VTX_FMT,11,"RADEON_SE_TCL_OUTPUT_VTX_FMT" },
	{ RADEON_SE_TCL_MATERIAL_EMMISSIVE_RED,17,"RADEON_SE_TCL_MATERIAL_EMMISSIVE_RED" },
};

static void print_state( radeonContextPtr rmesa )
{
   RADEONSAREAPrivPtr sarea = rmesa->sarea;
   radeon_context_regs_t *ctx = &sarea->ContextState;
   radeon_texture_regs_t *tex = sarea->TexState;
   int dirty = sarea->dirty;

   if ( dirty & RADEON_UPLOAD_CONTEXT ) {
      fprintf(stderr, "RADEON_PP_MISC:\n");
      fprintf(stderr, "  0x%x\n", ctx->pp_misc );
      fprintf(stderr, "  0x%x\n", ctx->pp_fog_color );
      fprintf(stderr, "  0x%x\n", ctx->re_solid_color );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_blendcntl );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_depthoffset );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_depthpitch );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_zstencilcntl );
      fprintf(stderr, "RADEON_PP_CNTL:\n");
      fprintf(stderr, "  0x%x\n", ctx->pp_cntl );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_cntl );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_coloroffset );
      fprintf(stderr, "RADEON_RB3D_COLORPITCH:\n");
      fprintf(stderr, "  0x%x\n", ctx->rb3d_colorpitch );
   }

   if ( dirty & RADEON_UPLOAD_VERTFMT ) {
      fprintf(stderr, "RADEON_SE_COORD_FMT:\n");
      fprintf(stderr, "  0x%x\n", ctx->se_coord_fmt );
   }

   if ( dirty & RADEON_UPLOAD_LINE ) {
      fprintf(stderr, "RADEON_RE_LINE_PATTERN:\n");
      fprintf(stderr, "  0x%x\n", ctx->re_line_pattern );
      fprintf(stderr, "  0x%x\n", ctx->re_line_state );
      fprintf(stderr, "RADEON_SE_LINE_WIDTH:\n");
      fprintf(stderr, "  0x%x\n", ctx->se_line_width );
   }

   if ( dirty & RADEON_UPLOAD_BUMPMAP ) {
      fprintf(stderr, "RADEON_PP_LUM_MATRIX:\n");
      fprintf(stderr, "  0x%x\n", ctx->pp_lum_matrix );
      fprintf(stderr, "RADEON_PP_ROT_MATRIX_0:\n");
      fprintf(stderr, "  0x%x\n", ctx->pp_rot_matrix_0 );
      fprintf(stderr, "  0x%x\n", ctx->pp_rot_matrix_1 );
   }

   if ( dirty & RADEON_UPLOAD_MASKS ) {
      fprintf(stderr, "RADEON_RB3D_STENCILREFMASK:\n");
      fprintf(stderr, "  0x%x\n", ctx->rb3d_stencilrefmask );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_ropcntl );
      fprintf(stderr, "  0x%x\n", ctx->rb3d_planemask );
   }

   if ( dirty & RADEON_UPLOAD_VIEWPORT ) {
      fprintf(stderr, "RADEON_SE_VPORT_XSCALE:\n");
      fprintf(stderr, "  0x%x\n", ctx->se_vport_xscale );
      fprintf(stderr, "  0x%x\n", ctx->se_vport_xoffset );
      fprintf(stderr, "  0x%x\n", ctx->se_vport_yscale );
      fprintf(stderr, "  0x%x\n", ctx->se_vport_yoffset );
      fprintf(stderr, "  0x%x\n", ctx->se_vport_zscale );
      fprintf(stderr, "  0x%x\n", ctx->se_vport_zoffset );
   }

   if ( dirty & RADEON_UPLOAD_SETUP ) {
      fprintf(stderr, "RADEON_SE_CNTL:\n");
      fprintf(stderr, "  0x%x\n", ctx->se_cntl );
      fprintf(stderr, "RADEON_SE_CNTL_STATUS:\n");
      fprintf(stderr, "  0x%x\n", ctx->se_cntl_status );
   }

   if ( dirty & RADEON_UPLOAD_MISC ) {
      fprintf(stderr, "RADEON_RE_MISC:\n");
      fprintf(stderr, "  0x%x\n", ctx->re_misc );
   }

   if ( dirty & RADEON_UPLOAD_TEX0 ) {
      fprintf(stderr, "RADEON_PP_TXFILTER_0:\n");
      fprintf(stderr, "  0x%x\n", tex[0].pp_txfilter );
      fprintf(stderr, "  0x%x\n", tex[0].pp_txformat );
      fprintf(stderr, "  0x%x\n", tex[0].pp_txoffset );
      fprintf(stderr, "  0x%x\n", tex[0].pp_txcblend );
      fprintf(stderr, "  0x%x\n", tex[0].pp_txablend );
      fprintf(stderr, "  0x%x\n", tex[0].pp_tfactor );
      fprintf(stderr, "RADEON_PP_BORDER_COLOR_0:\n");
      fprintf(stderr, "  0x%x\n", tex[0].pp_border_color );
   }

   if ( dirty & RADEON_UPLOAD_TEX1 ) {
      fprintf(stderr, "RADEON_PP_TXFILTER_1:\n");
      fprintf(stderr, "  0x%x\n", tex[1].pp_txfilter );
      fprintf(stderr, "  0x%x\n", tex[1].pp_txformat );
      fprintf(stderr, "  0x%x\n", tex[1].pp_txoffset );
      fprintf(stderr, "  0x%x\n", tex[1].pp_txcblend );
      fprintf(stderr, "  0x%x\n", tex[1].pp_txablend );
      fprintf(stderr, "  0x%x\n", tex[1].pp_tfactor );
      fprintf(stderr, "RADEON_PP_BORDER_COLOR_1:\n");
      fprintf(stderr, "  0x%x\n", tex[1].pp_border_color );
   }
}

static void radeon_emit_packet( radeonContextPtr rmesa, 
				drmRadeonCmdHeader *header,
				radeon_cmd_buffer_t *cmdbuf )
{
   RADEONSAREAPrivPtr sarea = rmesa->sarea;
   radeon_context_regs_t *ctx = &sarea->ContextState;
   radeon_texture_regs_t *tex0 = &sarea->TexState[0];
   radeon_texture_regs_t *tex1 = &sarea->TexState[1];
   int *buf = (int *)cmdbuf->buf;
   int sz;

   if (RADEON_DEBUG & DEBUG_STATE)
      fprintf(stderr, "%s %d: %s\n", __FUNCTION__, header->packet.packet_id,
	      packet[(int)header->packet.packet_id].name);

   switch (header->packet.packet_id) {
   case RADEON_EMIT_PP_MISC:
      ctx->pp_misc = *buf++; 
      ctx->pp_fog_color = *buf++;
      ctx->re_solid_color = *buf++;
      ctx->rb3d_blendcntl = *buf++;
      ctx->rb3d_depthoffset = *buf++;
      ctx->rb3d_depthpitch = *buf++;
      ctx->rb3d_zstencilcntl = *buf++;
      sarea->dirty |= RADEON_UPLOAD_CONTEXT;
      sz = 7;
      break;
   case RADEON_EMIT_PP_CNTL:
      ctx->pp_cntl = *buf++;
      ctx->rb3d_cntl = *buf++;
      ctx->rb3d_coloroffset = *buf++;
      sarea->dirty |= RADEON_UPLOAD_CONTEXT;
      sz = 3;
      break;
   case RADEON_EMIT_RB3D_COLORPITCH:
      ctx->rb3d_colorpitch = *buf++;
      sarea->dirty |= RADEON_UPLOAD_CONTEXT;
      sz = 1;
      break;
   case RADEON_EMIT_RE_LINE_PATTERN:
      ctx->re_line_pattern = *buf++;
      ctx->re_line_state = *buf++;
      sarea->dirty |= RADEON_UPLOAD_LINE;
      sz = 2;
      break;
   case RADEON_EMIT_SE_LINE_WIDTH:
      ctx->se_line_width = *buf++;
      sarea->dirty |= RADEON_UPLOAD_LINE;
      sz = 1;
      break;
   case RADEON_EMIT_PP_LUM_MATRIX:
      ctx->pp_lum_matrix = *buf++;
      sarea->dirty |= RADEON_UPLOAD_BUMPMAP;
      sz = 1;
      break;
   case RADEON_EMIT_PP_ROT_MATRIX_0:
      ctx->pp_rot_matrix_0 = *buf++;
      ctx->pp_rot_matrix_1 = *buf++;
      sarea->dirty |= RADEON_UPLOAD_BUMPMAP;
      sz = 2;
      break;
   case RADEON_EMIT_RB3D_STENCILREFMASK:
      ctx->rb3d_stencilrefmask = *buf++;
      ctx->rb3d_ropcntl = *buf++;
      ctx->rb3d_planemask = *buf++;
      sarea->dirty |= RADEON_UPLOAD_MASKS;
      sz = 3;
      break;
   case RADEON_EMIT_SE_VPORT_XSCALE:
      ctx->se_vport_xscale = *buf++;
      ctx->se_vport_xoffset = *buf++;
      ctx->se_vport_yscale = *buf++;
      ctx->se_vport_yoffset = *buf++;
      ctx->se_vport_zscale = *buf++;
      ctx->se_vport_zoffset = *buf++;
      sarea->dirty |= RADEON_UPLOAD_VIEWPORT;
      sz = 6;
      break;
   case RADEON_EMIT_SE_CNTL:
      ctx->se_cntl = *buf++;
      ctx->se_coord_fmt = *buf++;
      sarea->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_VERTFMT;
      sz = 2;
      break;
   case RADEON_EMIT_SE_CNTL_STATUS:
      ctx->se_cntl_status = *buf++;
      sarea->dirty |= RADEON_UPLOAD_SETUP;
      sz = 1;
      break;
   case RADEON_EMIT_RE_MISC:
      ctx->re_misc = *buf++;
      sarea->dirty |= RADEON_UPLOAD_MISC;
      sz = 1;
      break;
   case RADEON_EMIT_PP_TXFILTER_0:
      tex0->pp_txfilter = *buf++;
      tex0->pp_txformat = *buf++;
      tex0->pp_txoffset = *buf++;
      tex0->pp_txcblend = *buf++;
      tex0->pp_txablend = *buf++;
      tex0->pp_tfactor = *buf++;
      sarea->dirty |= RADEON_UPLOAD_TEX0;
      sz = 6;
      break;
   case RADEON_EMIT_PP_BORDER_COLOR_0:
      tex0->pp_border_color = *buf++;
      sarea->dirty |= RADEON_UPLOAD_TEX0;
      sz = 1;
      break;
   case RADEON_EMIT_PP_TXFILTER_1:
      tex1->pp_txfilter = *buf++;
      tex1->pp_txformat = *buf++;
      tex1->pp_txoffset = *buf++;
      tex1->pp_txcblend = *buf++;
      tex1->pp_txablend = *buf++;
      tex1->pp_tfactor = *buf++;
      sarea->dirty |= RADEON_UPLOAD_TEX1;
      sz = 6;
      break;
   case RADEON_EMIT_PP_BORDER_COLOR_1:
      tex1->pp_border_color = *buf++;
      sarea->dirty |= RADEON_UPLOAD_TEX1;
      sz = 1;
      break;

   case RADEON_EMIT_PP_TXFILTER_2:
   case RADEON_EMIT_PP_BORDER_COLOR_2:
   case RADEON_EMIT_SE_ZBIAS_FACTOR:
   case RADEON_EMIT_SE_TCL_OUTPUT_VTX_FMT:
   case RADEON_EMIT_SE_TCL_MATERIAL_EMMISSIVE_RED:
   default:
      /* These states aren't understood by radeon drm 1.1 */
      fprintf(stderr, "Tried to emit unsupported state\n");
      sz = 0;
   }

   cmdbuf->buf += sz * sizeof(int);
   cmdbuf->bufsz -= sz * sizeof(int);

   assert ((char *)buf == cmdbuf->buf);
}


/* No 'start' for 1.1 vertices ioctl: only one vertex prim/buffer!  
 */
static void emit_prim_noboxes( radeonContextPtr rmesa,
			       drmRadeonCmdHeader *header,
			       drmRadeonTclPrim *prim )
{
   int fd = rmesa->dri.fd;

   if (RADEON_DEBUG & DEBUG_IOCTL) {
      fprintf(stderr, "%s: %d boxes\n", __FUNCTION__, rmesa->sarea->nbox);
      if (RADEON_DEBUG & DEBUG_VERBOSE)
	 print_state( rmesa );
   }

   rmesa->sarea->vc_format = prim->vc_format;

/*     rmesa->sarea->dirty &= ~(RADEON_UPLOAD_TEX1|RADEON_UPLOAD_TEX0); */


   if ( prim->prim & RADEON_CP_VC_CNTL_PRIM_WALK_IND ) {
      if (RADEON_DEBUG & DEBUG_IOCTL) 
	 fprintf(stderr, 
		 "drmRadeonFlushIndices( fd %d, prim %x, "
		 "buf %d, st %x, fn %x, d %d )\n",
		 fd, 
		 prim->prim & ~RADEON_CP_VC_CNTL_PRIM_WALK_IND, 
		 header->dma.buf_idx, 
		 prim->start, 
		 prim->finish, 0 );
      
      drmRadeonFlushIndices(fd, 
			    prim->prim & ~RADEON_CP_VC_CNTL_PRIM_WALK_IND, 
			    header->dma.buf_idx, 
			    prim->start + 20, 
			    prim->finish, 0 );
   } else {
      assert( prim->start == 0 );

      if (RADEON_DEBUG & DEBUG_IOCTL) 
	 fprintf(stderr, 
		 "drmRadeonFlushVertexBuffer( fd %d, prim %x, "
		 "buf %d, verts %d, disc %d )\n",
		 fd, 
		 prim->prim, 
		 header->dma.buf_idx, 
		 prim->numverts, 
		 0 );

      drmRadeonFlushVertexBuffer(fd, 
				 prim->prim, 
				 header->dma.buf_idx, 
				 prim->numverts, 
				 0 );
   }
}


static void radeon_emit_primitive( radeonContextPtr rmesa,
				   drmRadeonCmdHeader *header,
				   radeon_cmd_buffer_t *cmdbuf )
{
   drmRadeonTclPrim *prim = (drmRadeonTclPrim *)cmdbuf->buf;

   if (RADEON_DEBUG & DEBUG_IOCTL)
      fprintf(stderr, "%s\n", __FUNCTION__);

   if (cmdbuf->nbox) {
      int i;
      for ( i = 0 ; i < cmdbuf->nbox ; ) {
	 int nr = MIN2( i + RADEON_NR_SAREA_CLIPRECTS, cmdbuf->nbox );
	 XF86DRIClipRectPtr b = rmesa->sarea->boxes;
	 
	 rmesa->sarea->nbox = nr - i;
	 for ( ; i < nr ; i++, b++) {
	    *b = cmdbuf->boxes[i];
	 }
		    

	 rmesa->sarea->dirty |= RADEON_UPLOAD_CLIPRECTS;
	 emit_prim_noboxes( rmesa, header, prim );
      }

      if (cmdbuf->nbox == 1)
	 cmdbuf->nbox = 0;
   } 
   else {
      emit_prim_noboxes( rmesa, header, prim );
   }

   cmdbuf->buf += sizeof(*prim);
   cmdbuf->bufsz -= sizeof(*prim);

}



static void radeon_discard_buffer( radeonContextPtr rmesa, GLuint idx )
{
   if (RADEON_DEBUG & DEBUG_IOCTL)
      fprintf(stderr, "%s %d\n", __FUNCTION__, idx);

   rmesa->sarea->dirty = 0;
   drmRadeonFlushVertexBuffer( rmesa->dri.fd, RADEON_TRIANGLES, idx, 0, 1 );
}



void radeonFlushCmdBuf_compat( radeonContextPtr rmesa )
{
   drmRadeonCmdHeader *header;
   radeon_cmd_buffer_t cmdbuf;

   if (RADEON_DEBUG & DEBUG_IOCTL)
      fprintf(stderr, "%s\n", __FUNCTION__);

   LOCK_HARDWARE( rmesa );

   cmdbuf.bufsz = rmesa->store.cmd_used;
   cmdbuf.buf = rmesa->store.cmd_buf;
   
   if (rmesa->state.scissor.enabled) {
      cmdbuf.nbox = rmesa->state.scissor.numClipRects;
      cmdbuf.boxes = rmesa->state.scissor.pClipRects;
   }
   else {
      cmdbuf.nbox = rmesa->numClipRects;
      cmdbuf.boxes = rmesa->pClipRects;
   }

   while ( cmdbuf.bufsz >= sizeof(header) ) {
		
      header = (drmRadeonCmdHeader *)cmdbuf.buf;
      cmdbuf.buf += sizeof(*header);
      cmdbuf.bufsz -= sizeof(*header);

      switch (header->header.cmd_type) {
      case RADEON_CMD_PACKET: 
	 radeon_emit_packet( rmesa, header, &cmdbuf );
	 break;

      case RADEON_CMD_PRIMITIVE:
	 radeon_emit_primitive( rmesa, header, &cmdbuf );
	 break;
			
      case RADEON_CMD_DMA_DISCARD:
	 radeon_discard_buffer( rmesa, header->dma.buf_idx );
	 break;

      case RADEON_CMD_SCALARS:
      case RADEON_CMD_VECTORS:
      default:
	 fprintf(stderr, "error: bad cmd_type %d at %p\n", 
		 header->header.cmd_type,
		 cmdbuf.buf - sizeof(header));
	 UNLOCK_HARDWARE( rmesa );
	 return;
      }
   }

   UNLOCK_HARDWARE( rmesa );
}

