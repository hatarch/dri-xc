/* $XFree86$ */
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
#include "r128_mesa.h"
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_reg.h"
#include "r128_cce.h"
#include "r128_clear.h"

void r128ClearDepthBuffer(r128ContextPtr r128ctx, GLboolean all,
			  GLint x, GLint y, GLint width, GLint height)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
    int            dst_bpp;
    CARD32         write_mask;

    if (!(r128ctx->regs.tex_cntl_c & R128_Z_WRITE_ENABLE)) return;

    switch (r128ctx->regs.z_sten_cntl_c & R128_Z_PIX_WIDTH_MASK) {
    case R128_Z_PIX_WIDTH_16:
	dst_bpp = R128_GMC_DST_16BPP;
	write_mask = 0x0000ffff;
	break;
    case R128_Z_PIX_WIDTH_24:
	dst_bpp = R128_GMC_DST_24BPP;
	write_mask = 0x00ffffff;
	break;
    case R128_Z_PIX_WIDTH_32:
	dst_bpp = R128_GMC_DST_32BPP;
	write_mask = 0xffffffff;
	break;
    default: return;
    }

    /* FIXME: save DP_WRITE_MASK or add to context???? */
    /* FIXME: use x, y, width, height */

    R128CCE_BEGIN(11);

    /* Set the write mask so that we _only_ clear the Z buffer */
    R128CCE0(R128_CCE_PACKET0, R128_DP_WRITE_MASK, 0);
    R128CCE(write_mask);

    /* Temporarily disable Z and stencil buffer and texture mapping modes */
    R128CCE0(R128_CCE_PACKET0, R128_TEX_CNTL_C, 0);
    R128CCE(r128ctx->regs.tex_cntl_c & ~(R128_Z_ENABLE |
					 R128_STENCIL_ENABLE |
					 R128_TEXMAP_ENABLE));

    R128CCE3(R128_CCE_PACKET3_CNTL_PAINT_MULTI, 3);
#if 0
	    /* FIXME: do we want to set R128_GMC_DST_PITCH_OFFSET_CNTL?
	       This requires us to include the offset and pitch
	       registers below, but this could be very useful since it
	       means we don't have to add the depthX and depthY values
	       to the drawable's x and y values. */
    R128CCE(R128_GMC_DST_PITCH_OFFSET_CNTL
	    | R128_GMC_BRUSH_SOLID_COLOR
	    | dst_bpp
	    | R128_GMC_SRC_DATATYPE_COLOR
	    | R128_ROP3_P
	    | R128_GMC_3D_FCN_EN            /* FIXME?? */
	    | R128_GMC_CLR_CMP_CNTL_DIS     /* FIXME?? */
	    | R128_AUX_CLIP_DIS             /* FIXME?? */
	    | R128_GMC_WR_MSK_DIS);         /* FIXME?? */
#else
    R128CCE(R128_GMC_BRUSH_SOLID_COLOR
	    | dst_bpp
	    | R128_GMC_SRC_DATATYPE_COLOR
	    | R128_ROP3_P
	    | R128_GMC_3D_FCN_EN            /* FIXME?? */
	    | R128_GMC_CLR_CMP_CNTL_DIS     /* FIXME?? */
	    | R128_AUX_CLIP_DIS             /* FIXME?? */
	    | R128_GMC_WR_MSK_DIS);         /* FIXME?? */
#endif
    R128CCE(r128ctx->ClearDepth);
    R128CCE(((r128ctx->driDrawable->x + r128ctx->r128Screen->depthX)<< 16)
	    | (r128ctx->driDrawable->y + r128ctx->r128Screen->depthY));
    R128CCE((r128ctx->driDrawable->w << 16) | r128ctx->driDrawable->h);

#if 0
    /* FIXME: if we include this, change CCE_BEGIN() above */

    /* Set the write mask so that we _only_ clear the Z buffer */
    /* FIXME: should this be in the context? */
    R128CCE0(R128_CCE_PACKET0, R128_DP_WRITE_MASK, 0);
    R128CCE(0xffffffff);

    /* Restore Z and stencil buffer and texture mapping modes */
    R128CCE0(R128_CCE_PACKET0, R128_TEX_CNTL_C, 0);
    R128CCE(r128ctx->regs.tex_cntl_c);
#else
    /* FIXME: this should not be needed! */
    /* NOTE: The restore of TEX_CNTL_C and R128_DP_WRITE_MASK is handled by
    vvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvv             */
    r128ctx->dirty = R128_UPDATE_CONTEXT;
    /* r128UpdateState(r128ctx); */
#endif

    R128CCE_END();
}

void r128ClearColorBuffer(r128ContextPtr r128ctx, GLboolean all,
			  GLint x, GLint y, GLint width, GLint height)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
    int            dst_bpp, xoff, yoff;

    switch (r128ctx->r128Screen->bpp) {
    case 8:
	dst_bpp = R128_GMC_DST_8BPP_CI;
	break;
    case 16:
	if (r128ctx->r128Screen->depth == 15) dst_bpp = R128_GMC_DST_15BPP;
	else                                  dst_bpp = R128_GMC_DST_16BPP;
	break;
    case 24:
	dst_bpp = R128_GMC_DST_24BPP;
	break;
    case 32:
    default:
	dst_bpp = R128_GMC_DST_32BPP;
	break;
    }

    switch (r128ctx->glCtx->Color.DriverDrawBuffer) {
    case GL_FRONT_LEFT:
	xoff = r128ctx->r128Screen->fbX;
	yoff = r128ctx->r128Screen->fbY;
	break;
    case GL_BACK_LEFT:
	xoff = r128ctx->r128Screen->backX;
	yoff = r128ctx->r128Screen->backY;
	break;
    default:
	return;
    }

    /* FIXME: use x, y, width, height */
    /* FIXME: use R128_GMC_DST_PITCH_OFFSET_CNTL to set to the back
       buffer when we should be draing to the back buffer? */

    R128CCE_BEGIN(7);

    /* Temporarily disable Z and stencil buffer and texture mapping modes */
    R128CCE0(R128_CCE_PACKET0, R128_TEX_CNTL_C, 0);
    R128CCE(r128ctx->regs.tex_cntl_c & ~(R128_Z_ENABLE |
					 R128_STENCIL_ENABLE |
					 R128_TEXMAP_ENABLE));

    R128CCE3(R128_CCE_PACKET3_CNTL_PAINT_MULTI, 3);
    R128CCE(R128_GMC_BRUSH_SOLID_COLOR
	    | dst_bpp
	    | R128_GMC_SRC_DATATYPE_COLOR
	    | R128_ROP3_P
	    | R128_GMC_3D_FCN_EN            /* FIXME?? */
	    | R128_GMC_CLR_CMP_CNTL_DIS     /* FIXME?? */
	    | R128_AUX_CLIP_DIS);           /* FIXME?? */
    R128CCE(r128ctx->ClearColor);
    /* FIXME: when not using the back buf, make sure clears go to front buf */
    R128CCE(((r128ctx->driDrawable->x + xoff)<< 16)
	    | (r128ctx->driDrawable->y + yoff));
    R128CCE((r128ctx->driDrawable->w << 16) | r128ctx->driDrawable->h);

#if 0
    /* FIXME: if we include this, change CCE_BEGIN() above */
    /* Restore Z and stencil buffer and texture mapping modes */
    R128CCE0(R128_CCE_PACKET0, R128_TEX_CNTL_C, 0);
    R128CCE(r128ctx->regs.tex_cntl_c);
#else
    /* FIXME: this should not be needed! */
    /* NOTE: The restore of TEX_CNTL_C is handled by
    vvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvvv             */
    r128ctx->dirty = R128_UPDATE_CONTEXT;
    /* r128UpdateState(r128ctx); */
#endif

    R128CCE_END();
}
