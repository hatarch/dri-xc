/* $XFree86$ */ /* -*- c-basic-offset: 4 -*- */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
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
 *   Keith Whitwell <keithw@valinux.com>
 *
 */

#include "radeon_context.h"
#include "radeon_state.h"
#include "radeon_ioctl.h"
#include "radeon_tris.h"
#include "radeon_vb.h"
#include "radeon_tex.h"

#include "mmath.h"
#include "pb.h"
#include "enums.h"

/* =============================================================
 * Alpha blending
 */

static void radeonUpdateAlphaMode( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    CARD32 a = radeon_ctx->setup.pp_misc;
    CARD32 p = radeon_ctx->setup.pp_cntl;
    CARD32 b = radeon_ctx->setup.rb3d_blendcntl;
    CARD32 c = radeon_ctx->setup.rb3d_cntl;

    if ( ctx->Color.AlphaEnabled ) {
	GLubyte ref = ctx->Color.AlphaRef;

	a &= ~(RADEON_ALPHA_TEST_OP_MASK | RADEON_REF_ALPHA_MASK);

	switch ( ctx->Color.AlphaFunc ) {
	case GL_NEVER:
	    a |= RADEON_ALPHA_TEST_FAIL;
	    ref = 0;
	    break;
	case GL_LESS:
	    a |= RADEON_ALPHA_TEST_LESS;
	    break;
	case GL_LEQUAL:
	    a |= RADEON_ALPHA_TEST_LEQUAL;
	    break;
	case GL_EQUAL:
	    a |= RADEON_ALPHA_TEST_EQUAL;
	    break;
	case GL_GEQUAL:
	    a |= RADEON_ALPHA_TEST_GEQUAL;
	    break;
	case GL_GREATER:
	    a |= RADEON_ALPHA_TEST_GREATER;
	    break;
	case GL_NOTEQUAL:
	    a |= RADEON_ALPHA_TEST_NEQUAL;
	    break;
	case GL_ALWAYS:
	    a |= RADEON_ALPHA_TEST_PASS;
	    break;
	}

	a |= ref & RADEON_REF_ALPHA_MASK;
	p |= RADEON_ALPHA_TEST_ENABLE;
    } else {
	p &= ~RADEON_ALPHA_TEST_ENABLE;
    }

    if ( ctx->Color.BlendEnabled ) {
	b &= ~(RADEON_SRC_BLEND_MASK | RADEON_DST_BLEND_MASK);

	switch ( ctx->Color.BlendSrcRGB ) {
	case GL_ZERO:
	    b |= RADEON_SRC_BLEND_GL_ZERO;
	    break;
	case GL_ONE:
	    b |= RADEON_SRC_BLEND_GL_ONE;
	    break;
	case GL_DST_COLOR:
	    b |= RADEON_SRC_BLEND_GL_DST_COLOR;
	    break;
	case GL_ONE_MINUS_DST_COLOR:
	    b |= RADEON_SRC_BLEND_GL_ONE_MINUS_DST_COLOR;
	    break;
	case GL_SRC_ALPHA:
	    b |= RADEON_SRC_BLEND_GL_SRC_ALPHA;
	    break;
	case GL_ONE_MINUS_SRC_ALPHA:
	    b |= RADEON_SRC_BLEND_GL_ONE_MINUS_SRC_ALPHA;
	    break;
	case GL_DST_ALPHA:
	    b |= RADEON_SRC_BLEND_GL_DST_ALPHA;
	    break;
	case GL_ONE_MINUS_DST_ALPHA:
	    b |= RADEON_SRC_BLEND_GL_ONE_MINUS_DST_ALPHA;
	    break;
	case GL_SRC_ALPHA_SATURATE:
	    b |= RADEON_SRC_BLEND_GL_SRC_ALPHA_SATURATE;
	    break;
	}

	switch ( ctx->Color.BlendDstRGB ) {
	case GL_ZERO:
	    b |= RADEON_DST_BLEND_GL_ZERO;
	    break;
	case GL_ONE:
	    b |= RADEON_DST_BLEND_GL_ONE;
	    break;
	case GL_SRC_COLOR:
	    b |= RADEON_DST_BLEND_GL_SRC_COLOR;
	    break;
	case GL_ONE_MINUS_SRC_COLOR:
	    b |= RADEON_DST_BLEND_GL_ONE_MINUS_SRC_COLOR;
	    break;
	case GL_SRC_ALPHA:
	    b |= RADEON_DST_BLEND_GL_SRC_ALPHA;
	    break;
	case GL_ONE_MINUS_SRC_ALPHA:
	    b |= RADEON_DST_BLEND_GL_ONE_MINUS_SRC_ALPHA;
	    break;
	case GL_DST_ALPHA:
	    b |= RADEON_DST_BLEND_GL_DST_ALPHA;
	    break;
	case GL_ONE_MINUS_DST_ALPHA:
	    b |= RADEON_DST_BLEND_GL_ONE_MINUS_DST_ALPHA;
	    break;
	}

	c |=  RADEON_ALPHA_BLEND_ENABLE;
    } else {
	c &= ~RADEON_ALPHA_BLEND_ENABLE;
    }

    if ( radeon_ctx->setup.pp_misc != a ) {
	radeon_ctx->setup.pp_misc = a;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_MASKS;
    }
    if ( radeon_ctx->setup.pp_cntl != p ) {
	radeon_ctx->setup.pp_cntl = p;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_MASKS;
    }
    if ( radeon_ctx->setup.rb3d_blendcntl != b ) {
	radeon_ctx->setup.rb3d_blendcntl = b;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_MASKS;
    }
    if ( radeon_ctx->setup.rb3d_cntl != c ) {
	radeon_ctx->setup.rb3d_cntl = c;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_MASKS;
    }
}

static void radeonDDAlphaFunc( GLcontext *ctx, GLenum func, GLclampf ref )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_ALPHA;
}

static void radeonDDBlendEquation( GLcontext *ctx, GLenum mode )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_ALPHA;
}

static void radeonDDBlendFunc( GLcontext *ctx, GLenum sfactor, GLenum dfactor )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_ALPHA;
}

static void radeonDDBlendFuncSeparate( GLcontext *ctx,
				       GLenum sfactorRGB, GLenum dfactorRGB,
				       GLenum sfactorA, GLenum dfactorA )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_ALPHA;
}


/* =============================================================
 * Depth testing
 */

static void radeonUpdateZMode( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    CARD32 z = radeon_ctx->setup.rb3d_zstencilcntl;
    CARD32 c = radeon_ctx->setup.rb3d_cntl;

    if ( ctx->Depth.Test ) {
	z &= ~RADEON_Z_TEST_MASK;

	switch ( ctx->Depth.Func ) {
	case GL_NEVER:
	    z |= RADEON_Z_TEST_NEVER;
	    break;
	case GL_ALWAYS:
	    z |= RADEON_Z_TEST_ALWAYS;
	    break;
	case GL_LESS:
	    z |= RADEON_Z_TEST_LESS;
	    break;
	case GL_LEQUAL:
	    z |= RADEON_Z_TEST_LEQUAL;
	    break;
	case GL_EQUAL:
	    z |= RADEON_Z_TEST_EQUAL;
	    break;
	case GL_GEQUAL:
	    z |= RADEON_Z_TEST_GEQUAL;
	    break;
	case GL_GREATER:
	    z |= RADEON_Z_TEST_GREATER;
	    break;
	case GL_NOTEQUAL:
	    z |= RADEON_Z_TEST_NEQUAL;
	    break;
	}

	c |=  RADEON_Z_ENABLE;
    } else {
	c &= ~RADEON_Z_ENABLE;
    }

    if ( ctx->Depth.Mask ) {
	z |=  RADEON_Z_WRITE_ENABLE;
    } else {
	z &= ~RADEON_Z_WRITE_ENABLE;
    }

    if ( radeon_ctx->setup.rb3d_zstencilcntl != z ) {
	radeon_ctx->setup.rb3d_zstencilcntl = z;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
    }
    if ( radeon_ctx->setup.rb3d_cntl != c ) {
	radeon_ctx->setup.rb3d_cntl = c;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
    }
}

static void radeonDDDepthFunc( GLcontext *ctx, GLenum func )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_DEPTH;
}

static void radeonDDDepthMask( GLcontext *ctx, GLboolean flag )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_DEPTH;
}

static void radeonDDClearDepth( GLcontext *ctx, GLclampd d )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    switch ( radeon_ctx->DepthSize ) {
    case 16:
	radeon_ctx->ClearDepth = d * 0x0000ffff;
	break;
    case 24:
	radeon_ctx->ClearDepth = d * 0x00ffffff;
	break;
    case 32:
	radeon_ctx->ClearDepth = d * 0xffffffff;
	break;
    }
}


/* =============================================================
 * Fog
 */

static void radeonUpdateFogAttrib( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    CARD32 p = radeon_ctx->setup.pp_cntl;
    GLubyte c[4];
    CARD32 col;

    if ( ctx->FogMode == FOG_FRAGMENT ) {
	p |=  RADEON_FOG_ENABLE;
    } else {
	p &= ~RADEON_FOG_ENABLE;
    }

    FLOAT_RGBA_TO_UBYTE_RGBA( c, ctx->Fog.Color );
    col = radeonPackColor( 32, c[0], c[1], c[2], c[3] );

    if ( radeon_ctx->setup.pp_fog_color != col ) {
	radeon_ctx->setup.pp_fog_color = col;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
    }
    if ( radeon_ctx->setup.pp_cntl != p ) {
	radeon_ctx->setup.pp_cntl = p;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
    }
}

static void radeonDDFogfv( GLcontext *ctx, GLenum pname, const GLfloat *param )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_FOG;
}


/* =============================================================
 * Clipping
 */

static void radeonUpdateClipping( GLcontext *ctx )
{
#if 0
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    /* FIXME: This is broken... */
    if ( radeon_ctx->driDrawable ) {
	int x1 = radeon_ctx->driDrawable->x;
	int y1 = radeon_ctx->driDrawable->y;

	int x2 = radeon_ctx->driDrawable->x + radeon_ctx->driDrawable->w - 1;
	int y2 = radeon_ctx->driDrawable->y + radeon_ctx->driDrawable->h - 1;

	if ( x1 < 0 ) x1 = 0;
	if ( y1 < 0 ) y1 = 0;
	if ( x2 < 0 ) x2 = 0;
	if ( y2 < 0 ) y2 = 0;

	radeon_ctx->setup.sc_top_left_c = ((x1 << 0) |
					   (y1 << 16));
	radeon_ctx->setup.sc_bottom_right_c = ((x2 << 0) |
					       (y2 << 16));

	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
    }
#endif
}

static void radeonDDScissor( GLcontext *ctx,
			     GLint x, GLint y, GLsizei w, GLsizei h )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_CLIP;
}


/* =============================================================
 * Culling
 */

static void radeonUpdateCull( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    CARD32 s = radeon_ctx->setup.se_cntl;

    s &= ~RADEON_FFACE_CULL_DIR_MASK;

    switch ( ctx->Polygon.FrontFace ) {
    case GL_CW:
	s |= RADEON_FFACE_CULL_CW;
	break;
    case GL_CCW:
	s |= RADEON_FFACE_CULL_CCW;
	break;
    }

    s &= ~(RADEON_FFACE_CULL_MASK | RADEON_BFACE_CULL_MASK);
    s |= RADEON_FFACE_SOLID | RADEON_BFACE_SOLID;

    if ( ctx->Polygon.CullFlag && ctx->PB->primitive == GL_POLYGON ) {

	switch ( ctx->Polygon.CullFaceMode ) {
	case GL_FRONT:
	    s &= ~RADEON_FFACE_CULL_MASK;
	    s |=  RADEON_FFACE_CULL;
	    break;
	case GL_BACK:
	    s &= ~RADEON_BFACE_CULL_MASK;
	    s |=  RADEON_BFACE_CULL;
	    break;
	case GL_FRONT_AND_BACK:
	    s &= ~(RADEON_FFACE_CULL_MASK | RADEON_BFACE_CULL_MASK);
	    s |=   RADEON_FFACE_CULL      | RADEON_BFACE_CULL;
	    break;
	}
    }

    if ( radeon_ctx->setup.se_cntl != s ) {
	radeon_ctx->setup.se_cntl = s;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_SETUP;
    }
}

static void radeonDDCullFace( GLcontext *ctx, GLenum mode )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_CULL;
}

static void radeonDDFrontFace( GLcontext *ctx, GLenum mode )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_CULL;
}


/* =============================================================
 * Masks
 */

static void radeonUpdateMasks( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    GLuint mask = radeonPackColor( radeon_ctx->BufferSize,
				   ctx->Color.ColorMask[RCOMP],
				   ctx->Color.ColorMask[GCOMP],
				   ctx->Color.ColorMask[BCOMP],
				   ctx->Color.ColorMask[ACOMP] );

    if ( radeon_ctx->setup.rb3d_planemask != mask ) {
	radeon_ctx->setup.rb3d_planemask = mask;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_MASKS;
    }
}

static GLboolean radeonDDColorMask( GLcontext *ctx,
				    GLboolean r, GLboolean g,
				    GLboolean b, GLboolean a )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    FLUSH_BATCH( radeon_ctx );
    radeon_ctx->new_state |= RADEON_NEW_MASKS;

    return GL_TRUE;
}


/* =============================================================
 * Rendering attributes
 *
 * We really don't want to recalculate all this every time we bind a
 * texture.  These things shouldn't change all that often, so it makes
 * sense to break them out of the core texture state update routines.
 */

static void radeonUpdateRenderAttrib( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    CARD32 p = radeon_ctx->setup.pp_cntl;
    CARD32 r = radeon_ctx->setup.rb3d_cntl;

#if 0
    /* This is stored in the PP_TEXFILTER_# register and should go in
       radeon_tex.c */
    CARD32 bias = radeon_ctx->lod_bias & 0xff;;

    p &= ~RADEON_LOD_BIAS_MASK;
    p |= (bias << RADEON_LOD_BIAS_SHIFT);
#endif

    if ( ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR ) {
	p |=  RADEON_SPECULAR_ENABLE;
    } else {
	p &= ~RADEON_SPECULAR_ENABLE;
    }

    if ( ctx->Color.DitherFlag ) {
	r |=  RADEON_DITHER_ENABLE;
    } else {
	r &= ~RADEON_DITHER_ENABLE;
    }

    if ( radeon_ctx->setup.pp_cntl != p ) {
	radeon_ctx->setup.pp_cntl = p;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
    }
    if ( radeon_ctx->setup.rb3d_cntl != r ) {
	radeon_ctx->setup.rb3d_cntl = r;
	radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
    }
}

static void radeonDDLightModelfv( GLcontext *ctx, GLenum pname,
				  const GLfloat *param )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    if ( pname == GL_LIGHT_MODEL_COLOR_CONTROL ) {
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->new_state |= RADEON_NEW_RENDER;
    }
}

static void radeonDDShadeModel( GLcontext *ctx, GLenum mode )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    CARD32 s = radeon_ctx->setup.se_cntl;

    s &= ~RADEON_DIFFUSE_SHADE_MASK;

    switch ( mode ) {
    case GL_FLAT:
	s |= RADEON_DIFFUSE_SHADE_FLAT;
	break;
    case GL_SMOOTH:
	s |= RADEON_DIFFUSE_SHADE_GOURAUD;
	break;
    default:
	return;
    }

    if ( radeon_ctx->setup.se_cntl != s ) {
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->setup.se_cntl = s;

	radeon_ctx->new_state |= RADEON_NEW_CONTEXT;
	radeon_ctx->dirty |= RADEON_UPLOAD_SETUP;
    }
}


/* =============================================================
 * Window position
 */

void radeonUpdateWindow( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
#if 0
    int x = radeon_ctx->driDrawable->x;
    int y = radeon_ctx->driDrawable->y;

    /* FIXME: Enable and use VPORT offset */
    radeon_ctx->setup.window_xy_offset = ((y << RADEON_WINDOW_Y_SHIFT) |
					  (x << RADEON_WINDOW_X_SHIFT));
#endif

    radeon_ctx->setup.rb3d_depthoffset = radeon_ctx->radeonScreen->depthOffset;

    radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
}


/* =============================================================
 * Miscellaneous
 */

static void radeonDDClearColor( GLcontext *ctx,
				GLubyte r, GLubyte g, GLubyte b, GLubyte a )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    radeon_ctx->ClearColor = radeonPackColor( radeon_ctx->radeonScreen->depth,
					      r, g, b, a );
}

static void radeonDDColor( GLcontext *ctx,
			   GLubyte r, GLubyte g, GLubyte b, GLubyte a )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    radeon_ctx->Color = radeonPackColor( radeon_ctx->radeonScreen->depth,
					 r, g, b, a );
}

#if 0
static void radeonDDDither( GLcontext *ctx, GLboolean enable )
{
}
#endif

static void radeonDDLogicOpCode( GLcontext *ctx, GLenum opcode )
{
    if ( ctx->Color.ColorLogicOpEnabled ) {
	radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

	FLUSH_BATCH( radeon_ctx );

	if ( opcode == GL_COPY ) {
	    radeon_ctx->Fallback &= ~RADEON_FALLBACK_LOGICOP;
	} else {
	    radeon_ctx->Fallback |= RADEON_FALLBACK_LOGICOP;
	}
    }
}

static GLboolean radeonDDSetDrawBuffer( GLcontext *ctx, GLenum mode )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    int found = GL_TRUE;

    FLUSH_BATCH( radeon_ctx );

    if ( radeon_ctx->DrawBuffer != mode ) {
	radeon_ctx->DrawBuffer = mode;
	radeon_ctx->Fallback &= ~RADEON_FALLBACK_DRAW_BUFFER;

	switch ( mode ) {
	case GL_FRONT_LEFT:
	    radeon_ctx->drawX      = radeon_ctx->radeonScreen->frontX;
	    radeon_ctx->drawY      = radeon_ctx->radeonScreen->frontY;
	    radeon_ctx->drawOffset = radeon_ctx->radeonScreen->frontOffset;
	    radeon_ctx->drawPitch  = radeon_ctx->radeonScreen->frontPitch;
	    radeon_ctx->readX      = radeon_ctx->radeonScreen->frontX;
	    radeon_ctx->readY      = radeon_ctx->radeonScreen->frontY;
	    break;
	case GL_BACK_LEFT:
	    radeon_ctx->drawX      = radeon_ctx->radeonScreen->backX;
	    radeon_ctx->drawY      = radeon_ctx->radeonScreen->backY;
	    radeon_ctx->drawOffset = radeon_ctx->radeonScreen->backOffset;
	    radeon_ctx->drawPitch  = radeon_ctx->radeonScreen->backPitch;
	    radeon_ctx->readX      = radeon_ctx->radeonScreen->backX;
	    radeon_ctx->readY      = radeon_ctx->radeonScreen->backY;
	    break;
	default:
	    radeon_ctx->Fallback |= RADEON_FALLBACK_DRAW_BUFFER;
	    found = GL_FALSE;
	    break;
	}

	radeon_ctx->setup.rb3d_coloroffset  =
	    (radeon_ctx->drawOffset & RADEON_COLOROFFSET_MASK);
	radeon_ctx->setup.rb3d_colorpitch |=
	    (radeon_ctx->drawPitch & RADEON_COLORPITCH_MASK);
	radeon_ctx->new_state |= RADEON_NEW_WINDOW;
    }

    return found;
}

static void radeonDDSetReadBuffer( GLcontext *ctx,
				   GLframebuffer *colorBuffer,
				   GLenum mode )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    radeon_ctx->Fallback &= ~RADEON_FALLBACK_READ_BUFFER;

    switch ( mode ) {
    case GL_FRONT_LEFT:
	radeon_ctx->readOffset = radeon_ctx->radeonScreen->frontOffset;
	radeon_ctx->readPitch  = radeon_ctx->radeonScreen->frontPitch;
	radeon_ctx->readX      = radeon_ctx->radeonScreen->frontX;
	radeon_ctx->readY      = radeon_ctx->radeonScreen->frontY;
	break;
    case GL_BACK_LEFT:
	radeon_ctx->readOffset = radeon_ctx->radeonScreen->backOffset;
	radeon_ctx->readPitch  = radeon_ctx->radeonScreen->backPitch;
	radeon_ctx->readX      = radeon_ctx->radeonScreen->backX;
	radeon_ctx->readY      = radeon_ctx->radeonScreen->backY;
	break;
    default:
	radeon_ctx->Fallback |= RADEON_FALLBACK_READ_BUFFER;
	break;
    }
}


/* =============================================================
 * Polygon stipple
 */

static void radeonDDPolygonStipple( GLcontext *ctx, const GLubyte *mask )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
#if 0
    CARD32 *stipple = (CARD32 *)mask;
    GLuint i;
#endif

    FLUSH_BATCH( radeon_ctx );
    ctx->Driver.TriangleCaps |= DD_TRI_STIPPLE;

#if 0
    /* FIXME: Implement polygon stipple support */
    radeon_ctx->setup.dp_gui_master_cntl_c &= ~RADEON_GMC_BRUSH_NONE;

    if ( ctx->Polygon.StippleFlag && ctx->PB->primitive == GL_POLYGON ) {
	radeon_ctx->setup.dp_gui_master_cntl_c |=
	    RADEON_GMC_BRUSH_32x32_MONO_FG_LA;
    } else {
	radeon_ctx->setup.dp_gui_master_cntl_c |=
	    RADEON_GMC_BRUSH_SOLID_COLOR;
    }

    LOCK_HARDWARE( radeon_ctx );

    RADEONCP0( RADEON_CP_PACKET0, RADEON_BRUSH_DATA0, 31 );
    for ( i = 0 ; i < 32 ; i++ ) {
	RADEONCP( stipple[i] );
    }
    RADEONCP_SUBMIT_PACKET();

    UNLOCK_HARDWARE( radeon_ctx );
#endif

    radeon_ctx->new_state |= RADEON_NEW_CONTEXT;
    radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
}


/* =============================================================
 * State enable/disable
 */

static void radeonDDEnable( GLcontext *ctx, GLenum cap, GLboolean state )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    switch ( cap ) {
    case GL_ALPHA_TEST:
    case GL_BLEND:
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->new_state |= RADEON_NEW_ALPHA;
	break;

    case GL_CULL_FACE:
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->new_state |= RADEON_NEW_CULL;
	break;

    case GL_DEPTH_TEST:
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->new_state |= RADEON_NEW_DEPTH;
	break;

    case GL_DITHER:
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->new_state |= RADEON_NEW_RENDER;
	break;

    case GL_FOG:
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->new_state |= RADEON_NEW_FOG;
	break;

    case GL_INDEX_LOGIC_OP:
    case GL_COLOR_LOGIC_OP:
	FLUSH_BATCH( radeon_ctx );
	if ( state && ctx->Color.LogicOp != GL_COPY ) {
	    radeon_ctx->Fallback |= RADEON_FALLBACK_LOGICOP;
	} else {
	    radeon_ctx->Fallback &= ~RADEON_FALLBACK_LOGICOP;
	}
	break;

    case GL_SCISSOR_TEST:
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->scissor = state;
	radeon_ctx->new_state |= RADEON_NEW_CLIP;
	break;

    case GL_TEXTURE_1D:
    case GL_TEXTURE_2D:
    case GL_TEXTURE_3D:
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->new_state |= RADEON_NEW_TEXTURE;
	break;

    case GL_POLYGON_STIPPLE:
	if ( (ctx->Driver.TriangleCaps & DD_TRI_STIPPLE) &&
	     ctx->PB->primitive == GL_POLYGON )
	{
	    FLUSH_BATCH( radeon_ctx );
#if 0
	    /* FIXME: Implement polygon stipple support */
	    radeon_ctx->setup.dp_gui_master_cntl_c &= ~RADEON_GMC_BRUSH_NONE;
	    if ( state ) {
		radeon_ctx->setup.dp_gui_master_cntl_c |=
		    RADEON_GMC_BRUSH_32x32_MONO_FG_LA;
	    } else {
		radeon_ctx->setup.dp_gui_master_cntl_c |=
		    RADEON_GMC_BRUSH_SOLID_COLOR;
	    }
#endif
	    radeon_ctx->new_state |= RADEON_NEW_CONTEXT;
	    radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
	}
	break;

    default:
	return;
    }
}


/* =============================================================
 * State initialization, management
 */

static void radeonDDPrintDirty( const char *msg, GLuint state )
{
    fprintf( stderr,
	     "%s: (0x%x) %s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s\n",
	     msg,
	     state,
	     (state & RADEON_UPLOAD_CONTEXT)     ? "context, " : "",
	     (state & RADEON_UPLOAD_VERTFMT)     ? "vertfmt, " : "",
	     (state & RADEON_UPLOAD_LINE)        ? "line, " : "",
	     (state & RADEON_UPLOAD_BUMPMAP)     ? "bumpmap, " : "",
	     (state & RADEON_UPLOAD_MASKS)       ? "masks, " : "",
	     (state & RADEON_UPLOAD_VIEWPORT)    ? "viewport, " : "",
	     (state & RADEON_UPLOAD_SETUP)       ? "setup, " : "",
	     (state & RADEON_UPLOAD_TCL)         ? "tcl, " : "",
	     (state & RADEON_UPLOAD_MISC)        ? "misc, " : "",
	     (state & RADEON_UPLOAD_TEX0)        ? "tex0, " : "",
	     (state & RADEON_UPLOAD_TEX1)        ? "tex1, " : "",
	     (state & RADEON_UPLOAD_TEX2)        ? "tex2, " : "",
	     (state & RADEON_UPLOAD_TEX0IMAGES)  ? "tex0 images, " : "",
	     (state & RADEON_UPLOAD_TEX1IMAGES)  ? "tex1 images, " : "",
	     (state & RADEON_UPLOAD_TEX2IMAGES)  ? "tex2 images, " : "",
	     (state & RADEON_UPLOAD_CLIPRECTS)   ? "cliprects, " : "",
	     (state & RADEON_REQUIRE_QUIESCENCE) ? "quiescence, " : "" );
}

/*
 * Load the current context's state into the hardware.
 *
 * NOTE: Be VERY careful about ensuring the context state is marked for
 * upload, the only place it shouldn't be uploaded is when the setup
 * state has changed in ReducedPrimitiveChange as this comes right after
 * a state update.
 *
 * Blits of any type should always upload the context and masks after
 * they are done.
 */
void radeonEmitHwStateLocked( radeonContextPtr radeon_ctx )
{
    RADEONSAREAPrivPtr sarea = radeon_ctx->sarea;
    radeon_context_regs_t *regs = &(radeon_ctx->setup);
    radeonTexObjPtr t0 = radeon_ctx->CurrentTexObj[0];
    radeonTexObjPtr t1 = radeon_ctx->CurrentTexObj[1];

    if ( 0 ) {
	radeonDDPrintDirty( "radeonEmitHwStateLocked", radeon_ctx->dirty );
    }

    if ( (radeon_ctx->dirty & RADEON_UPLOAD_TEX0IMAGES) && t0 ) {
	radeonUploadTexImages( radeon_ctx, t0 );
    }
    if ( (radeon_ctx->dirty & RADEON_UPLOAD_TEX1IMAGES) && t1 ) {
	radeonUploadTexImages( radeon_ctx, t1 );
    }

    if ( radeon_ctx->dirty & (RADEON_UPLOAD_CONTEXT  |
			      RADEON_UPLOAD_VERTFMT  |
			      RADEON_UPLOAD_LINE     |
			      RADEON_UPLOAD_BUMPMAP  |
			      RADEON_UPLOAD_MASKS    |
			      RADEON_UPLOAD_VIEWPORT |
			      RADEON_UPLOAD_SETUP    |
			      RADEON_UPLOAD_TCL      |
			      RADEON_UPLOAD_MISC     |
			      RADEON_UPLOAD_TEX0) ) {
	memcpy( &sarea->ContextState, regs, sizeof(sarea->ContextState) );
    }

    if ( (radeon_ctx->dirty & RADEON_UPLOAD_TEX0) && t0 ) {
	memcpy( &sarea->TexState[0], &t0->setup, sizeof(sarea->TexState[0]) );
    }

    if ( (radeon_ctx->dirty & RADEON_UPLOAD_TEX1) && t1 ) {
	memcpy( &sarea->TexState[1], &t1->setup, sizeof(sarea->TexState[1]) );
    }

    sarea->vertsize = radeon_ctx->vertsize;
    sarea->vc_format = radeon_ctx->vc_format;

#if 0
    /* Turn off the texture cache flushing */
    radeon_ctx->setup.tex_cntl_c &= ~RADEON_TEX_CACHE_FLUSH;
#endif

    sarea->dirty |= radeon_ctx->dirty;
    radeon_ctx->dirty &= RADEON_UPLOAD_CLIPRECTS;
}

static void radeonDDPrintState( const char *msg, GLuint flags )
{
    fprintf( stderr,
	     "%s: (0x%x) %s%s%s%s%s%s%s%s%s\n",
	     msg,
	     flags,
	     (flags & RADEON_NEW_CONTEXT)	? "context, " : "",
	     (flags & RADEON_NEW_ALPHA)		? "alpha, " : "",
	     (flags & RADEON_NEW_DEPTH)		? "depth, " : "",
	     (flags & RADEON_NEW_FOG)		? "fog, " : "",
	     (flags & RADEON_NEW_CLIP)		? "clip, " : "",
	     (flags & RADEON_NEW_TEXTURE)	? "texture, " : "",
	     (flags & RADEON_NEW_CULL)		? "cull, " : "",
	     (flags & RADEON_NEW_MASKS)		? "masks, " : "",
	     (flags & RADEON_NEW_WINDOW)	? "window, " : "" );
}

/* Update the hardware state */
void radeonDDUpdateHWState( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    int new_state = radeon_ctx->new_state;

    if ( new_state ) {
	FLUSH_BATCH( radeon_ctx );

	radeon_ctx->new_state = 0;

	if ( 0 )
	    radeonDDPrintState( "radeonUpdateHwState", new_state );

	/* Update the various parts of the context's state */
	if ( new_state & RADEON_NEW_ALPHA )
	    radeonUpdateAlphaMode( ctx );

	if ( new_state & RADEON_NEW_DEPTH )
	    radeonUpdateZMode( ctx );

	if ( new_state & RADEON_NEW_FOG )
	    radeonUpdateFogAttrib( ctx );

	if ( new_state & RADEON_NEW_CLIP )
	    radeonUpdateClipping( ctx );

	if ( new_state & RADEON_NEW_CULL )
	    radeonUpdateCull( ctx );

	if ( new_state & RADEON_NEW_MASKS )
	    radeonUpdateMasks( ctx );

	if ( new_state & RADEON_NEW_RENDER )
	    radeonUpdateRenderAttrib( ctx );

	if ( new_state & RADEON_NEW_WINDOW )
	    radeonUpdateWindow( ctx );

	if ( new_state & RADEON_NEW_TEXTURE )
	    radeonUpdateTextureState( ctx );
    }
}

/* This is called when Mesa switches between rendering triangle
 * primitives (such as GL_POLYGON, GL_QUADS, GL_TRIANGLE_STRIP, etc),
 * and lines, points and bitmaps.
 *
 * As the radeon uses triangles to render lines and points, it is
 * necessary to turn off hardware culling when rendering these
 * primitives.
 */
static void radeonDDReducedPrimitiveChange( GLcontext *ctx, GLenum prim )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
    CARD32 s = radeon_ctx->setup.se_cntl;

    s &= ~(RADEON_FFACE_CULL_MASK | RADEON_BFACE_CULL_MASK);
    s |= RADEON_FFACE_SOLID | RADEON_BFACE_SOLID;

    if ( ctx->Polygon.CullFlag && ctx->PB->primitive == GL_POLYGON ) {
	switch ( ctx->Polygon.CullFaceMode ) {
	case GL_FRONT:
	    s &= ~RADEON_FFACE_CULL_MASK;
	    s |=  RADEON_FFACE_CULL;
	    break;
	case GL_BACK:
	    s &= ~RADEON_BFACE_CULL_MASK;
	    s |=  RADEON_BFACE_CULL;
	    break;
	case GL_FRONT_AND_BACK:
	    s &= ~(RADEON_FFACE_CULL_MASK | RADEON_BFACE_CULL_MASK);
	    s |=   RADEON_FFACE_CULL      | RADEON_BFACE_CULL;
	    break;
	}
    }

    if ( radeon_ctx->setup.se_cntl != s ) {
	FLUSH_BATCH( radeon_ctx );
	radeon_ctx->setup.se_cntl = s;

	/* NOTE: Only upload the setup state, everything else has been
	 * uploaded by the usual means already.  Also, note that this is
	 * an optimization (see comment in the kernel's radeon_state.c),
	 * which will not be necessary when/if we use the Radeon's
	 * native point/line support.
	 */
	radeon_ctx->dirty |= RADEON_UPLOAD_SETUP;
    }
}


#define INTERESTED (~(NEW_MODELVIEW |		\
		      NEW_PROJECTION |		\
		      NEW_TEXTURE_MATRIX |	\
		      NEW_USER_CLIP |		\
		      NEW_CLIENT_STATE |	\
		      NEW_TEXTURE_ENABLE))

void radeonDDUpdateState( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    /* Need to do this here to detect texture fallbacks before
     * setting triangle functions.
     */
    if ( radeon_ctx->new_state & RADEON_NEW_TEXTURE ) {
	radeonDDUpdateHWState( ctx );
    }

    if ( 1 /*ctx->NewState & INTERESTED*/ ) {
	radeonDDChooseRenderState( ctx );
	radeonDDChooseRasterSetupFunc( ctx );
    }

    if ( !radeon_ctx->Fallback ) {
	ctx->IndirectTriangles &= ~DD_SW_RASTERIZE;
	ctx->IndirectTriangles |= radeon_ctx->IndirectTriangles;

	ctx->Driver.PointsFunc     = radeon_ctx->PointsFunc;
	ctx->Driver.LineFunc       = radeon_ctx->LineFunc;
	ctx->Driver.TriangleFunc   = radeon_ctx->TriangleFunc;
	ctx->Driver.QuadFunc       = radeon_ctx->QuadFunc;
    }
}


/* Initialize the context's hardware state */
void radeonDDInitState( radeonContextPtr radeon_ctx )
{
    int    color_fmt, depth_fmt;
    float  f;

    switch ( radeon_ctx->BufferSize ) {
    case  8: color_fmt = RADEON_COLOR_FORMAT_RGB332;   break;
    case 15: color_fmt = RADEON_COLOR_FORMAT_ARGB1555; break;
    case 16: color_fmt = RADEON_COLOR_FORMAT_RGB565;   break;
    case 24: color_fmt = RADEON_COLOR_FORMAT_RGB8;     break;
    case 32: color_fmt = RADEON_COLOR_FORMAT_ARGB8888; break;
    default:
	fprintf( stderr, "Error: Unsupported pixel depth %d... exiting\n",
		 radeon_ctx->BufferSize );
	exit( -1 );
    }

    switch ( radeon_ctx->DepthSize ) {
    case 16:
	radeon_ctx->ClearDepth = 0x0000ffff;
	depth_fmt = RADEON_DEPTH_FORMAT_16BIT_INT_Z;
	radeon_ctx->depth_scale = 1.0 / 65536.0;
	break;
    case 24:
	radeon_ctx->ClearDepth = 0x00ffffff;
	depth_fmt = RADEON_DEPTH_FORMAT_24BIT_INT_Z;
	radeon_ctx->depth_scale = 1.0 / 16777216.0;
	break;
    case 32:
	radeon_ctx->ClearDepth = 0xffffffff;
	depth_fmt = RADEON_DEPTH_FORMAT_32BIT_INT_Z;
	radeon_ctx->depth_scale = 1.0 / 4294967296.0;
	break;
    default:
	fprintf( stderr, "Error: Unsupported depth %d... exiting\n",
		 radeon_ctx->DepthSize );
	exit( -1 );
    }

    radeon_ctx->ClearColor = 0x00000000;

    radeon_ctx->RenderIndex  = RADEON_FALLBACK_BIT;
    radeon_ctx->PointsFunc   = NULL;
    radeon_ctx->LineFunc     = NULL;
    radeon_ctx->TriangleFunc = NULL;
    radeon_ctx->QuadFunc     = NULL;

    radeon_ctx->IndirectTriangles = 0;
    radeon_ctx->Fallback = 0;

    if ( radeon_ctx->glCtx->Visual->DBflag ) {
	radeon_ctx->DrawBuffer = GL_BACK_LEFT;
	radeon_ctx->drawOffset = radeon_ctx->readOffset =
	    radeon_ctx->radeonScreen->backOffset;
	radeon_ctx->drawPitch = radeon_ctx->readPitch =
	    radeon_ctx->radeonScreen->backPitch;
    } else {
	radeon_ctx->DrawBuffer = GL_FRONT_LEFT;
	radeon_ctx->drawOffset = radeon_ctx->readOffset =
	    radeon_ctx->radeonScreen->frontOffset;
	radeon_ctx->drawPitch = radeon_ctx->readPitch =
	    radeon_ctx->radeonScreen->frontPitch;
    }

    /* Harware state: */
    radeon_ctx->setup.pp_misc           =
	RADEON_ALPHA_TEST_PASS     |
	RADEON_CHROMA_FUNC_FAIL    |
	RADEON_CHROMA_KEY_NEAREST  |
	RADEON_SHADOW_FUNC_EQUAL   |
	RADEON_SHADOW_PASS_1       |
	RADEON_RIGHT_HAND_CUBE_OGL;
    radeon_ctx->setup.pp_fog_color      =
	(0x00000000 & RADEON_FOG_COLOR_MASK) |
	RADEON_FOG_VERTEX                    |
	RADEON_FOG_USE_DEPTH;
    radeon_ctx->setup.re_solid_color    = 0x00000000;
    radeon_ctx->setup.rb3d_blendcntl    =
	RADEON_SRC_BLEND_GL_ONE  |
	RADEON_DST_BLEND_GL_ZERO;
    radeon_ctx->setup.rb3d_depthoffset  = 0x00000000;
    radeon_ctx->setup.rb3d_depthpitch   =
	(radeon_ctx->radeonScreen->depthPitch & RADEON_DEPTHPITCH_MASK) |
	RADEON_DEPTH_ENDIAN_NO_SWAP;
    radeon_ctx->setup.rb3d_zstencilcntl =
	depth_fmt                  |
	RADEON_Z_TEST_LESS         |
	RADEON_STENCIL_TEST_ALWAYS |
	RADEON_STENCIL_S_FAIL_KEEP |
	RADEON_STENCIL_ZPASS_KEEP  |
	RADEON_STENCIL_ZFAIL_KEEP  |
	RADEON_Z_WRITE_ENABLE;

    radeon_ctx->setup.pp_cntl           = RADEON_ANTI_ALIAS_NONE;
    radeon_ctx->setup.rb3d_cntl         =
	RADEON_Z_ENABLE |
	color_fmt       |
	RADEON_ZBLOCK8;
    radeon_ctx->setup.rb3d_coloroffset  =
	(radeon_ctx->drawOffset & RADEON_COLOROFFSET_MASK);
    radeon_ctx->setup.re_width_height   =
	(2047 << RADEON_RE_WIDTH_SHIFT)  |
	(2047 << RADEON_RE_HEIGHT_SHIFT);
    radeon_ctx->setup.rb3d_colorpitch   =
	(radeon_ctx->drawPitch & RADEON_COLORPITCH_MASK) |
	RADEON_COLOR_ENDIAN_NO_SWAP;
    radeon_ctx->setup.se_cntl           =
	RADEON_FFACE_CULL_CW          |
	RADEON_BFACE_SOLID            |
	RADEON_FFACE_SOLID            |
	RADEON_FLAT_SHADE_VTX_LAST    |
	RADEON_DIFFUSE_SHADE_GOURAUD  |
	RADEON_ALPHA_SHADE_GOURAUD    |
	RADEON_SPECULAR_SHADE_GOURAUD |
	RADEON_FOG_SHADE_GOURAUD      |
	/* RADEON_VPORT_XY_XFORM_ENABLE | */
	RADEON_VTX_PIX_CENTER_OGL     |
	RADEON_ROUND_MODE_TRUNC       |
	RADEON_ROUND_PREC_16TH_PIX;

    radeon_ctx->setup.se_coord_fmt      =
	RADEON_VTX_XY_PRE_MULT_1_OVER_W0  |
	RADEON_VTX_Z_PRE_MULT_1_OVER_W0   |
	RADEON_VTX_ST0_PRE_MULT_1_OVER_W0 |
	RADEON_VTX_ST1_PRE_MULT_1_OVER_W0 |
	RADEON_VTX_ST2_PRE_MULT_1_OVER_W0 |
	RADEON_TEX1_W_ROUTING_USE_Q1;

    radeon_ctx->setup.re_line_pattern   =
	(0x0000 & RADEON_LINE_PATTERN_MASK)     |
	(0 << RADEON_LINE_REPEAT_COUNT_SHIFT)   |
	(0 << RADEON_LINE_PATTERN_START_SHIFT)  |
	RADEON_LINE_PATTERN_LITTLE_BIT_ORDER;
    radeon_ctx->setup.re_line_state     =
	(0 << RADEON_LINE_CURRENT_PTR_SHIFT)   |
	(0 << RADEON_LINE_CURRENT_COUNT_SHIFT);

    radeon_ctx->setup.se_line_width     = 0x00000000;

    radeon_ctx->setup.pp_lum_matrix     = 0x00000000;

    radeon_ctx->setup.pp_rot_matrix_0   = 0x00000000;
    radeon_ctx->setup.pp_rot_matrix_1   = 0x00000000;

    radeon_ctx->setup.rb3d_stencilrefmask =
	(0x00 << RADEON_STENCIL_REF_SHIFT)       |
	(0xff << RADEON_STENCIL_MASK_SHIFT)      |
	(0xff << RADEON_STENCIL_WRITEMASK_SHIFT);
    radeon_ctx->setup.rb3d_ropcntl      = 0x00000000;
    radeon_ctx->setup.rb3d_planemask    = 0xffffffff;

    f = 0.0;
    radeon_ctx->setup.se_vport_xscale   = RADEON_FLOAT_TO_DWORD(f);
    radeon_ctx->setup.se_vport_xoffset  = RADEON_FLOAT_TO_DWORD(f);
    radeon_ctx->setup.se_vport_yscale   = RADEON_FLOAT_TO_DWORD(f);
    radeon_ctx->setup.se_vport_yoffset  = RADEON_FLOAT_TO_DWORD(f);
    radeon_ctx->setup.se_vport_zscale   = RADEON_FLOAT_TO_DWORD(f);
    radeon_ctx->setup.se_vport_zoffset  = RADEON_FLOAT_TO_DWORD(f);

    radeon_ctx->setup.se_cntl_status    =
	RADEON_VC_NO_SWAP;
	/* | RADEON_TCL_BYPASS;*/

#ifdef TCL_ENABLE
    /* FIXME: Obviously these need to be properly initialized */
    radeon_ctx->setup.se_tcl_material_emmissive.red   = 0x00000000;
    radeon_ctx->setup.se_tcl_material_emmissive.green = 0x00000000;
    radeon_ctx->setup.se_tcl_material_emmissive.blue  = 0x00000000;
    radeon_ctx->setup.se_tcl_material_emmissive.alpha = 0x00000000;

    radeon_ctx->setup.se_tcl_material_ambient.red     = 0x00000000;
    radeon_ctx->setup.se_tcl_material_ambient.green   = 0x00000000;
    radeon_ctx->setup.se_tcl_material_ambient.blue    = 0x00000000;
    radeon_ctx->setup.se_tcl_material_ambient.alpha   = 0x00000000;

    radeon_ctx->setup.se_tcl_material_diffuse.red     = 0x00000000;
    radeon_ctx->setup.se_tcl_material_diffuse.green   = 0x00000000;
    radeon_ctx->setup.se_tcl_material_diffuse.blue    = 0x00000000;
    radeon_ctx->setup.se_tcl_material_diffuse.alpha   = 0x00000000;

    radeon_ctx->setup.se_tcl_material_specular.red    = 0x00000000;
    radeon_ctx->setup.se_tcl_material_specular.green  = 0x00000000;
    radeon_ctx->setup.se_tcl_material_specular.blue   = 0x00000000;
    radeon_ctx->setup.se_tcl_material_specular.alpha  = 0x00000000;

    radeon_ctx->setup.se_tcl_shininess                = 0x00000000;
    radeon_ctx->setup.se_tcl_output_vtx_fmt           = 0x00000000;
    radeon_ctx->setup.se_tcl_output_vtx_sel           = 0x00000000;
    radeon_ctx->setup.se_tcl_matrix_select_0          = 0x00000000;
    radeon_ctx->setup.se_tcl_matrix_select_1          = 0x00000000;
    radeon_ctx->setup.se_tcl_ucp_vert_blend_ctl       = 0x00000000;
    radeon_ctx->setup.se_tcl_texture_proc_ctl         = 0x00000000;
    radeon_ctx->setup.se_tcl_light_model_ctl          = 0x00000000;
    for (i = 0; i < 4; i++)
	radeon_ctx->setup.se_tcl_per_light_ctl[i]     = 0x00000000;
#endif

    radeon_ctx->setup.re_top_left       =
	(0 << RADEON_RE_LEFT_SHIFT) |
	(0 << RADEON_RE_TOP_SHIFT);
    radeon_ctx->setup.re_misc           =
	(0 << RADEON_STIPPLE_X_OFFSET_SHIFT) |
	(0 << RADEON_STIPPLE_Y_OFFSET_SHIFT) |
	RADEON_STIPPLE_LITTLE_BIT_ORDER;

    radeon_ctx->new_state = RADEON_NEW_ALL;
}

/* Initialize the driver's state functions */
void radeonDDInitStateFuncs( GLcontext *ctx )
{
    ctx->Driver.UpdateState		= radeonDDUpdateState;

    ctx->Driver.ClearIndex		= NULL;
    ctx->Driver.ClearColor		= radeonDDClearColor;
    ctx->Driver.Index			= NULL;
    ctx->Driver.Color			= radeonDDColor;
    ctx->Driver.SetDrawBuffer		= radeonDDSetDrawBuffer;
    ctx->Driver.SetReadBuffer		= radeonDDSetReadBuffer;

    ctx->Driver.IndexMask		= NULL;
    ctx->Driver.ColorMask		= radeonDDColorMask;
    ctx->Driver.LogicOp			= NULL;
#if 0
    ctx->Driver.Dither			= radeonDDDither;
#else
    ctx->Driver.Dither			= NULL;
#endif

    ctx->Driver.NearFar			= NULL;

    ctx->Driver.RenderStart		= radeonDDUpdateHWState;
    ctx->Driver.RenderFinish		= NULL;
    ctx->Driver.RasterSetup		= NULL;

    ctx->Driver.RenderVBClippedTab	= NULL;
    ctx->Driver.RenderVBCulledTab	= NULL;
    ctx->Driver.RenderVBRawTab		= NULL;

    ctx->Driver.ReducedPrimitiveChange	= radeonDDReducedPrimitiveChange;
    ctx->Driver.MultipassFunc		= NULL;

    ctx->Driver.AlphaFunc		= radeonDDAlphaFunc;
    ctx->Driver.BlendEquation		= radeonDDBlendEquation;
    ctx->Driver.BlendFunc		= radeonDDBlendFunc;
    ctx->Driver.BlendFuncSeparate	= radeonDDBlendFuncSeparate;
    ctx->Driver.ClearDepth		= radeonDDClearDepth;
    ctx->Driver.CullFace		= radeonDDCullFace;
    ctx->Driver.FrontFace		= radeonDDFrontFace;
    ctx->Driver.DepthFunc		= radeonDDDepthFunc;
    ctx->Driver.DepthMask		= radeonDDDepthMask;
    ctx->Driver.DepthRange		= NULL;
    ctx->Driver.Enable			= radeonDDEnable;
    ctx->Driver.Fogfv			= radeonDDFogfv;
    ctx->Driver.Hint			= NULL;
    ctx->Driver.Lightfv			= NULL;
    ctx->Driver.LightModelfv		= radeonDDLightModelfv;
    ctx->Driver.LogicOpcode		= radeonDDLogicOpCode;
    ctx->Driver.PolygonMode		= NULL;
    ctx->Driver.PolygonStipple		= radeonDDPolygonStipple;
    ctx->Driver.Scissor			= radeonDDScissor;
    ctx->Driver.ShadeModel		= radeonDDShadeModel;
    ctx->Driver.ClearStencil		= NULL;
    ctx->Driver.StencilFunc		= NULL;
    ctx->Driver.StencilMask		= NULL;
    ctx->Driver.StencilOp		= NULL;
    ctx->Driver.Viewport		= NULL;
}
