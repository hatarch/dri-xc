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
#include "r128_state.h"
#include "r128_reg.h"

#if 1
/* FIXME: FOR TESTING A SIMPLE DRAWING FUNCTION */
static void pfunc(GLcontext *ctx, GLuint first, GLuint last) {}
static void lfunc(GLcontext *ctx, GLuint v1, GLuint v2, GLuint pv) {}
static void tfunc(GLcontext *ctx, GLuint v1, GLuint v2, GLuint v3, GLuint pv)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
    static int x, y;
    
    x = ctx->VB->Win.data[v1][0];
    y = ctx->VB->Win.data[v1][1];

    LOCK_HARDWARE(r128ctx);

#if 0
    /* This is handled in r128UpdateState (below) */
    R128WaitForIdle(r128ctx->r128Screen);
    OUTREG(R128_PM4_BUFFER_CNTL, R128_PM4_192_DWORD_CCE_PIO);
    (void)INREG(R128_PM4_BUFFER_ADDR);
    OUTREG(R128_PM4_MICRO_CNTL, R128_PM4_MICRO_FREERUN);
#endif

    OUTREG(R128_PM4_FIFO_DATA_EVEN, R128_CCE_PACKET3_CNTL_PAINT | (3 << 16));
    OUTREG(R128_PM4_FIFO_DATA_ODD,  (R128_GMC_BRUSH_SOLID_COLOR
				     | R128_GMC_SRC_DATATYPE_COLOR
				     | (6 << 8) /* GMC_DST_DATATYPE(6=32bpp) */
				     | R128_ROP3_P));
    OUTREG(R128_PM4_FIFO_DATA_EVEN, (random() / (double)RAND_MAX) * 16777216);
    OUTREG(R128_PM4_FIFO_DATA_ODD,  x | (y<<16));
    OUTREG(R128_PM4_FIFO_DATA_EVEN, (x+10)|((y+10)<<16));
    OUTREG(R128_PM4_FIFO_DATA_ODD,  R128_CCE_PACKET2);

#if 0
    /* This is handled in the X server (R128SwapContextPrivate) */
    R128CCEWaitForIdle(r128ctx->r128Screen);
    OUTREGP(R128_PM4_BUFFER_DL_WPTR,
	    R128_PM4_BUFFER_DL_DONE, ~R128_PM4_BUFFER_DL_DONE);
    OUTREG(R128_PM4_MICRO_CNTL, 0);
    OUTREG(R128_PM4_BUFFER_CNTL, R128_PM4_NONPM4);
#endif

    UNLOCK_HARDWARE(r128ctx);
}
static void qfunc(GLcontext *ctx, GLuint v1, GLuint v2, GLuint v3, GLuint v4, GLuint pv)
{
    tfunc(ctx, v1, v2, v4, pv);
    tfunc(ctx, v2, v3, v4, pv);
}

static void r128DDUpdateState(GLcontext *ctx)
{
    ctx->Driver.PointsFunc   = pfunc;
    ctx->Driver.LineFunc     = lfunc;
    ctx->Driver.TriangleFunc = tfunc;
    ctx->Driver.QuadFunc     = qfunc;
}
#else
static void r128DDUpdateState(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    ctx->Driver.PointsFunc   = r128ctx->PointsFunc;
    ctx->Driver.LineFunc     = r128ctx->LineFunc;
    ctx->Driver.TriangleFunc = r128ctx->TriangleFunc;
    ctx->Driver.QuadFunc     = r128ctx->QuadFunc;
    ctx->Driver.RectFunc     = NULL;
}
#endif

static void r128DDUpdateHWState(GLcontext *ctx)
{
}

static void r128DDClearColor(GLcontext *ctx, 
                             GLubyte r, GLubyte g, GLubyte b, GLubyte a )
{
}

static void r128DDColor(GLcontext *ctx, 
			GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
}

static GLboolean r128DDSetBuffer(GLcontext *ctx, GLenum mode )
{
    if (mode == GL_FRONT_LEFT) {
	return GL_TRUE;
    } else if (mode == GL_BACK_LEFT) {
	return GL_TRUE;
    } else {
	return GL_FALSE;
    }
}

static GLboolean r128DDColorMask(GLcontext *ctx, 
				 GLboolean r, GLboolean g,
				 GLboolean b, GLboolean a)
{
   return GL_TRUE;
}

static GLint r128DDGetParameteri(const GLcontext *ctx, GLint param)
{
    return 0;
}

static void r128DDAlphaFunc(GLcontext *ctx, GLenum func, GLclampf ref)
{
}

static void r128DDBlendEquation(GLcontext *ctx, GLenum mode)
{
}

static void r128DDBlendFunc(GLcontext *ctx, GLenum sfactor, GLenum dfactor)
{
}

static void r128DDBlendFuncSeparate(GLcontext *ctx, GLenum sfactorRGB,
				    GLenum dfactorRGB, GLenum sfactorA,
				    GLenum dfactorA)
{
}

static void r128DDDepthFunc(GLcontext *ctx, GLenum func)
{
}

static void r128DDDepthMask(GLcontext *ctx, GLboolean flag)
{
}

static void r128DDEnable(GLcontext *ctx, GLenum cap, GLboolean state)
{
    switch (cap) {
    default:
	break;
    }
}

static void r128DDLightModelfv(GLcontext *ctx, GLenum pname, 
                              const GLfloat *param)
{
}

static void r128DDScissor(GLcontext *ctx,
			  GLint x, GLint y, GLsizei w, GLsizei h)
{
}

void r128DDInitStateFuncs(GLcontext *ctx)
{
    ctx->Driver.UpdateState            = r128DDUpdateState;

    ctx->Driver.ClearIndex             = NULL;
    ctx->Driver.ClearColor             = r128DDClearColor;
    ctx->Driver.Index                  = NULL;
    ctx->Driver.Color                  = r128DDColor;
    ctx->Driver.SetBuffer              = r128DDSetBuffer;

    ctx->Driver.IndexMask              = NULL;
    ctx->Driver.ColorMask              = r128DDColorMask;
    ctx->Driver.LogicOp                = NULL;
    ctx->Driver.Dither                 = NULL;

    ctx->Driver.NearFar                = NULL;
    ctx->Driver.GetParameteri          = r128DDGetParameteri;

    ctx->Driver.RenderStart            = r128DDUpdateHWState;
    ctx->Driver.RenderFinish           = NULL;
    ctx->Driver.RasterSetup            = NULL;

    ctx->Driver.RenderVBClippedTab     = NULL;
    ctx->Driver.RenderVBCulledTab      = NULL;
    ctx->Driver.RenderVBRawTab         = NULL;

    ctx->Driver.ReducedPrimitiveChange = NULL;
    ctx->Driver.MultipassFunc          = NULL;

    ctx->Driver.AlphaFunc              = r128DDAlphaFunc;
    ctx->Driver.BlendEquation          = r128DDBlendEquation;
    ctx->Driver.BlendFunc              = r128DDBlendFunc;
    ctx->Driver.BlendFuncSeparate      = r128DDBlendFuncSeparate;
    ctx->Driver.CullFace               = NULL;
    ctx->Driver.FrontFace              = NULL;
    ctx->Driver.DepthFunc              = r128DDDepthFunc;
    ctx->Driver.DepthMask              = r128DDDepthMask;
    ctx->Driver.DepthRange             = NULL;
    ctx->Driver.Enable                 = r128DDEnable;
    ctx->Driver.Fogfv                  = NULL;
    ctx->Driver.Hint                   = NULL;
    ctx->Driver.Lightfv                = NULL;
    ctx->Driver.LightModelfv           = r128DDLightModelfv;
    ctx->Driver.LogicOpcode            = NULL;
    ctx->Driver.PolygonMode            = NULL;
    ctx->Driver.Scissor                = r128DDScissor;
    ctx->Driver.ShadeModel             = NULL;
    ctx->Driver.StencilFunc            = NULL;
    ctx->Driver.StencilMask            = NULL;
    ctx->Driver.StencilOp              = NULL;
    ctx->Driver.Viewport               = NULL;
}

void r128DDInitState(r128ContextPtr r128ctx)
{
#if 0
    int dst_bpp, pitch;

    pitch = r128ctx->r128Screen->fbStride * r128ctx->r128Screen->bpp/8;

    switch (r128ctx->r128Screen->bpp) {
    case 8:
	dst_bpp = DST_8BPP;
	break;
    case 16:
	if (r128ctx->r128Screen->depth == 15) dst_bpp = DST_15BPP;
	else                                  dst_bpp = DST_16BPP;
	break;
    case 24:
	dst_bpp = DST_24BPP;
	break;
    case 32:
	dst_bpp = DST_32BPP;
	break;
    }

    r128ctx->regs.scale_3d_cntl = 
	SCALE_3D_CNTL_SCALE_DITHER_ERR_DIFF |
	SCALE_3D_CNTL_TEX_CACHE_SIZE_FULL |
	SCALE_3D_CNTL_DITHER_INIT_RESET |
	SCALE_3D_CNTL_ROUND_EN_OFF |
	SCALE_3D_CNTL_TEX_CACHE_DIS_OFF |
	SCALE_3D_CNTL_SCALE_3D_FN_TMAP_SHADE |
	SCALE_3D_CNTL_SCALE_PIX_REP_BLEND |
	SCALE_3D_CNTL_TEX_CACHE_SPLIT_OFF |
	SCALE_3D_CNTL_APPLE_YUV_MODE_OFF |
	SCALE_3D_CNTL_TEX_CACHE_PAL_MODE_OFF |
	SCALE_3D_CNTL_ALPHA_COMB_FNC_ADD_CLAMP |
	SCALE_3D_CNTL_FOG_TABLE_EN_ON |
	SCALE_3D_CNTL_SIGNED_DST_CLAMP_OFF |
	SCALE_3D_CNTL_ALPHA_BLEND_SRC_ONE |
	SCALE_3D_CNTL_ALPHA_BLEND_DST_ZERO |
	SCALE_3D_CNTL_ALPHA_TEST_OP_ALWAYS |
	SCALE_3D_CNTL_COMPOSITE_SHADOW_CMP_EQUAL |
	SCALE_3D_CNTL_COMPOSITE_SHADOW_EN_OFF |
	SCALE_3D_CNTL_TEX_MAP_AEN_ON |
	SCALE_3D_CNTL_TEX_CACHE_LINE_SIZE_8QW;

    r128->regs.dst_pitch_offset_c = pitch << 21;

    r128->regs.dp_gui_master_cntl = 
	GMC_SRC_PITCH_OFFSET_DEFAULT |
	GMC_DST_PITCH_OFFSET_LEAVE |
	GMC_SRC_CLIP_DEFAULT |
	GMC_DST_CLIP_DEFAULT |
	GMC_BRUSH_SOLIDCOLOR |
	(dst_bpp << 8) |
	GMC_SRC_DSTCOLOR |
	GMC_BYTE_ORDER_MSB_TO_LSB |
	GMC_DP_CONVERSION_TEMP_6500 |
	ROP3_SRCCOPY |
	GMC_DP_SRC_RECT |
	GMC_3D_FCN_EN_SET |
	GMC_DST_CLR_CMP_FCN_CLEAR |
	GMC_AUX_CLIP_CLEAR |
	GMC_WRITE_MASK_SET;

    r128->regs.sc_top_left_c     = 0x00000000;
    r128->regs.sc_bottom_right_c = 0x1FFF1FFF;
    r128->regs.z_offset_c        = 0x00000000;
    r128->regs.z_pitch_c         = pitch;

    r128->regs.z_sten_cntl_c = 
	Z_STEN_CNTL_Z_PIX_WIDTH_16 |
	Z_STEN_CNTL_Z_TEST_LESSEQUAL |
	Z_STEN_CNTL_STENCIL_TEST_ALWAYS |
	Z_STEN_CNTL_STENCIL_S_FAIL_OP_KEEP |
	Z_STEN_CNTL_STENCIL_ZPASS_OP_KEEP |
	Z_STEN_CNTL_STENCIL_ZFAIL_OP_KEEP;

    r128->regs.tex_cntl_c = 
	TEX_CNTL_Z_EN_OFF |
	TEX_CNTL_Z_MASK_EN |
	TEX_CNTL_STENCIL_EN_OFF |
	TEX_CNTL_TEX_EN_SHADE |
	TEX_CNTL_SECONDARY_TEX_EN_OFF |
	TEX_CNTL_FOG_EN_OFF |
	TEX_CNTL_DITHRE_EN_OFF |
	TEX_CNTL_ALPHA_EN_OFF |
	TEX_CNTL_ALPHA_TEST_EN_OFF |
	TEX_CNTL_SPEC_LIGHT_EN_OFF |
	TEX_CNTL_TEX_CHROMA_KEY_EN_OFF |
	TEX_CNTL_AMASK_EN_OFF |
	TEX_CNTL_LIGHT_FN_DIS |
	TEX_CNTL_ALPHA_LIGHT_FN_DIS |
	TEX_CNTL_TEX_CACHE_FLUSH_OFF |
	(0xfL << 24);

    r128->regs.misc_3d_state_cntl_reg = 
	MISC_3D_STATE_SCALE_3D_FN_TMAP_SHADE |
	MISC_3D_STATE_SCALE_PIX_REP_REPLICATE |
	MISC_3D_STATE_ALPHA_COMB_FNC_ADD_CLAMP |
	MISC_3D_STATE_FOG_TABLE_EN_TABLE_FOG |
	MISC_3D_STATE_ALPHA_BLEND_SRC_ONE |
	MISC_3D_STATE_ALPHA_BLEND_DST_ZERO |
	MISC_3D_STATE_ALPHA_TEST_OP_ALWAYS;

    r128->regs.texture_clr_cmp_clr_c = 0x00000000;
    r128->regs.texture_clr_cmp_msk_c = 0xffffffff;
    r128->regs.fog_color_c           = 0x00808080;

    r128->regs.prim_tex_cntl_c =
	PRIM_TEX_CNTL_PRIM_MIN_BLEND_FN_NEAREST |
	PRIM_TEX_CNTL_PRIM_MAG_BLEND_FN_NEAREST |
	PRIM_TEX_CNTL_MIP_MAP_DIS_ON |
	PRIM_TEX_CNTL_PRIM_TEX_CLAMP_MODE_S_WRAP |
	PRIM_TEX_CNTL_PRIM_TEX_WRAP_S_OFF |
	PRIM_TEX_CNTL_PRIM_TEX_CLAMP_MODE_T_WRAP |
	PRIM_TEX_CNTL_PRIM_TEX_WRAP_T_OFF |
	PRIM_TEX_CNTL_PRIM_TEX_PERSPECTIVE_DIS_OFF;

    r128->regs.prim_texture_combine_cntl_c =
	TEX_COMBINE_CNTL_COMB_FNC_MODULATE |
	TEX_COMBINE_CNTL_COLOR_FACTOR_TEX |
	TEX_COMBINE_CNTL_INPUT_FACTOR_INT_COLOR |
	TEX_COMBINE_CNTL_COMB_FNC_ALPHA_COPY |
	TEX_COMBINE_CNTL_ALPHA_FACTOR_TEX_ALPHA |
	TEX_COMBINE_CNTL_INP_FACTOR_ALPHA_INT_ALPHA;

    r128->regs.tex_size_pitch_c     = 0x00000000;
    r128->regs.prim_tex_0_offset_c  = 0x00000000;
    r128->regs.prim_tex_1_offset_c  = 0x00000000;
    r128->regs.prim_tex_2_offset_c  = 0x00000000;
    r128->regs.prim_tex_3_offset_c  = 0x00000000;
    r128->regs.prim_tex_4_offset_c  = 0x00000000;
    r128->regs.prim_tex_5_offset_c  = 0x00000000;
    r128->regs.prim_tex_6_offset_c  = 0x00000000;
    r128->regs.prim_tex_7_offset_c  = 0x00000000;
    r128->regs.prim_tex_8_offset_c  = 0x00000000;
    r128->regs.prim_tex_9_offset_c  = 0x00000000;
    r128->regs.prim_tex_10_offset_c = 0x00000000;

    r128->regs.sec_tex_cntl_c =
	SEC_TEX_CNTL_SEC_SRC_SEL_ST_0;

    r128->regs.sec_tex_combine_cntl_c =
	TEX_COMBINE_CNTL_COMB_FNC_DIS |
	TEX_COMBINE_CNTL_COLOR_FACTOR_TEX |
	TEX_COMBINE_CNTL_INPUT_FACTOR_PREV_COLOR |
	TEX_COMBINE_CNTL_COMB_FNC_ALPHA_DIS |
	TEX_COMBINE_CNTL_ALPHA_FACTOR_TEX_ALPHA |
	TEX_COMBINE_CNTL_INP_FACTOR_ALPHA_PREV_ALPHA;

    r128->regs.sec_tex_0_offset_c   = 0x00000000;
    r128->regs.sec_tex_1_offset_c   = 0x00000000;
    r128->regs.sec_tex_2_offset_c   = 0x00000000;
    r128->regs.sec_tex_3_offset_c   = 0x00000000;
    r128->regs.sec_tex_4_offset_c   = 0x00000000;
    r128->regs.sec_tex_5_offset_c   = 0x00000000;
    r128->regs.sec_tex_6_offset_c   = 0x00000000;
    r128->regs.sec_tex_7_offset_c   = 0x00000000;
    r128->regs.sec_tex_8_offset_c   = 0x00000000;
    r128->regs.sec_tex_9_offset_c   = 0x00000000;
    r128->regs.sec_tex_10_offset_c  = 0x00000000;

    r128->regs.constant_color_c            = 0x00ffffff;
    r128->regs.prim_texture_border_color_c = 0x00ffffff;
    r128->regs.sec_texture_border_color_c  = 0x00ffffff;
    r128->regs.sten_ref_mask_c             = 0xffff0000;
    r128->regs.plane_3d_mask_c             = 0xffffffff;

    r128->regs.setup_cntl =
	SETUP_CNTL_DONT_START_TRI_OFF |
	SETUP_CNTL_DONT_START_ANY_OFF |
	SETUP_CNTL_COLOR_FNC_GOURAUD |
	SETUP_CNTL_PRIM_TYPE_SELECT_TRI |
	SETUP_CNTL_TEXTURE_ST_FORMAT_MULT_W |
	SETUP_CNTL_STARTING_VERTEX_SELECT_1 |
	SETUP_CNTL_ENDING_VERTEX_SELECT_3 |
	SETUP_CNTL_SU_POLY_LINE_NOT_LAST |
	SETUP_CNTL_SUB_PIX_AMOUNT_4BITS;

    r128->regs.pm4_vc_fpu_setup =
	PM4_VC_FPU_SETUP_FRONT_DIR_CW |
	PM4_VC_FPU_SETUP_BACKFACE_CULLING_FN_CULL |
	PM4_VC_FPU_SETUP_FRONTFACE_CULLING_FN_REV_SOLID |
	PM4_VC_FPU_SETUP_PM4_COLOR_FCN_GOURAUD |
	PM4_VC_FPU_SETUP_PM4_SUB_PIX_AMOUNT_4BITS |
	PM4_VC_FPU_SETUP_FPU_MODE_3D |
	PM4_VC_FPU_SETUP_TRAP_DISABLE_ON |
	PM4_VC_FPU_SETUP_EDGE_ANTIALIAS_OFF |
	PM4_VC_FPU_SETUP_SUPERSAMPLE_OFF |
	PM4_VC_FPU_SETUP_XFACTOR_2 |
	PM4_VC_FPU_SETUP_YFACTOR_2 |
	PM4_VC_FPU_SETUP_FLAT_SHADE_VERTEX_D3D |
	PM4_VC_FPU_SETUP_FPU_ROUND_EN_OFF |
	PM4_VC_FPU_SETUP_VC_WM_SEL_8DW;

    r128->regs.fog_3d_table_start   = 0x00000000;
    r128->regs.fog_3d_table_end     = 0xffffffff;
    r128->regs.fog_3d_table_density = 0x00000000;
#endif
}

void r128UpdateState(r128ContextPtr r128ctx)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;

    if (r128ctx->dirty & R128_REQUIRE_QUIESCENCE) {
	R128WaitForIdle(r128ctx->r128Screen); /* FIXME */
    }

    if (r128ctx->dirty & R128_START_CCE) {
	OUTREG(R128_PM4_BUFFER_CNTL, R128_PM4_192_DWORD_CCE_PIO);
	(void)INREG(R128_PM4_BUFFER_ADDR);
	OUTREG(R128_PM4_MICRO_CNTL, R128_PM4_MICRO_FREERUN);
    }

    if (r128ctx->dirty & R128_UPDATE_CONTEXT) {
    }

    if (r128ctx->dirty & R128_UPDATE_CLIPRECTS) {
    }

    r128ctx->dirty = R128_CLEAN;
}
