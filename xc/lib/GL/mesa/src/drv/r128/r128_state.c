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
#include "r128_tris.h"
#include "r128_vb.h"

#if 0
/* FIXME: FOR TESTING A SIMPLE DRAWING FUNCTION */
static void pfunc(GLcontext *ctx, GLuint first, GLuint last) {}
static void lfunc(GLcontext *ctx, GLuint v1, GLuint v2, GLuint pv) {}
static void tfunc(GLcontext *ctx, GLuint v1, GLuint v2, GLuint v3, GLuint pv)
{
    r128ContextPtr r128ctx  = R128_CONTEXT(ctx);
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
    float          h        = r128ctx->driDrawable->h;

    if (r128ctx->dirty) {
	R128_DEBUG(("Rendering with a dirty context: %08x\n", r128ctx->dirty));
	/* r128UpdateState(r128ctx); */
    }

    R128CCE_BEGIN(15);
    R128CCE3(R128_CCE_PACKET3_3D_RNDR_GEN_PRIM, 13);
    R128CCE(R128_CCE_VC_FRMT_DIFFUSE_ARGB);
    R128CCE(R128_CCE_VC_CNTL_PRIM_TYPE_TRI_LIST |
	    R128_CCE_VC_CNTL_PRIM_WALK_RING |
	    (3 << R128_CCE_VC_CNTL_NUM_SHIFT));

    R128CCEF(ctx->VB->Win.data[v1][0]);
    R128CCEF(h-ctx->VB->Win.data[v1][1]);
    R128CCEF(ctx->VB->Win.data[v1][2]);
    R128CCE((ctx->VB->Color[0]->data[v1][2] <<  0) |
	    (ctx->VB->Color[0]->data[v1][1] <<  8) |
	    (ctx->VB->Color[0]->data[v1][0] << 16) |
	    (ctx->VB->Color[0]->data[v1][3] << 24));

    R128CCEF(ctx->VB->Win.data[v2][0]);
    R128CCEF(h-ctx->VB->Win.data[v2][1]);
    R128CCEF(ctx->VB->Win.data[v2][2]);
    R128CCE((ctx->VB->Color[0]->data[v2][2] <<  0) |
	    (ctx->VB->Color[0]->data[v2][1] <<  8) |
	    (ctx->VB->Color[0]->data[v2][0] << 16) |
	    (ctx->VB->Color[0]->data[v2][3] << 24));

    R128CCEF(ctx->VB->Win.data[v3][0]);
    R128CCEF(h-ctx->VB->Win.data[v3][1]);
    R128CCEF(ctx->VB->Win.data[v3][2]);
    R128CCE((ctx->VB->Color[0]->data[v3][2] <<  0) |
	    (ctx->VB->Color[0]->data[v3][1] <<  8) |
	    (ctx->VB->Color[0]->data[v3][0] << 16) |
	    (ctx->VB->Color[0]->data[v3][3] << 24));

    R128CCE_END();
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

#define INTERESTED (~(NEW_MODELVIEW      | \
		      NEW_PROJECTION     | \
		      NEW_TEXTURE_MATRIX | \
		      NEW_USER_CLIP      | \
		      NEW_CLIENT_STATE   | \
		      NEW_TEXTURE_ENABLE))

static void r128DDUpdateState(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    if (ctx->NewState & INTERESTED) {
	r128ChooseRenderState(ctx);  
	r128ChooseRasterSetupFunc(ctx);
    }
   
    if (!r128ctx->Fallback) {
	ctx->IndirectTriangles   &= ~DD_SW_RASTERIZE;
	ctx->IndirectTriangles   |= r128ctx->IndirectTriangles;

	ctx->Driver.PointsFunc    = r128ctx->PointsFunc;
	ctx->Driver.LineFunc      = r128ctx->LineFunc;
	ctx->Driver.TriangleFunc  = r128ctx->TriangleFunc;
	ctx->Driver.QuadFunc      = r128ctx->QuadFunc;
	ctx->Driver.RectFunc      = NULL;
    }
}
#endif

static void r128DDUpdateHWState(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    /* FIXME: state is being updated too often */
    if (r128ctx->dirty)
	r128UpdateState(r128ctx);
}

static void r128DDClearColor(GLcontext *ctx, 
                             GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    r128ctx->ClearColor = (((r >> 0) << 16) |
			   ((g >> 0) << 8)  |
			   ((b >> 0) << 0)  |
			   ((a >> 0) << 24));
}

static void r128DDColor(GLcontext *ctx, 
			GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

#if 1
    r128ctx->regs.constant_color_c = (((r >> 3) << 11) |
				      ((g >> 2) << 5)  |
				      ((b >> 3) << 0)  |
				      ((a >> 8) << 16));
#else
    r128ctx->regs.constant_color_c = (((r >> 0) << 16) |
				      ((g >> 0) << 8)  |
				      ((b >> 0) << 0)  |
				      ((a >> 0) << 24));
#endif
}

static GLboolean r128DDSetBuffer(GLcontext *ctx, GLenum mode )
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    int            found   = GL_FALSE;
    int            x       = r128ctx->driDrawable->x;
    int            y       = r128ctx->driDrawable->y;

    switch (mode) {
    case GL_FRONT_LEFT:
	r128ctx->bufX = r128ctx->r128Screen->fbX;
	r128ctx->bufY = r128ctx->r128Screen->fbY;
	found = GL_TRUE;
	break;
    case GL_BACK_LEFT:
	r128ctx->bufX = r128ctx->r128Screen->backX;
	r128ctx->bufY = r128ctx->r128Screen->backY;
	found = GL_TRUE;
	break;
    }

    x += r128ctx->bufX;
    y += r128ctx->bufY;

    r128ctx->regs.window_xy_offset = ((y << R128_WINDOW_Y_SHIFT) |
				      (x << R128_WINDOW_X_SHIFT));

    /* Recalculate the Z buffer offset since we might be drawing to the
       back buffer and window_xy_offset affects both color buffer and
       depth drawing */
    r128ctx->regs.z_offset_c        = ((r128ctx->r128Screen->depthX -
					r128ctx->bufX) *
				       (r128ctx->r128Screen->bpp/8) +
				       (r128ctx->r128Screen->depthY -
					r128ctx->bufY) *
				       r128ctx->r128Screen->fbStride);
    return found;
}

static GLboolean r128DDColorMask(GLcontext *ctx, 
				 GLboolean r, GLboolean g,
				 GLboolean b, GLboolean a)
{
    /* FIXME??? */
    return GL_TRUE;
}

static void r128DDAlphaFunc(GLcontext *ctx, GLenum func, GLclampf ref)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         a       = r128ctx->regs.misc_3d_state_cntl_reg;

    a &= ~(R128_ALPHA_TEST_MASK | R128_REF_ALPHA_MASK);
    a |= ctx->Color.AlphaRef & R128_REF_ALPHA_MASK;

    switch (func) {
    case GL_NEVER:    a |= R128_ALPHA_TEST_NEVER;        break;
    case GL_LESS:     a |= R128_ALPHA_TEST_LESS;         break;
    case GL_LEQUAL:   a |= R128_ALPHA_TEST_LESSEQUAL;    break;
    case GL_EQUAL:    a |= R128_ALPHA_TEST_EQUAL;        break;
    case GL_GEQUAL:   a |= R128_ALPHA_TEST_GREATEREQUAL; break;
    case GL_GREATER:  a |= R128_ALPHA_TEST_GREATER;      break;
    case GL_NOTEQUAL: a |= R128_ALPHA_TEST_NEQUAL;       break;
    case GL_ALWAYS:   a |= R128_ALPHA_TEST_ALWAYS;
	break;
    default:
	/* ERROR!!! */
	return;
    }

    r128ctx->regs.misc_3d_state_cntl_reg = a;

    /* FIXME: Load into hardware now??? */
    r128ctx->dirty |= R128_UPDATE_CONTEXT;
}

static void r128DDBlendFunc(GLcontext *ctx, GLenum sfactor, GLenum dfactor)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         b       = r128ctx->regs.misc_3d_state_cntl_reg;

    b &= ~(R128_ALPHA_BLEND_SRC_MASK | R128_ALPHA_BLEND_DST_MASK);

    switch (sfactor) {
    case GL_ZERO:                     b |= R128_ALPHA_BLEND_SRC_ZERO;
	break;
    case GL_ONE:                      b |= R128_ALPHA_BLEND_SRC_ONE;
	break;
    case GL_DST_COLOR:                b |= R128_ALPHA_BLEND_SRC_DESTCOLOR;
	break;
    case GL_ONE_MINUS_DST_COLOR:      b |= R128_ALPHA_BLEND_SRC_INVDESTCOLOR;
	break;
    case GL_SRC_ALPHA:                b |= R128_ALPHA_BLEND_SRC_SRCALPHA;
	break;
    case GL_ONE_MINUS_SRC_ALPHA:      b |= R128_ALPHA_BLEND_SRC_INVSRCALPHA;
	break;
    case GL_DST_ALPHA:                b |= R128_ALPHA_BLEND_SRC_DESTALPHA;
	break;
    case GL_ONE_MINUS_DST_ALPHA:      b |= R128_ALPHA_BLEND_SRC_INVDESTALPHA;
	break;
    case GL_SRC_ALPHA_SATURATE:       b |= R128_ALPHA_BLEND_SRC_SRCALPHASAT;
	break;
#if 0
	/* FIXME */
    case GL_CONSTANT_COLOR:           b |= 0;
	break;
    case GL_ONE_MINUS_CONSTANT_COLOR: b |= 0;
	break;
    case GL_CONSTANT_ALPHA:           b |= 0;
	break;
    case GL_ONE_MINUS_CONSTANT_ALPHA: b |= 0;
	break;
#endif
    default:
	/* ERROR!!! */
	return;
    }

    switch (dfactor) {
    case GL_ZERO:                     b |= R128_ALPHA_BLEND_DST_ZERO;
	break;
    case GL_ONE:                      b |= R128_ALPHA_BLEND_DST_ONE;
	break;
    case GL_SRC_COLOR:                b |= R128_ALPHA_BLEND_DST_SRCCOLOR;
	break;
    case GL_ONE_MINUS_SRC_COLOR:      b |= R128_ALPHA_BLEND_DST_INVSRCCOLOR;
	break;
    case GL_SRC_ALPHA:                b |= R128_ALPHA_BLEND_DST_SRCALPHA;
	break;
    case GL_ONE_MINUS_SRC_ALPHA:      b |= R128_ALPHA_BLEND_DST_INVSRCALPHA;
	break;
    case GL_DST_ALPHA:                b |= R128_ALPHA_BLEND_DST_DESTALPHA;
	break;
    case GL_ONE_MINUS_DST_ALPHA:      b |= R128_ALPHA_BLEND_DST_INVDESTALPHA;
	break;
#if 0
	/* FIXME */
    case GL_CONSTANT_COLOR:           b |= 0;
	break;
    case GL_ONE_MINUS_CONSTANT_COLOR: b |= 0;
	break;
    case GL_CONSTANT_ALPHA:           b |= 0;
	break;
    case GL_ONE_MINUS_CONSTANT_ALPHA: b |= 0;
	break;
#endif
    default:
	/* ERROR!!! */
	return;
    }

    r128ctx->regs.misc_3d_state_cntl_reg = b;

    /* FIXME: Load into hardware now??? */
    r128ctx->dirty |= R128_UPDATE_CONTEXT;
}

static void r128DDBlendFuncSeparate(GLcontext *ctx, GLenum sfactorRGB,
				    GLenum dfactorRGB, GLenum sfactorA,
				    GLenum dfactorA)
{
    if (sfactorRGB != sfactorA || dfactorRGB != dfactorA) {
	/* ERROR!!! */
	return;
    }

    r128DDBlendFunc(ctx, sfactorRGB, dfactorRGB);
}

static void r128DDClearDepth(GLcontext *ctx, GLclampd d)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    switch (r128ctx->regs.z_sten_cntl_c & R128_Z_PIX_WIDTH_MASK) {
    case R128_Z_PIX_WIDTH_16:
	r128ctx->ClearDepth = d * 0x0000ffff;
	break;
    case R128_Z_PIX_WIDTH_24:
	r128ctx->ClearDepth = d * 0x00ffffff;
	break;
    case R128_Z_PIX_WIDTH_32:
    default:
	r128ctx->ClearDepth = d * 0xffffffff;
	break;
    }
}

static void r128DDCullFace(GLcontext *ctx, GLenum mode)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         f       = r128ctx->regs.pm4_vc_fpu_setup;

    if (!ctx->Polygon.CullFlag) return;

    f &= ~(R128_BACKFACE_MASK | R128_FRONTFACE_MASK);

    switch (mode) {
    case GL_FRONT:          f |= R128_BACKFACE_SOLID;  break;
    case GL_BACK:           f |= R128_FRONTFACE_SOLID; break;
    case GL_FRONT_AND_BACK:                            break;
    default: return;
    }

    r128ctx->regs.pm4_vc_fpu_setup = f;

    /* FIXME: Load into hardware now??? */
    r128ctx->dirty |= R128_UPDATE_CONTEXT;
}

static void r128DDFrontFace(GLcontext *ctx, GLenum mode)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         f       = r128ctx->regs.pm4_vc_fpu_setup;

    f &= ~R128_FRONT_DIR_MASK;

    switch (mode) {
    case GL_CW:  f |= R128_FRONT_DIR_CW;  break;
    case GL_CCW: f |= R128_FRONT_DIR_CCW; break;
    default: return;
    }

    r128ctx->regs.pm4_vc_fpu_setup = f;

    /* FIXME: Load into hardware now??? */
    r128ctx->dirty |= R128_UPDATE_CONTEXT;
}

static void r128DDDepthFunc(GLcontext *ctx, GLenum func)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         z       = r128ctx->regs.z_sten_cntl_c;

    z &= ~R128_Z_TEST_MASK;

    switch(func)  { 
    case GL_NEVER:    z |= R128_Z_TEST_NEVER;        break;
    case GL_LESS:     z |= R128_Z_TEST_LESS;         break; 
    case GL_LEQUAL:   z |= R128_Z_TEST_LESSEQUAL;    break;
    case GL_EQUAL:    z |= R128_Z_TEST_EQUAL;        break;
    case GL_GEQUAL:   z |= R128_Z_TEST_GREATEREQUAL; break;
    case GL_GREATER:  z |= R128_Z_TEST_GREATER;      break;
    case GL_NOTEQUAL: z |= R128_Z_TEST_NEQUAL;       break;
    case GL_ALWAYS:   z |= R128_Z_TEST_ALWAYS;       break;
    default: return;
    }

    r128ctx->regs.z_sten_cntl_c = z;

    /* FIXME: Load into hardware now??? */
    r128ctx->dirty |= R128_UPDATE_CONTEXT;
}

static void r128DDDepthMask(GLcontext *ctx, GLboolean flag)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    if (flag) r128ctx->regs.tex_cntl_c |=  R128_Z_WRITE_ENABLE;
    else      r128ctx->regs.tex_cntl_c &= ~R128_Z_WRITE_ENABLE;

    /* FIXME: Load into hardware now??? */
    r128ctx->dirty |= R128_UPDATE_CONTEXT;
}

static void r128DDEnable(GLcontext *ctx, GLenum cap, GLboolean state)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         t       = r128ctx->regs.tex_cntl_c;
    CARD32         f       = r128ctx->regs.pm4_vc_fpu_setup;

    switch (cap) {
#if 0
    case GL_ALPHA_TEST:
	if (state) t |=  R128_ALPHA_TEST_ENABLE;
	else       t &= ~R128_ALPHA_TEST_ENABLE;
	break;

    case GL_AUTO_NORMAL: return;

    case GL_BLEND:
	if (state) t |=  R128_ALPHA_ENABLE;
	else       t &= ~R128_ALPHA_ENABLE;
	break;

    case GL_CLIP_PLANE0:
    case GL_CLIP_PLANE1:
    case GL_CLIP_PLANE2:
    case GL_CLIP_PLANE3:
    case GL_CLIP_PLANE4:
    case GL_CLIP_PLANE5:
    case GL_COLOR_MATERIAL: return;
#endif

    case GL_CULL_FACE:
	f &= ~(R128_BACKFACE_MASK | R128_FRONTFACE_MASK);
	if (state) {
	    switch (ctx->Polygon.CullFaceMode) {
	    case GL_FRONT:          f |= R128_BACKFACE_SOLID;  break;
	    case GL_BACK:           f |= R128_FRONTFACE_SOLID; break;
	    case GL_FRONT_AND_BACK:                            break;
	    default: return;
	    }
	} else {
	    f |= R128_BACKFACE_SOLID | R128_FRONTFACE_SOLID;
	}
	break;

#if 1
    case GL_DEPTH_TEST:
	if (state) t |=  R128_Z_ENABLE;
	else       t &= ~R128_Z_ENABLE;
	break;
#endif

#if 0
    case GL_DITHER: return;

    case GL_FOG:
	if (state) t |=  R128_FOG_ENABLE;
	else       t &= ~R128_FOG_ENABLE;
	break;

    case GL_LIGHT0:
    case GL_LIGHT1:
    case GL_LIGHT2:
    case GL_LIGHT3:
    case GL_LIGHT4:
    case GL_LIGHT5:
    case GL_LIGHT6:
    case GL_LIGHT7:
    case GL_LIGHTING:
    case GL_LINE_SMOOTH:
    case GL_LINE_STIPPLE:
    case GL_INDEX_LOGIC_OP:
    case GL_COLOR_LOGIC_OP:
    case GL_MAP1_COLOR_4:
    case GL_MAP1_INDEX:
    case GL_MAP1_NORMAL:
    case GL_MAP1_TEXTURE_COORD_1:
    case GL_MAP1_TEXTURE_COORD_2:
    case GL_MAP1_TEXTURE_COORD_3:
    case GL_MAP1_TEXTURE_COORD_4:
    case GL_MAP1_VERTEX_3:
    case GL_MAP1_VERTEX_4:
    case GL_MAP2_COLOR_4:
    case GL_MAP2_INDEX:
    case GL_MAP2_NORMAL:
    case GL_MAP2_TEXTURE_COORD_1: 
    case GL_MAP2_TEXTURE_COORD_2:
    case GL_MAP2_TEXTURE_COORD_3:
    case GL_MAP2_TEXTURE_COORD_4:
    case GL_MAP2_VERTEX_3:
    case GL_MAP2_VERTEX_4:
    case GL_NORMALIZE:
    case GL_POINT_SMOOTH:
    case GL_POLYGON_SMOOTH:
    case GL_POLYGON_STIPPLE:
    case GL_POLYGON_OFFSET_POINT:
    case GL_POLYGON_OFFSET_LINE:
    case GL_POLYGON_OFFSET_FILL:
    case GL_RESCALE_NORMAL_EXT:
    case GL_SCISSOR_TEST:
    case GL_SHARED_TEXTURE_PALETTE_EXT:
    case GL_STENCIL_TEST:
    case GL_TEXTURE_1D: return;

    case GL_TEXTURE_2D:
	if (state) t |=  R128_TEXMAP_ENABLE;
	else       t &= ~R128_TEXMAP_ENABLE;
	break;

    case GL_TEXTURE_3D:
    case GL_TEXTURE_GEN_Q:
    case GL_TEXTURE_GEN_R:
    case GL_TEXTURE_GEN_S:
    case GL_TEXTURE_GEN_T: return;

	/* Client state */
    case GL_VERTEX_ARRAY:
    case GL_NORMAL_ARRAY:
    case GL_COLOR_ARRAY:
    case GL_INDEX_ARRAY:
    case GL_TEXTURE_COORD_ARRAY:
    case GL_EDGE_FLAG_ARRAY: return;
#endif

    default: return;
    }

    if (t != r128ctx->regs.tex_cntl_c) {
	r128ctx->regs.tex_cntl_c = t;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty |= R128_UPDATE_CONTEXT;
    }
    if (f != r128ctx->regs.pm4_vc_fpu_setup) {
	r128ctx->regs.pm4_vc_fpu_setup = f;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty |= R128_UPDATE_CONTEXT;
    }

}

static void r128DDScissor(GLcontext *ctx,
			  GLint x, GLint y, GLsizei w, GLsizei h)
{
    /* FIXME */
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

    ctx->Driver.RenderStart            = r128DDUpdateHWState;
    ctx->Driver.RenderFinish           = NULL;
    ctx->Driver.RasterSetup            = NULL;

    ctx->Driver.RenderVBClippedTab     = NULL;
    ctx->Driver.RenderVBCulledTab      = NULL;
    ctx->Driver.RenderVBRawTab         = NULL;

    ctx->Driver.ReducedPrimitiveChange = NULL;
    ctx->Driver.MultipassFunc          = NULL;

    ctx->Driver.AlphaFunc              = r128DDAlphaFunc;
    ctx->Driver.BlendEquation          = NULL;
    ctx->Driver.BlendFunc              = r128DDBlendFunc;
    ctx->Driver.BlendFuncSeparate      = r128DDBlendFuncSeparate;
    ctx->Driver.ClearDepth             = r128DDClearDepth;
    ctx->Driver.CullFace               = r128DDCullFace;
    ctx->Driver.FrontFace              = r128DDFrontFace;
    ctx->Driver.DepthFunc              = r128DDDepthFunc;
    ctx->Driver.DepthMask              = r128DDDepthMask;
    ctx->Driver.DepthRange             = NULL;
    ctx->Driver.Enable                 = r128DDEnable;
    ctx->Driver.Fogfv                  = NULL;
    ctx->Driver.Hint                   = NULL;
    ctx->Driver.Lightfv                = NULL;
    ctx->Driver.LightModelfv           = NULL;
    ctx->Driver.LogicOpcode            = NULL;
    ctx->Driver.PolygonMode            = NULL;
    ctx->Driver.Scissor                = r128DDScissor;
    ctx->Driver.ShadeModel             = NULL;
    ctx->Driver.ClearStencil           = NULL;
    ctx->Driver.StencilFunc            = NULL;
    ctx->Driver.StencilMask            = NULL;
    ctx->Driver.StencilOp              = NULL;
    ctx->Driver.Viewport               = NULL;
}

void r128DDInitState(r128ContextPtr r128ctx)
{
    int dst_bpp, pitch;

    pitch = r128ctx->r128Screen->fbStride / r128ctx->r128Screen->bpp;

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

    r128ctx->dirty             = R128_CLEAN;
    r128ctx->needClip          = GL_FALSE;

    r128ctx->RenderIndex       = 0;
    r128ctx->PointsFunc        = NULL;
    r128ctx->LineFunc          = NULL;
    r128ctx->TriangleFunc      = NULL;
    r128ctx->QuadFunc          = NULL;

    r128ctx->IndirectTriangles = 0;
    r128ctx->Fallback          = 0;

    if (r128ctx->glCtx->Visual->DBflag) {
	r128ctx->bufX          = r128ctx->r128Screen->backX;
	r128ctx->bufY          = r128ctx->r128Screen->backY;
    } else {
	r128ctx->bufX          = r128ctx->r128Screen->fbX;
	r128ctx->bufY          = r128ctx->r128Screen->fbY;
    }

    r128ctx->ClearColor = 0x00000000;
    r128ctx->ClearDepth = 0x0000ffff; /* FIXME: init to requested depth */

    r128ctx->regs.scale_3d_cntl = 
	R128_SCALE_DITHER_ERR_DIFF |
	R128_TEX_CACHE_SIZE_FULL |
	R128_DITHER_INIT_RESET |
	R128_SCALE_3D_TEXMAP_SHADE |
	R128_SCALE_PIX_REPLICATE |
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
	dst_bpp |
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
    r128ctx->regs.sc_bottom_right_c = 0x1fff1fff;
    r128ctx->regs.z_offset_c        = (r128ctx->r128Screen->depthX *
				       (r128ctx->r128Screen->bpp/8) +
				       r128ctx->r128Screen->depthY *
				       r128ctx->r128Screen->fbStride);
    r128ctx->regs.z_pitch_c         = pitch;

    r128ctx->regs.z_sten_cntl_c = 
	R128_Z_PIX_WIDTH_16 |
	R128_Z_TEST_LESS |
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
	R128_MISC_SCALE_3D_TEXMAP_SHADE |
	R128_MISC_SCALE_PIX_REPLICATE |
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
	R128_FRONT_DIR_CCW |
	R128_BACKFACE_SOLID |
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

    r128ctx->regs.window_xy_offset     = 0x00000000;

    r128ctx->regs.dp_write_mask        = 0xffffffff;
}

/* This is only called when we have the lock */
static void r128LoadContext(r128ContextPtr r128ctx)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;

    R128CCE_BEGIN_LOCKED(2);
    R128CCE0(R128_CCE_PACKET0, R128_SCALE_3D_CNTL, 0);
    R128CCE(r128ctx->regs.scale_3d_cntl);

    R128CCE_WAIT_LOCKED(27);
    R128CCE0(R128_CCE_PACKET0, R128_DST_PITCH_OFFSET_C, 25);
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
    R128CCE0(R128_CCE_PACKET0, R128_SEC_TEX_CNTL_C, 17);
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
    R128CCE0(R128_CCE_PACKET0, R128_SETUP_CNTL, 0);
    R128CCE(r128ctx->regs.setup_cntl);

    R128CCE_WAIT_LOCKED(2);
    R128CCE0(R128_CCE_PACKET0, R128_PM4_VC_FPU_SETUP, 0);
    R128CCE(r128ctx->regs.pm4_vc_fpu_setup);

    R128CCE_WAIT_LOCKED(3);
    R128CCE0(R128_CCE_PACKET0, R128_FOG_3D_TABLE_START, 1);
    R128CCE(r128ctx->regs.fog_3d_table_start);
    R128CCE(r128ctx->regs.fog_3d_table_end);

    R128CCE_WAIT_LOCKED(2);
    R128CCE0(R128_CCE_PACKET0, R128_FOG_3D_TABLE_DENSITY, 0);
    R128CCE(r128ctx->regs.fog_3d_table_density);

    R128CCE_WAIT_LOCKED(2);
    R128CCE0(R128_CCE_PACKET0, R128_WINDOW_XY_OFFSET, 0);
    R128CCE(r128ctx->regs.window_xy_offset);

    R128CCE_WAIT_LOCKED(2);
    R128CCE0(R128_CCE_PACKET0, R128_DP_WRITE_MASK, 0);
    R128CCE(r128ctx->regs.dp_write_mask);

    R128CCE_END_LOCKED();
}

/* This is only called when we have the lock */
void r128SetClipRect(r128ContextPtr r128ctx, XF86DRIClipRectPtr pc)
{
}

static void r128LoadCliprects(r128ContextPtr r128ctx)
{
    int x = r128ctx->driDrawable->x + r128ctx->bufX;
    int y = r128ctx->driDrawable->y + r128ctx->bufY;

    r128ctx->regs.window_xy_offset = ((y << R128_WINDOW_Y_SHIFT) |
				      (x << R128_WINDOW_X_SHIFT));

    /* Recalculate the Z buffer offset since we might be drawing to the
       back buffer and window_xy_offset affects both color buffer and
       depth drawing */
    r128ctx->regs.z_offset_c        = ((r128ctx->r128Screen->depthX -
					r128ctx->bufX) *
				       (r128ctx->r128Screen->bpp/8) +
				       (r128ctx->r128Screen->depthY -
					r128ctx->bufY) *
				       r128ctx->r128Screen->fbStride);
}

void r128UpdateState(r128ContextPtr r128ctx)
{
    LOCK_HARDWARE(r128ctx);
    r128UpdateStateLocked(r128ctx);
    UNLOCK_HARDWARE(r128ctx);
}

/* This is only called when we have the lock */
void r128UpdateStateLocked(r128ContextPtr r128ctx)
{
    r128ScreenPtr  r128Screen = r128ctx->r128Screen;

    if (r128ctx->dirty & R128_REQUIRE_QUIESCENCE) R128WaitForIdle(r128Screen);
    if (r128ctx->dirty & R128_START_CCE)          R128CCEStart(r128Screen);
    if (r128ctx->dirty & R128_UPDATE_CLIPRECTS)   r128LoadCliprects(r128ctx);
    if (r128ctx->dirty & R128_UPDATE_CONTEXT)     r128LoadContext(r128ctx);

    r128ctx->dirty = R128_CLEAN;
}
