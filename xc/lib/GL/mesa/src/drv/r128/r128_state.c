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
#include "r128_cce.h"

#if 1
/* FIXME: FOR TESTING A SIMPLE DRAWING FUNCTION */
static void pfunc(GLcontext *ctx, GLuint first, GLuint last) {}
static void lfunc(GLcontext *ctx, GLuint v1, GLuint v2, GLuint pv) {}
static void tfunc(GLcontext *ctx, GLuint v1, GLuint v2, GLuint v3, GLuint pv)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
#if 1

    R128CCE_BEGIN(12);
    R128CCE(R128_CCE_PACKET3_3D_RNDR_GEN_PRIM | (10 << 16));
    R128CCE(0);
    R128CCE(0x00030034);
    R128CCE(ctx->VB->Win.data[v1][0]);
    R128CCE(ctx->VB->Win.data[v1][1]);
    R128CCE(ctx->VB->Win.data[v1][2]/65536.0);
    R128CCE(ctx->VB->Win.data[v2][0]);
    R128CCE(ctx->VB->Win.data[v2][1]);
    R128CCE(ctx->VB->Win.data[v2][2]/65536.0);
    R128CCE(ctx->VB->Win.data[v3][0]);
    R128CCE(ctx->VB->Win.data[v3][1]);
    R128CCE(ctx->VB->Win.data[v3][2]/65536.0);
    R128CCE_END();
#else
    int x, y;
    
    x = ctx->VB->Win.data[v1][0];
    y = ctx->VB->Win.data[v1][1];

    R128CCE_BEGIN(6);
    R128CCE(R128_CCE_PACKET3_CNTL_PAINT | (3 << 16));
    R128CCE((R128_GMC_BRUSH_SOLID_COLOR
	     | R128_GMC_SRC_DATATYPE_COLOR
	     | (6 << 8) /* GMC_DST_DATATYPE(6=32bpp) */
	     | R128_ROP3_P));
    R128CCE((random() / (double)RAND_MAX) * 16777216);
    R128CCE(x | (y<<16));
    R128CCE((x+10)|((y+10)<<16));
    R128CCE_END();
#endif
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
    int dst_bpp, pitch;

    pitch = r128ctx->r128Screen->fbStride * r128ctx->r128Screen->bpp/8;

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

    r128ctx->regs.scale_3d_cntl = 
	R128_SCALE_DITHER_ERR_DIFF |
	R128_TEX_CACHE_SIZE_FULL |
	R128_DITHER_INIT_RESET |
	R128_SCALE_3D_TEXMAP_SHADE |
	R128_SCALE_PIX_BLEND |
	R128_ALPHA_COMB_ADD_CLAMP |
	R128_FOG_TABLE |
	R128_ALPHA_BLEND_SRC_ONE |
	R128_ALPHA_BLEND_DST_ZERO |
	R128_ALPHA_TEST_ALWAYS |
	R128_COMPOSITE_SHADOW_CMP_EQUAL |
	R128_TEX_MAP_ALPHA_IN_TEXTURE |
	R128_TEX_CACHE_LINE_SIZE_8QW;

    r128ctx->regs.dst_pitch_offset_c = pitch << R128_PITCH_SHIFT;

    r128ctx->regs.dp_gui_master_cntl = 
	R128_GMC_DST_PITCH_OFFSET_CNTL |
	R128_GMC_BRUSH_SOLID_COLOR |
	(dst_bpp << R128_GMC_DST_DATATYPE_SHIFT) |
	R128_GMC_SRC_DATATYPE_COLOR |
	R128_GMC_BYTE_MSB_TO_LSB |
	R128_GMC_CONVERSION_TEMP_6500 |
	R128_ROP3_S |
	R128_DP_SRC_SOURCE_MEMORY |
	R128_GMC_3D_FCN_EN |
	R128_GMC_CLR_CMP_CNTL_DIS |
	R128_AUX_CLIP_DIS |
	R128_GMC_WR_MSK_DIS;

    r128ctx->regs.sc_top_left_c     = 0x00000000;
    r128ctx->regs.sc_bottom_right_c = 0x1FFF1FFF;
    r128ctx->regs.z_offset_c        = 0x00000000;
    r128ctx->regs.z_pitch_c         = pitch;

    r128ctx->regs.z_sten_cntl_c = 
	R128_Z_PIX_WIDTH_16 |
	R128_Z_TEST_LESSEQUAL |
	R128_STENCIL_TEST_ALWAYS |
	R128_STENCIL_S_FAIL_KEEP |
	R128_STENCIL_ZPASS_KEEP |
	R128_STENCIL_ZFAIL_KEEP;

    r128ctx->regs.tex_cntl_c = 
	R128_Z_WRITE_ENABLE |
	R128_SHADE_ENABLE |
	R128_ALPHA_IN_TEX_COMPLETE_A |
	R128_LIGHT_DIS |
	R128_ALPHA_LIGHT_DIS |
	(0x0f << R128_LOD_BIAS_SHIFT);

    r128ctx->regs.misc_3d_state_cntl_reg = 
	R128_SCALE_3D_TEXMAP_SHADE |
	R128_SCALE_PIX_REPLICATE |
	R128_ALPHA_COMB_ADD_CLAMP |
	R128_FOG_TABLE |
	R128_ALPHA_BLEND_SRC_ONE |
	R128_ALPHA_BLEND_DST_ZERO |
	R128_ALPHA_TEST_ALWAYS;

    r128ctx->regs.texture_clr_cmp_clr_c = 0x00000000;
    r128ctx->regs.texture_clr_cmp_msk_c = 0xffffffff;
    r128ctx->regs.fog_color_c           = 0x00808080;

    r128ctx->regs.prim_tex_cntl_c =
	R128_MIN_BLEND_NEAREST |
	R128_MAG_BLEND_NEAREST |
	R128_MIP_MAP_DISABLE |
	R128_TEX_CLAMP_S_WRAP |
	R128_TEX_CLAMP_T_WRAP;

    r128ctx->regs.prim_texture_combine_cntl_c =
	R128_COMB_MODULATE |
	R128_COLOR_FACTOR_TEX |
	R128_INPUT_FACTOR_INT_COLOR |
	R128_COMB_ALPHA_COPY |
	R128_ALPHA_FACTOR_TEX_ALPHA |
	R128_INP_FACTOR_A_INT_ALPHA;

    r128ctx->regs.tex_size_pitch_c     =
	(0 << R128_TEX_PITCH_SHIFT) |
	(0 << R128_TEX_SIZE_SHIFT) |
	(0 << R128_TEX_HEIGHT_SHIFT) |
	(0 << R128_TEX_MIN_SIZE_SHIFT) |
	(0 << R128_SEC_TEX_PITCH_SHIFT) |
	(0 << R128_SEC_TEX_SIZE_SHIFT) |
	(0 << R128_SEC_TEX_HEIGHT_SHIFT) |
	(0 << R128_SEC_TEX_MIN_SIZE_SHIFT);

    r128ctx->regs.prim_tex_0_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_1_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_2_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_3_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_4_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_5_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_6_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_7_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_8_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_9_offset_c  = 0x00000000;
    r128ctx->regs.prim_tex_10_offset_c = 0x00000000;

    r128ctx->regs.sec_tex_cntl_c =
	R128_SEC_SELECT_PRIM_ST;

    r128ctx->regs.sec_tex_combine_cntl_c =
	R128_COMB_DIS |
	R128_COLOR_FACTOR_TEX |
	R128_INPUT_FACTOR_PREV_COLOR |
	R128_COMB_ALPHA_DIS |
	R128_ALPHA_FACTOR_TEX_ALPHA |
	R128_INP_FACTOR_A_PREV_ALPHA;

    r128ctx->regs.sec_tex_0_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_1_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_2_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_3_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_4_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_5_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_6_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_7_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_8_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_9_offset_c   = 0x00000000;
    r128ctx->regs.sec_tex_10_offset_c  = 0x00000000;

    r128ctx->regs.constant_color_c            = 0x00ffffff;
    r128ctx->regs.prim_texture_border_color_c = 0x00ffffff;
    r128ctx->regs.sec_texture_border_color_c  = 0x00ffffff;
    r128ctx->regs.sten_ref_mask_c             = 0xffff0000;
    r128ctx->regs.plane_3d_mask_c             = 0xffffffff;

    r128ctx->regs.setup_cntl =
	R128_COLOR_GOURAUD |
	R128_PRIM_TYPE_TRI |
	R128_TEXTURE_ST_MULT_W |
	R128_STARTING_VERTEX_1 |
	R128_ENDING_VERTEX_3 |
	R128_SU_POLY_LINE_NOT_LAST |
	R128_SUB_PIX_4BITS;

    r128ctx->regs.pm4_vc_fpu_setup =
	R128_FRONT_DIR_CW |
	R128_BACKFACE_CULL |
	R128_FRONTFACE_SOLID |
	R128_FPU_COLOR_GOURAUD |
	R128_FPU_SUB_PIX_4BITS |
	R128_FPU_MODE_3D |
	R128_TRAP_BITS_DISABLE |
	R128_XFACTOR_2 |
	R128_YFACTOR_2 |
	R128_FLAT_SHADE_VERTEX_OGL |
	R128_FPU_ROUND_TRUNCATE |
	R128_WM_SEL_8DW;

    r128ctx->regs.fog_3d_table_start   = 0x00000000;
    r128ctx->regs.fog_3d_table_end     = 0xffffffff;
    r128ctx->regs.fog_3d_table_density = 0x00000000;
}

/* This is only called when we have the lock */
static void r128LoadContext(r128ContextPtr r128ctx)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;

    R128CCE_BEGIN_LOCKED(2);

    R128CCE(R128_CCE_PACKET0 | (0  << 16) | (R128_SCALE_3D_CNTL >> 2));
    R128CCE(r128ctx->regs.scale_3d_cntl);

    R128CCE_WAIT_LOCKED(27);
    R128CCE(R128_CCE_PACKET0 | (25 << 16) | (R128_DST_PITCH_OFFSET_C >> 2));
    R128CCE(r128ctx->regs.dst_pitch_offset_c);
    R128CCE(r128ctx->regs.dp_gui_master_cntl);
    R128CCE(r128ctx->regs.sc_top_left_c);
    R128CCE(r128ctx->regs.sc_bottom_right_c);
    R128CCE(r128ctx->regs.z_offset_c);
    R128CCE(r128ctx->regs.z_pitch_c);
    R128CCE(r128ctx->regs.z_sten_cntl_c);
    R128CCE(r128ctx->regs.tex_cntl_c);
    R128CCE(r128ctx->regs.misc_3d_state_cntl_reg);
    R128CCE(r128ctx->regs.texture_clr_cmp_clr_c);
    R128CCE(r128ctx->regs.texture_clr_cmp_msk_c);
    R128CCE(r128ctx->regs.fog_color_c);
    R128CCE(r128ctx->regs.prim_tex_cntl_c);
    R128CCE(r128ctx->regs.prim_texture_combine_cntl_c);
    R128CCE(r128ctx->regs.tex_size_pitch_c);
    R128CCE(r128ctx->regs.prim_tex_0_offset_c);
    R128CCE(r128ctx->regs.prim_tex_1_offset_c);
    R128CCE(r128ctx->regs.prim_tex_2_offset_c);
    R128CCE(r128ctx->regs.prim_tex_3_offset_c);
    R128CCE(r128ctx->regs.prim_tex_4_offset_c);
    R128CCE(r128ctx->regs.prim_tex_5_offset_c);
    R128CCE(r128ctx->regs.prim_tex_6_offset_c);
    R128CCE(r128ctx->regs.prim_tex_7_offset_c);
    R128CCE(r128ctx->regs.prim_tex_8_offset_c);
    R128CCE(r128ctx->regs.prim_tex_9_offset_c);
    R128CCE(r128ctx->regs.prim_tex_10_offset_c);

    R128CCE_WAIT_LOCKED(19);
    R128CCE(R128_CCE_PACKET0 | (17 << 16) | (R128_SEC_TEX_CNTL_C >> 2));
    R128CCE(r128ctx->regs.sec_tex_cntl_c);
    R128CCE(r128ctx->regs.sec_tex_combine_cntl_c);
    R128CCE(r128ctx->regs.sec_tex_0_offset_c);
    R128CCE(r128ctx->regs.sec_tex_1_offset_c);
    R128CCE(r128ctx->regs.sec_tex_2_offset_c);
    R128CCE(r128ctx->regs.sec_tex_3_offset_c);
    R128CCE(r128ctx->regs.sec_tex_4_offset_c);
    R128CCE(r128ctx->regs.sec_tex_5_offset_c);
    R128CCE(r128ctx->regs.sec_tex_6_offset_c);
    R128CCE(r128ctx->regs.sec_tex_7_offset_c);
    R128CCE(r128ctx->regs.sec_tex_8_offset_c);
    R128CCE(r128ctx->regs.sec_tex_9_offset_c);
    R128CCE(r128ctx->regs.sec_tex_10_offset_c);
    R128CCE(r128ctx->regs.constant_color_c);
    R128CCE(r128ctx->regs.prim_texture_border_color_c);
    R128CCE(r128ctx->regs.sec_texture_border_color_c);
    R128CCE(r128ctx->regs.sten_ref_mask_c);
    R128CCE(r128ctx->regs.plane_3d_mask_c);

    R128CCE_WAIT_LOCKED(2);
    R128CCE(R128_CCE_PACKET0 | (0  << 16) | (R128_SETUP_CNTL >> 2));
    R128CCE(r128ctx->regs.setup_cntl);

    R128CCE_WAIT_LOCKED(2);
    R128CCE(R128_CCE_PACKET0 | (0  << 16) | (R128_PM4_VC_FPU_SETUP >> 2));
    R128CCE(r128ctx->regs.pm4_vc_fpu_setup);

    R128CCE_WAIT_LOCKED(3);
    R128CCE(R128_CCE_PACKET0 | (1  << 16) | (R128_FOG_3D_TABLE_START >> 2));
    R128CCE(r128ctx->regs.fog_3d_table_start);
    R128CCE(r128ctx->regs.fog_3d_table_end);

    R128CCE_WAIT_LOCKED(2);
    R128CCE(R128_CCE_PACKET0 | (0  << 16) | (R128_FOG_3D_TABLE_DENSITY >> 2));
    R128CCE(r128ctx->regs.fog_3d_table_density);

    R128CCE_END_LOCKED();
}

/* This is only called when we have the lock */
static void r128LoadCliprects(r128ContextPtr r128ctx)
{
}

/* This is only called when we have the lock */
void r128UpdateState(r128ContextPtr r128ctx)
{
    r128ScreenPtr  r128Screen = r128ctx->r128Screen;

    if (r128ctx->dirty & R128_REQUIRE_QUIESCENCE) R128WaitForIdle(r128Screen);
    if (r128ctx->dirty & R128_START_CCE)          R128CCEStart(r128Screen);
    if (r128ctx->dirty & R128_UPDATE_CONTEXT)     r128LoadContext(r128ctx);
    if (r128ctx->dirty & R128_UPDATE_CLIPRECTS)   r128LoadCliprects(r128ctx);

    r128ctx->dirty = R128_CLEAN;
}
