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
#include "r128_tex.h"

CARD32 r128PackColor(GLuint d,
		     GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
    switch (d) {
    case  8:
	return (((r & 0xe0) >>  0) |
		((g & 0xe0) >>  3) |
		((b & 0xc0) >>  6) |
		((a & 0x00) >>  0));
    case 15:
	return (((r & 0xf8) <<  7) |
		((g & 0xf8) <<  2) |
		((b & 0xf8) >>  3) |
		((a & 0x80) <<  8));
    case 16:
	return (((r & 0xf8) <<  8) |
		((g & 0xfc) <<  3) |
		((b & 0xf8) >>  3) |
		((a & 0x00) <<  0));
    case 24:
	return (((r & 0xff) << 16) |
		((g & 0xff) <<  8) |
		((b & 0xff) >>  0) |
		((a & 0x00) <<  0));
    case 32:
	return (((r & 0xff) << 16) |
		((g & 0xff) <<  8) |
		((b & 0xff) >>  0) |
		((a & 0xff) << 24));
    }

    return 0;
}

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

static void r128DDUpdateHWState(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    /* FIXME: state is being updated too often */
    if (r128ctx->dirty)
	r128UpdateHWState(r128ctx);
}

static void r128DDReducedPrimitiveChange(GLcontext *ctx, GLenum prim)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    /* FIXME: Also need to flush between tris and tristrips/fans when we
       support them directly */
    R128_FLUSH_VB(r128ctx);
}

static void r128DDClearColor(GLcontext *ctx, 
                             GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    r128ctx->ClearColor = r128PackColor(r128ctx->r128Screen->depth,
					r, g, b, a);
}

static void r128DDColor(GLcontext *ctx, 
			GLubyte r, GLubyte g, GLubyte b, GLubyte a)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    r128ctx->Color = r128PackColor(r128ctx->r128Screen->depth, r, g, b, a);
}

static GLboolean r128DDSetDrawBuffer(GLcontext *ctx, GLenum mode)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    int            x       = r128ctx->driDrawable->x;
    int            y       = r128ctx->driDrawable->y;
    int            found;

    r128ctx->Fallback &= ~R128_FALLBACK_DRAW_BUFFER;

    switch (mode) {
    case GL_FRONT_LEFT:
	r128ctx->drawX = r128ctx->r128Screen->fbX;
	r128ctx->drawY = r128ctx->r128Screen->fbY;
	found = GL_TRUE;
	break;
    case GL_BACK_LEFT:
	r128ctx->drawX = r128ctx->r128Screen->backX;
	r128ctx->drawY = r128ctx->r128Screen->backY;
	found = GL_TRUE;
	break;
    default:
	r128ctx->Fallback |= R128_FALLBACK_DRAW_BUFFER;
	found = GL_FALSE;
	break;
    }

    x += r128ctx->drawX;
    y += r128ctx->drawY;

#if FLUSH_VB_ON_STATE_CHANGE
    R128_FLUSH_VB(r128ctx);
#endif
    r128ctx->regs.window_xy_offset = ((y << R128_WINDOW_Y_SHIFT) |
				      (x << R128_WINDOW_X_SHIFT));

    /* Recalculate the Z buffer offset since we might be drawing to the
       back buffer and window_xy_offset affects both color buffer and
       depth drawing */
    r128ctx->regs.z_offset_c        = ((r128ctx->r128Screen->depthX -
					r128ctx->drawX) *
				       (r128ctx->r128Screen->bpp/8) +
				       (r128ctx->r128Screen->depthY -
					r128ctx->drawY) *
				       r128ctx->r128Screen->fbStride);

    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
    r128ctx->dirty_context |= R128_CTX_WIN_Z_POS;
    return found;
}

static void r128DDSetReadBuffer(GLcontext *ctx,
				GLframebuffer *colorBuffer,
				GLenum mode)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    r128ctx->Fallback &= ~R128_FALLBACK_READ_BUFFER;

    switch (mode) {
    case GL_FRONT_LEFT:
	r128ctx->readX = r128ctx->r128Screen->fbX;
	r128ctx->readY = r128ctx->r128Screen->fbY;
	break;
    case GL_BACK_LEFT:
	r128ctx->readX = r128ctx->r128Screen->backX;
	r128ctx->readY = r128ctx->r128Screen->backY;
	break;
    default:
	r128ctx->Fallback |= R128_FALLBACK_READ_BUFFER;
	break;
    }
}

static GLboolean r128DDColorMask(GLcontext *ctx, 
				 GLboolean r, GLboolean g,
				 GLboolean b, GLboolean a)
{
    /* FIXME: Implement this function.  Make sure the fallbacks are
       covered if they do not properly handle individual color channel
       masking. */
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

    if (r128ctx->regs.misc_3d_state_cntl_reg != a) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.misc_3d_state_cntl_reg = a;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_ALPHASTATE;
    }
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
	/* FIXME: These are not supported directly by the Rage 128.
           They could be emulated using something like the TexEnv
           modes. */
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
	/* FIXME: These are not supported directly by the Rage 128.
           They could be emulated using something like the TexEnv
           modes. */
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

    if (r128ctx->regs.misc_3d_state_cntl_reg != b) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.misc_3d_state_cntl_reg = b;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_ALPHASTATE;
    }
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
    case R128_Z_PIX_WIDTH_16: r128ctx->ClearDepth = d * 0x0000ffff; break;
    case R128_Z_PIX_WIDTH_24: r128ctx->ClearDepth = d * 0x00ffffff; break;
    case R128_Z_PIX_WIDTH_32: r128ctx->ClearDepth = d * 0xffffffff; break;
    default: return;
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

    if (r128ctx->regs.pm4_vc_fpu_setup != f) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.pm4_vc_fpu_setup = f;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_SETUPSTATE;
    }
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

    if (r128ctx->regs.pm4_vc_fpu_setup != f) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.pm4_vc_fpu_setup = f;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_SETUPSTATE;
    }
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

    if (r128ctx->regs.z_sten_cntl_c != z) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.z_sten_cntl_c = z;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_ZSTENSTATE;
    }
}

static void r128DDDepthMask(GLcontext *ctx, GLboolean flag)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         t       = r128ctx->regs.tex_cntl_c;

    if (flag) t |=  R128_Z_WRITE_ENABLE;
    else      t &= ~R128_Z_WRITE_ENABLE;

    if (r128ctx->regs.tex_cntl_c != t) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.tex_cntl_c = t;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_ENGINESTATE;
    }
}

static void r128DDEnable(GLcontext *ctx, GLenum cap, GLboolean state)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    CARD32         t       = r128ctx->regs.tex_cntl_c;
    CARD32         f       = r128ctx->regs.pm4_vc_fpu_setup;

    switch (cap) {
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

    case GL_DEPTH_TEST:
	if (state) t |=  R128_Z_ENABLE;
	else       t &= ~R128_Z_ENABLE;
	break;

#if 0
	/* FIXME */
    case GL_DITHER: return;

	/* FIXME */
    case GL_FOG:
	if (state) t |=  R128_FOG_ENABLE;
	else       t &= ~R128_FOG_ENABLE;
	break;
#endif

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
#if 0
	/* FIXME: Are there others in Mesa 3.3 that we need to add? */
    case GL_RESCALE_NORMAL_EXT:
#endif
    case GL_SCISSOR_TEST:
#if 0
	/* FIXME: Are there others in Mesa 3.3 that we need to add? */
    case GL_SHARED_TEXTURE_PALETTE_EXT:
#endif
    case GL_STENCIL_TEST:
    case GL_TEXTURE_1D: return;

    case GL_TEXTURE_2D:
	switch (ctx->Texture.CurrentUnit) {
	case 0:
	    if (state) t |=  R128_TEXMAP_ENABLE;
	    else       t &= ~R128_TEXMAP_ENABLE;
	    break;
	case 1:
	    if (state) t |=  R128_SEC_TEXMAP_ENABLE;
	    else       t &= ~R128_SEC_TEXMAP_ENABLE;
	    break;
	default:
	    return;
	}
	r128ctx->dirty |= R128_UPDATE_TEXSTATE;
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

    default: return;
    }

    if (r128ctx->regs.tex_cntl_c != t) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.tex_cntl_c = t;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_ENGINESTATE;
    }
    if (r128ctx->regs.pm4_vc_fpu_setup != f) {
#if FLUSH_VB_ON_STATE_CHANGE
	R128_FLUSH_VB(r128ctx);
#endif
	r128ctx->regs.pm4_vc_fpu_setup = f;

	/* FIXME: Load into hardware now??? */
	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_SETUPSTATE;
    }

}

static void r128DDScissor(GLcontext *ctx,
			  GLint x, GLint y, GLsizei w, GLsizei h)
{
    /* FIXME */
}

/* Initialize the driver's state functions */
void r128DDInitStateFuncs(GLcontext *ctx)
{
    ctx->Driver.UpdateState            = r128DDUpdateState;

    ctx->Driver.ClearIndex             = NULL;
    ctx->Driver.ClearColor             = r128DDClearColor;
    ctx->Driver.Index                  = NULL;
    ctx->Driver.Color                  = r128DDColor;
    ctx->Driver.SetDrawBuffer          = r128DDSetDrawBuffer;
    ctx->Driver.SetReadBuffer          = r128DDSetReadBuffer;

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

    ctx->Driver.ReducedPrimitiveChange = r128DDReducedPrimitiveChange;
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
    ctx->Driver.PolygonMode            = NULL;
    ctx->Driver.Scissor                = r128DDScissor;
    ctx->Driver.ShadeModel             = NULL;
    ctx->Driver.ClearStencil           = NULL;
    ctx->Driver.StencilFunc            = NULL;
    ctx->Driver.StencilMask            = NULL;
    ctx->Driver.StencilOp              = NULL;
    ctx->Driver.Viewport               = NULL;
}

/* Initialize the context's hardware state */
void r128DDInitState(r128ContextPtr r128ctx)
{
    int    dst_bpp, depth_bpp, pitch, i;
    CARD32 depthClear;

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

    switch (
#if 0
	/* FIXME: Figure out how to use 16bpp depth buffer in 32bpp mode */
	r128ctx->glCtx->Visual->DepthBits
#else
	r128ctx->r128Screen->bpp
#endif
	) {
    case 16:
	depthClear = 0x0000ffff;
	depth_bpp  = R128_Z_PIX_WIDTH_16;
	break;
    case 24:
	depthClear = 0x00ffffff;
	depth_bpp  = R128_Z_PIX_WIDTH_24;
	break;
    case 32:
	depthClear = 0xffffffff;
	depth_bpp  = R128_Z_PIX_WIDTH_32;
	break;
    default:
	/* FIXME: This is an error */
	depthClear = 0x00000000;
	depth_bpp  = R128_Z_PIX_WIDTH_16;
	break;
    }

    r128ctx->dirty             = R128_CLEAN;
    r128ctx->needClip          = GL_FALSE;

    r128ctx->RenderIndex       = R128_FALLBACK_BIT;
    r128ctx->PointsFunc        = NULL;
    r128ctx->LineFunc          = NULL;
    r128ctx->TriangleFunc      = NULL;
    r128ctx->QuadFunc          = NULL;

    r128ctx->IndirectTriangles = 0;
    r128ctx->Fallback          = 0;

    if (r128ctx->glCtx->Visual->DBflag) {
	r128ctx->drawX         = r128ctx->r128Screen->backX;
	r128ctx->drawY         = r128ctx->r128Screen->backY;
	r128ctx->readX         = r128ctx->r128Screen->backX;
	r128ctx->readY         = r128ctx->r128Screen->backY;
    } else {
	r128ctx->drawX         = r128ctx->r128Screen->fbX;
	r128ctx->drawY         = r128ctx->r128Screen->fbY;
	r128ctx->readX         = r128ctx->r128Screen->fbX;
	r128ctx->readY         = r128ctx->r128Screen->fbY;
    }

    r128ctx->ClearColor = 0x00000000;
    r128ctx->ClearDepth = depthClear;

    r128ctx->regs.scale_3d_cntl = 
	R128_SCALE_DITHER_ERR_DIFF      |
	R128_TEX_CACHE_SIZE_FULL        |
	R128_DITHER_INIT_RESET          |
	R128_SCALE_3D_TEXMAP_SHADE      |
	R128_SCALE_PIX_REPLICATE        |
	R128_ALPHA_COMB_ADD_CLAMP       |
	R128_FOG_TABLE                  |
	R128_ALPHA_BLEND_SRC_ONE        |
	R128_ALPHA_BLEND_DST_ZERO       |
	R128_ALPHA_TEST_ALWAYS          |
	R128_COMPOSITE_SHADOW_CMP_EQUAL |
	R128_TEX_MAP_ALPHA_IN_TEXTURE   |
	R128_TEX_CACHE_LINE_SIZE_8QW;

    r128ctx->regs.dst_pitch_offset_c = pitch << R128_PITCH_SHIFT;

    r128ctx->regs.dp_gui_master_cntl = 
	R128_GMC_DST_PITCH_OFFSET_CNTL |
	R128_GMC_DST_CLIPPING          |
	R128_GMC_BRUSH_SOLID_COLOR     |
	dst_bpp                        |
	R128_GMC_SRC_DATATYPE_COLOR    |
	R128_GMC_BYTE_MSB_TO_LSB       |
	R128_GMC_CONVERSION_TEMP_6500  |
	R128_ROP3_S                    |
	R128_DP_SRC_SOURCE_MEMORY      |
	R128_GMC_3D_FCN_EN             |
	R128_GMC_CLR_CMP_CNTL_DIS      |
	R128_AUX_CLIP_DIS              |
	R128_GMC_WR_MSK_DIS;

    r128ctx->regs.sc_top_left_c     = 0x00000000;
    r128ctx->regs.sc_bottom_right_c = 0x1fff1fff;
    r128ctx->regs.z_offset_c        = (r128ctx->r128Screen->depthX *
				       (r128ctx->r128Screen->bpp/8) +
				       r128ctx->r128Screen->depthY *
				       r128ctx->r128Screen->fbStride);
    r128ctx->regs.z_pitch_c         = pitch;

    r128ctx->regs.z_sten_cntl_c = 
	depth_bpp                |
	R128_Z_TEST_LESS         |
	R128_STENCIL_TEST_ALWAYS |
	R128_STENCIL_S_FAIL_KEEP |
	R128_STENCIL_ZPASS_KEEP  |
	R128_STENCIL_ZFAIL_KEEP;

    r128ctx->regs.tex_cntl_c = 
	R128_Z_WRITE_ENABLE          |
	R128_SHADE_ENABLE            |
	R128_ALPHA_IN_TEX_COMPLETE_A |
	R128_LIGHT_DIS               |
	R128_ALPHA_LIGHT_DIS         |
	R128_TEX_CACHE_FLUSH         |
	(0x0f << R128_LOD_BIAS_SHIFT);

    r128ctx->regs.misc_3d_state_cntl_reg = 
	R128_MISC_SCALE_3D_TEXMAP_SHADE |
	R128_MISC_SCALE_PIX_REPLICATE   |
	R128_ALPHA_COMB_ADD_CLAMP       |
	R128_FOG_TABLE                  |
	R128_ALPHA_BLEND_SRC_ONE        |
	R128_ALPHA_BLEND_DST_ZERO       |
	R128_ALPHA_TEST_ALWAYS;

    r128ctx->regs.texture_clr_cmp_clr_c = 0x00000000;
    r128ctx->regs.texture_clr_cmp_msk_c = 0xffffffff;
    r128ctx->regs.fog_color_c           = 0x00808080;

    r128ctx->regs.prim_tex_cntl_c =
	R128_MIN_BLEND_NEAREST |
	R128_MAG_BLEND_NEAREST |
	R128_MIP_MAP_DISABLE   |
	R128_TEX_CLAMP_S_WRAP  |
	R128_TEX_CLAMP_T_WRAP;

    r128ctx->regs.prim_texture_combine_cntl_c =
	R128_COMB_MODULATE          |
	R128_COLOR_FACTOR_TEX       |
	R128_INPUT_FACTOR_INT_COLOR |
	R128_COMB_ALPHA_COPY        |
	R128_ALPHA_FACTOR_TEX_ALPHA |
	R128_INP_FACTOR_A_INT_ALPHA;

    r128ctx->regs.tex_size_pitch_c     =
	(0 << R128_TEX_PITCH_SHIFT)      |
	(0 << R128_TEX_SIZE_SHIFT)       |
	(0 << R128_TEX_HEIGHT_SHIFT)     |
	(0 << R128_TEX_MIN_SIZE_SHIFT)   |
	(0 << R128_SEC_TEX_PITCH_SHIFT)  |
	(0 << R128_SEC_TEX_SIZE_SHIFT)   |
	(0 << R128_SEC_TEX_HEIGHT_SHIFT) |
	(0 << R128_SEC_TEX_MIN_SIZE_SHIFT);

    for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	r128ctx->regs.prim_tex_offset[i]  = 0x00000000;

    r128ctx->regs.sec_tex_cntl_c =
	R128_SEC_SELECT_PRIM_ST;

    r128ctx->regs.sec_tex_combine_cntl_c =
	R128_COMB_DIS                |
	R128_COLOR_FACTOR_TEX        |
	R128_INPUT_FACTOR_PREV_COLOR |
	R128_COMB_ALPHA_DIS          |
	R128_ALPHA_FACTOR_TEX_ALPHA  |
	R128_INP_FACTOR_A_PREV_ALPHA;

    for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	r128ctx->regs.sec_tex_offset[i] = 0x00000000;

    r128ctx->regs.constant_color_c            = 0x00ffffff;
    r128ctx->regs.prim_texture_border_color_c = 0x00ffffff;
    r128ctx->regs.sec_texture_border_color_c  = 0x00ffffff;
    r128ctx->regs.sten_ref_mask_c             = 0xffff0000;
    r128ctx->regs.plane_3d_mask_c             = 0xffffffff;

    r128ctx->regs.setup_cntl =
	R128_COLOR_GOURAUD         |
	R128_PRIM_TYPE_TRI         |
#if 1
	/* FIXME: Let r128 multiply? */
	R128_TEXTURE_ST_MULT_W     |
#else
	/* FIXME: Or, pre multiply? */
	R128_TEXTURE_ST_DIRECT     |
#endif
	R128_STARTING_VERTEX_1     |
	R128_ENDING_VERTEX_3       |
	R128_SU_POLY_LINE_NOT_LAST |
	R128_SUB_PIX_4BITS;

    r128ctx->regs.pm4_vc_fpu_setup =
	R128_FRONT_DIR_CCW         |
	R128_BACKFACE_SOLID        |
	R128_FRONTFACE_SOLID       |
	R128_FPU_COLOR_GOURAUD     |
	R128_FPU_SUB_PIX_4BITS     |
	R128_FPU_MODE_3D           |
	R128_TRAP_BITS_DISABLE     |
	R128_XFACTOR_2             |
	R128_YFACTOR_2             |
	R128_FLAT_SHADE_VERTEX_OGL |
	R128_FPU_ROUND_TRUNCATE    |
	R128_WM_SEL_8DW;

    r128ctx->regs.fog_3d_table_start   = 0x00000000;
    r128ctx->regs.fog_3d_table_end     = 0xffffffff;
    r128ctx->regs.fog_3d_table_density = 0x00000000;

    r128ctx->regs.window_xy_offset     = 0x00000000;

    r128ctx->regs.dp_write_mask        = 0xffffffff;

    r128ctx->regs.pc_gui_ctlstat       = R128_PC_FLUSH_GUI;

    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
    r128ctx->dirty_context |= R128_CTX_ALL_DIRTY;
}

/* Load the current context's state into the hardware */
/* NOTE: This function is only called while holding the hardware lock */
static void r128LoadContext(r128ContextPtr r128ctx)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;
    int            i;
    int            tex_size_pitch_done = GL_FALSE;

#if 0
    r128ctx->dirty_context = R128_ALL_DIRTY;
#endif

#if 1
    /* FIXME: Why do these need to be updated even when they don't change? */
    r128ctx->dirty_context |= (R128_CTX_MISC |
			       R128_CTX_ENGINESTATE |
			       R128_CTX_ALPHASTATE);
#endif

#if 1
    /* FIXME: Is this _really_ needed? */
    if (r128ctx->dirty_context) R128CCEWaitForIdle(r128ctx->r128Screen);
#endif

#if !FLUSH_VB_ON_STATE_CHANGE
    /* FIXME: It might make sense to do this here instead of flushing
       immediately in each state setting routine. */
    /* FIXME: Is this _really_ necessary?  It slows down rendering, and
       it seems like state changes shouldn't take effect until after the
       VB has completed rendering. */
    if (r128ctx->dirty_context) R128_FLUSH_VB(r128ctx);
#endif

    if (r128ctx->dirty_context & R128_CTX_MISC) {
	R128CCE_WAIT_LOCKED(3);
	R128CCE1(R128_CCE_PACKET1, R128_SCALE_3D_CNTL, R128_DP_WRITE_MASK);
	R128CCE(r128ctx->regs.scale_3d_cntl);
	R128CCE(r128ctx->regs.dp_write_mask);

	R128CCE_WAIT_LOCKED(3);
	R128CCE0(R128_CCE_PACKET0, R128_DST_PITCH_OFFSET_C, 1);
	R128CCE(r128ctx->regs.dst_pitch_offset_c);
	R128CCE(r128ctx->regs.dp_gui_master_cntl);

	R128CCE_WAIT_LOCKED(3);
	R128CCE0(R128_CCE_PACKET0, R128_TEXTURE_CLR_CMP_CLR_C, 1);
	R128CCE(r128ctx->regs.texture_clr_cmp_clr_c);
	R128CCE(r128ctx->regs.texture_clr_cmp_msk_c);

	R128CCE_WAIT_LOCKED(3);
	R128CCE0(R128_CCE_PACKET0, R128_STEN_REF_MASK_C, 1);
	R128CCE(r128ctx->regs.sten_ref_mask_c);
	R128CCE(r128ctx->regs.plane_3d_mask_c);
    }

    if (r128ctx->dirty_context & R128_CTX_ENGINESTATE) {
	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_TEX_CNTL_C, 0);
	R128CCE(r128ctx->regs.tex_cntl_c);
    }

    if (r128ctx->dirty_context & R128_CTX_TEX0STATE) {
	R128CCE_WAIT_LOCKED(4+R128_TEX_MAXLEVELS);
	R128CCE0(R128_CCE_PACKET0, R128_PRIM_TEX_CNTL_C, 2+R128_TEX_MAXLEVELS);
	R128CCE(r128ctx->regs.prim_tex_cntl_c);
	R128CCE(r128ctx->regs.prim_texture_combine_cntl_c);
	R128CCE(r128ctx->regs.tex_size_pitch_c);
	for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	    R128CCE(r128ctx->regs.prim_tex_offset[i]);

	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_PRIM_TEXTURE_BORDER_COLOR_C, 0);
	R128CCE(r128ctx->regs.prim_texture_border_color_c);

	tex_size_pitch_done = GL_TRUE;
    }

    if (r128ctx->dirty_context & R128_CTX_TEX1STATE) {
	if (!tex_size_pitch_done) {
	    R128CCE_WAIT_LOCKED(2);
	    R128CCE0(R128_CCE_PACKET0, R128_TEX_SIZE_PITCH_C, 0);
	    R128CCE(r128ctx->regs.tex_size_pitch_c);
	}

	R128CCE_WAIT_LOCKED(3+R128_TEX_MAXLEVELS);
	R128CCE0(R128_CCE_PACKET0, R128_SEC_TEX_CNTL_C, 1+R128_TEX_MAXLEVELS);
	R128CCE(r128ctx->regs.sec_tex_cntl_c);
	R128CCE(r128ctx->regs.sec_tex_combine_cntl_c);
	for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	    R128CCE(r128ctx->regs.sec_tex_offset[i]);

	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_SEC_TEXTURE_BORDER_COLOR_C, 0);
	R128CCE(r128ctx->regs.sec_texture_border_color_c);

    }

    if (r128ctx->dirty_context & R128_CTX_TEXENVSTATE) {
	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_CONSTANT_COLOR_C, 0);
	R128CCE(r128ctx->regs.constant_color_c);
    }

    if (r128ctx->dirty_context & R128_CTX_FOGSTATE) {
	R128CCE_WAIT_LOCKED(3);
	R128CCE0(R128_CCE_PACKET0, R128_FOG_3D_TABLE_START, 1);
	R128CCE(r128ctx->regs.fog_3d_table_start);
	R128CCE(r128ctx->regs.fog_3d_table_end);

	R128CCE_WAIT_LOCKED(3);
	R128CCE1(R128_CCE_PACKET1,
		 R128_FOG_COLOR_C, R128_FOG_3D_TABLE_DENSITY);
	R128CCE(r128ctx->regs.fog_color_c);
	R128CCE(r128ctx->regs.fog_3d_table_density);
    }

    if (r128ctx->dirty_context & R128_CTX_ZSTENSTATE) {
	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_Z_STEN_CNTL_C, 0);
	R128CCE(r128ctx->regs.z_sten_cntl_c);
    }

    if (r128ctx->dirty_context & R128_CTX_SCISSORS) {
	R128CCE_WAIT_LOCKED(3);
	R128CCE0(R128_CCE_PACKET0, R128_SC_TOP_LEFT_C, 1);
	R128CCE(r128ctx->regs.sc_top_left_c);
	R128CCE(r128ctx->regs.sc_bottom_right_c);
    }

    if (r128ctx->dirty_context & (R128_CTX_ALPHASTATE |
				  R128_CTX_FOGSTATE)) {
	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_MISC_3D_STATE_CNTL_REG, 0);
	R128CCE(r128ctx->regs.misc_3d_state_cntl_reg);
    }

    if (r128ctx->dirty_context & R128_CTX_SETUPSTATE) {
	R128CCE_WAIT_LOCKED(3);
	R128CCE1(R128_CCE_PACKET1, R128_SETUP_CNTL, R128_PM4_VC_FPU_SETUP);
	R128CCE(r128ctx->regs.setup_cntl);
	R128CCE(r128ctx->regs.pm4_vc_fpu_setup);
    }

    if (r128ctx->dirty_context & R128_CTX_WIN_Z_POS) {
	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_WINDOW_XY_OFFSET, 0);
	R128CCE(r128ctx->regs.window_xy_offset);

	R128CCE_WAIT_LOCKED(3);
	R128CCE0(R128_CCE_PACKET0, R128_Z_OFFSET_C, 1);
	R128CCE(r128ctx->regs.z_offset_c);
	R128CCE(r128ctx->regs.z_pitch_c);
    }

    if (r128ctx->dirty_context & R128_CTX_FLUSH_PIX_CACHE) {
	R128CCE_WAIT_LOCKED(2);
	R128CCE0(R128_CCE_PACKET0, R128_PC_GUI_CTLSTAT, 0);
	R128CCE(r128ctx->regs.pc_gui_ctlstat);
    }

    R128CCE_END_LOCKED();

    /* Turn off the texture cache flushing */
    r128ctx->regs.tex_cntl_c     &= ~R128_TEX_CACHE_FLUSH;

    /* Turn off the pixel cache flushing */
    r128ctx->regs.pc_gui_ctlstat &= ~R128_PC_FLUSH_ALL;

    r128ctx->dirty_context = R128_CTX_CLEAN;
}

/* Set a hardware clip rect for drawing to the current color buffer */
/* NOTE: This function is only called while holding the hardware lock */
void r128SetClipRect(r128ContextPtr r128ctx, XF86DRIClipRectPtr pc)
{
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;

    /* FIXME: Use the Rage 128's multiple clip rects */
    R128CCE_WAIT_LOCKED(3);
    R128CCE0(R128_CCE_PACKET0, R128_SC_TOP_LEFT_C, 1);
    R128CCE(((pc->y1   + r128ctx->drawY) << 16)|(pc->x1   + r128ctx->drawX));
    R128CCE(((pc->y2-1 + r128ctx->drawY) << 16)|(pc->x2-1 + r128ctx->drawX));
    R128CCE_END_LOCKED();
}

/* Update the driver's notion of the window position */
/* NOTE: This function is only called while holding the hardware lock */
static void r128UpdateWindowPosition(r128ContextPtr r128ctx)
{
    int x = r128ctx->driDrawable->x + r128ctx->drawX;
    int y = r128ctx->driDrawable->y + r128ctx->drawY;

#if 0
    /* FIXME: This happens during a lock, but is it _really_ needed? */
    R128_FLUSH_VB(r128ctx);
#endif
    r128ctx->regs.window_xy_offset = ((y << R128_WINDOW_Y_SHIFT) |
				      (x << R128_WINDOW_X_SHIFT));

    /* Recalculate the Z buffer offset since we might be drawing to the
       back buffer and window_xy_offset affects both color buffer and
       depth drawing */
    r128ctx->regs.z_offset_c        = ((r128ctx->r128Screen->depthX -
					r128ctx->drawX) *
				       (r128ctx->r128Screen->bpp/8) +
				       (r128ctx->r128Screen->depthY -
					r128ctx->drawY) *
				       r128ctx->r128Screen->fbStride);

    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
    r128ctx->dirty_context |= R128_CTX_WIN_Z_POS;

    r128ctx->needClip = (r128ctx->driDrawable->numClipRects > 1);
}

/* Update the hardware state */
/* NOTE: This function is only called while holding the hardware lock */
static void r128UpdateHWStateLocked(r128ContextPtr r128ctx)
{
    r128ScreenPtr r128Screen = r128ctx->r128Screen;

    if (r128ctx->dirty & R128_REQUIRE_QUIESCENCE)
	R128WaitForIdle(r128Screen);

    /* Update any state that might have changed recently */

    /* Update the clip rects */
    if (r128ctx->dirty & R128_UPDATE_WINPOS)
	r128UpdateWindowPosition(r128ctx);

    /* Update texture state and then upload the images */
    /* Note: Texture images can only be updated after the state has been set */
    if (r128ctx->dirty & R128_UPDATE_TEXSTATE)
	r128UpdateTextureState(r128ctx);
    if (r128ctx->dirty & R128_UPDATE_TEX0IMAGES)
        r128UploadTexImages(r128ctx, r128ctx->CurrentTexObj[0]);
    if (r128ctx->dirty & R128_UPDATE_TEX1IMAGES)
        r128UploadTexImages(r128ctx, r128ctx->CurrentTexObj[1]);

    /* Load the state into the hardware */
    /* Note: This must be done after all other state has been set */
    if (r128ctx->dirty & R128_UPDATE_CONTEXT)
	r128LoadContext(r128ctx);

    r128ctx->dirty = R128_CLEAN;
}

/* Update the hardware state */
void r128UpdateHWState(r128ContextPtr r128ctx)
{
    LOCK_HARDWARE(r128ctx);
    r128UpdateHWStateLocked(r128ctx);
    UNLOCK_HARDWARE(r128ctx);
}

/* Update the driver's state */
/* NOTE: This function is only called while holding the hardware lock */
void r128UpdateState(r128ContextPtr r128ctx, int winMoved)
{
    if (r128ctx->SAREA->ctxOwner != r128ctx->driContext->hHWContext) {
	r128ctx->SAREA->ctxOwner = r128ctx->driContext->hHWContext;
	r128ctx->dirty |= R128_ALL_DIRTY;
    }

    if (r128ctx->SAREA->texAge != r128ctx->lastTexAge) {
#if USE_AGP_TEXTURES
	int sz = 1 << r128ctx->r128Screen->log2AGPTexGran;
#else
	int sz = 1 << r128ctx->r128Screen->log2TexGran;
#endif
	int nr = 0;
	int idx;

	for (idx = r128ctx->SAREA->texList[R128_NR_TEX_REGIONS].prev;
	     idx != R128_NR_TEX_REGIONS && nr < R128_NR_TEX_REGIONS;
	     idx = r128ctx->SAREA->texList[idx].prev, nr++) {

	    /* If switching texturing schemes, then the SAREA might not
               have been properly cleared, so we need to reset the
               global texture LRU. */
#if USE_AGP_TEXTURES
	    if (idx * sz > r128ctx->r128Screen->agpTexSize) {
#else
	    if (idx * sz > r128ctx->r128Screen->textureSize) {
#endif
		nr = R128_NR_TEX_REGIONS;
		break;
	    }

	    if (r128ctx->SAREA->texList[idx].age > r128ctx->lastTexAge)
		r128TexturesGone(r128ctx, idx * sz, sz,
				 r128ctx->SAREA->texList[idx].in_use);
	}

	if (nr == R128_NR_TEX_REGIONS) {
#if USE_AGP_TEXTURES
	    r128TexturesGone(r128ctx, 0, r128ctx->r128Screen->agpTexSize, 0);
#else
	    r128TexturesGone(r128ctx, 0, r128ctx->r128Screen->textureSize, 0);
#endif
	    r128ResetGlobalLRU(r128ctx);
	}

	r128ctx->dirty |= R128_UPDATE_TEX0IMAGES;
	r128ctx->dirty |= R128_UPDATE_TEX1IMAGES;
	r128ctx->lastTexAge = r128ctx->SAREA->texAge;
    }

    if (winMoved) { /* FIXME??: handle window moves */
	r128ctx->dirty |= R128_UPDATE_WINPOS;
    }

    if (r128ctx->dirty) r128UpdateHWStateLocked(r128ctx);
}
