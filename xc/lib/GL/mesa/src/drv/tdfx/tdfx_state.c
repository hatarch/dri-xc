/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "types.h"
#include "pb.h"

#include "dri_glide.h"

#include "tdfx_context.h"
#include "tdfx_state.h"
#include "tdfx_vb.h"
#include "tdfx_tex.h"
#include "tdfx_texman.h"
#include "tdfx_tris.h"
#include "tdfx_render.h"



/* =============================================================
 * Alpha blending
 */

static void tdfxUpdateAlphaMode( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GrCmpFnc_t func;
   GrAlphaBlendFnc_t srcRGB, dstRGB, srcA, dstA;
   GrAlpha_t ref = ctx->Color.AlphaRef;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s()\n", __FUNCTION__ );
   }

   if ( ctx->Color.AlphaEnabled ) {
      switch ( ctx->Color.AlphaFunc ) {
      case GL_NEVER:
	 func = GR_CMP_NEVER;
	 break;
      case GL_LESS:
	 func = GR_CMP_LESS;
         break;
      case GL_LEQUAL:
	 func = GR_CMP_LEQUAL;
	 break;
      case GL_EQUAL:
	 func = GR_CMP_EQUAL;
	 break;
      case GL_GEQUAL:
	 func = GR_CMP_GEQUAL;
	 break;
      case GL_GREATER:
	 func = GR_CMP_GREATER;
	 break;
      case GL_NOTEQUAL:
	 func = GR_CMP_NOTEQUAL;
	 break;
      case GL_ALWAYS:
      default:
	 func = GR_CMP_ALWAYS;
	 break;
      }
   } else {
      func = GR_CMP_ALWAYS;
   }

   if ( ctx->Color.BlendEnabled ) {
      switch ( ctx->Color.BlendSrcRGB ) {
      case GL_ZERO:
	 srcRGB = GR_BLEND_ZERO;
	 break;
      case GL_ONE:
      default:
	 srcRGB = GR_BLEND_ONE;
	 break;
      case GL_DST_COLOR:
	 srcRGB = GR_BLEND_DST_COLOR;
	 break;
      case GL_ONE_MINUS_DST_COLOR:
	 srcRGB = GR_BLEND_ONE_MINUS_DST_COLOR;
	 break;
      case GL_SRC_ALPHA:
	 srcRGB = GR_BLEND_SRC_ALPHA;
	 break;
      case GL_ONE_MINUS_SRC_ALPHA:
	 srcRGB = GR_BLEND_ONE_MINUS_SRC_ALPHA;
	 break;
      case GL_DST_ALPHA:
	 srcRGB = GR_BLEND_DST_ALPHA;
	 break;
      case GL_ONE_MINUS_DST_ALPHA:
	 srcRGB = GR_BLEND_ONE_MINUS_DST_ALPHA;
	 break;
      case GL_SRC_ALPHA_SATURATE:
	 srcRGB = GR_BLEND_ALPHA_SATURATE;
	 break;
      }

      switch ( ctx->Color.BlendSrcA ) {
      case GL_ZERO:
	 srcA = GR_BLEND_ZERO;
	 break;
      case GL_ONE:
      default:
	 srcA = GR_BLEND_ONE;
	 break;
      case GL_DST_COLOR:
	 srcA = GR_BLEND_DST_COLOR;
	 break;
      case GL_ONE_MINUS_DST_COLOR:
	 srcA = GR_BLEND_ONE_MINUS_DST_COLOR;
	 break;
      case GL_SRC_ALPHA:
	 srcA = GR_BLEND_SRC_ALPHA;
	 break;
      case GL_ONE_MINUS_SRC_ALPHA:
	 srcA = GR_BLEND_ONE_MINUS_SRC_ALPHA;
	 break;
      case GL_DST_ALPHA:
	 srcA = GR_BLEND_DST_ALPHA;
	 break;
      case GL_ONE_MINUS_DST_ALPHA:
	 srcA = GR_BLEND_ONE_MINUS_DST_ALPHA;
	 break;
      case GL_SRC_ALPHA_SATURATE:
	 srcA = GR_BLEND_ALPHA_SATURATE;
	 break;
      }

      switch ( ctx->Color.BlendDstRGB ) {
      case GL_ZERO:
      default:
	 dstRGB = GR_BLEND_ZERO;
	 break;
      case GL_ONE:
	 dstRGB = GR_BLEND_ONE;
	 break;
      case GL_SRC_COLOR:
	 dstRGB = GR_BLEND_SRC_COLOR;
	 break;
      case GL_ONE_MINUS_SRC_COLOR:
	 dstRGB = GR_BLEND_ONE_MINUS_SRC_COLOR;
	 break;
      case GL_SRC_ALPHA:
	 dstRGB = GR_BLEND_SRC_ALPHA;
	 break;
      case GL_ONE_MINUS_SRC_ALPHA:
	 dstRGB = GR_BLEND_ONE_MINUS_SRC_ALPHA;
	 break;
      case GL_DST_ALPHA:
	 dstRGB = GR_BLEND_DST_ALPHA;
	 break;
      case GL_ONE_MINUS_DST_ALPHA:
	 dstRGB = GR_BLEND_ONE_MINUS_DST_ALPHA;
	 break;
      }

      switch ( ctx->Color.BlendDstA ) {
      case GL_ZERO:
      default:
	 dstA = GR_BLEND_ZERO;
	 break;
      case GL_ONE:
	 dstA = GR_BLEND_ONE;
	 break;
      case GL_SRC_COLOR:
	 dstA = GR_BLEND_SRC_COLOR;
	 break;
      case GL_ONE_MINUS_SRC_COLOR:
	 dstA = GR_BLEND_ONE_MINUS_SRC_COLOR;
	 break;
      case GL_SRC_ALPHA:
	 dstA = GR_BLEND_SRC_ALPHA;
	 break;
      case GL_ONE_MINUS_SRC_ALPHA:
	 dstA = GR_BLEND_ONE_MINUS_SRC_ALPHA;
	 break;
      case GL_DST_ALPHA:
	 dstA = GR_BLEND_DST_ALPHA;
	 break;
      case GL_ONE_MINUS_DST_ALPHA:
	 dstA = GR_BLEND_ONE_MINUS_DST_ALPHA;
	 break;
      }
   } else {
      /* blend disabled */
      srcRGB = GR_BLEND_ONE;
      dstRGB = GR_BLEND_ZERO;
      srcA = GR_BLEND_ONE;
      dstA = GR_BLEND_ZERO;
   }

   if ( fxMesa->Color.AlphaFunc != func ) {
      fxMesa->Color.AlphaFunc = func;
      fxMesa->dirty |= TDFX_UPLOAD_ALPHA_TEST;
   }
   if ( fxMesa->Color.AlphaRef != ref ) {
      fxMesa->Color.AlphaRef = ref;
      fxMesa->dirty |= TDFX_UPLOAD_ALPHA_REF;
   }

   if ( fxMesa->Color.BlendSrcRGB != srcRGB ||
	fxMesa->Color.BlendDstRGB != dstRGB ||
	fxMesa->Color.BlendSrcA != srcA ||
	fxMesa->Color.BlendDstA != dstA )
   {
      fxMesa->Color.BlendSrcRGB = srcRGB;
      fxMesa->Color.BlendDstRGB = dstRGB;
      fxMesa->Color.BlendSrcA = srcA;
      fxMesa->Color.BlendDstA = dstA;
      fxMesa->dirty |= TDFX_UPLOAD_BLEND_FUNC;
   }
}

static void tdfxDDAlphaFunc( GLcontext *ctx, GLenum func, GLclampf ref )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_ALPHA;
}

static void tdfxDDBlendEquation( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_ALPHA;
}

static void tdfxDDBlendFunc( GLcontext *ctx, GLenum sfactor, GLenum dfactor )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_ALPHA;
}

static void tdfxDDBlendFuncSeparate( GLcontext *ctx,
				     GLenum sfactorRGB, GLenum dfactorRGB,
				     GLenum sfactorA, GLenum dfactorA )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_ALPHA;
}


/* =============================================================
 * Depth testing
 */

static void tdfxUpdateZMode( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   GrDepthBufferMode_t mode;
   GrCmpFnc_t func;
   FxI32 bias;
   FxBool mask;

   bias = (FxI32) (ctx->Polygon.OffsetUnits * TDFX_DEPTH_BIAS_SCALE);

   if ( ctx->Depth.Test ) {
      switch ( ctx->Depth.Func ) {
      case GL_NEVER:
	 func = GR_CMP_NEVER;
	 break;
      case GL_LESS:
	 func = GR_CMP_LESS;
         break;
      case GL_LEQUAL:
	 func = GR_CMP_LEQUAL;
	 break;
      case GL_EQUAL:
	 func = GR_CMP_EQUAL;
	 break;
      case GL_GEQUAL:
	 func = GR_CMP_GEQUAL;
	 break;
      case GL_GREATER:
	 func = GR_CMP_GREATER;
	 break;
      case GL_NOTEQUAL:
	 func = GR_CMP_NOTEQUAL;
	 break;
      case GL_ALWAYS:
      default:
	 func = GR_CMP_ALWAYS;
	 break;
      }

      mode = GR_DEPTHBUFFER_ZBUFFER;
   } else {
      mode = GR_DEPTHBUFFER_ZBUFFER;
      func = GR_CMP_ALWAYS;
   }
   if ( ctx->Depth.Mask ) {
      mask = FXTRUE;
   } else {
      mask = FXFALSE;
   }

   if ( fxMesa->Depth.Mode != mode ) {
      fxMesa->Depth.Mode = mode;
      fxMesa->dirty |= TDFX_UPLOAD_DEPTH_MODE;
   }
   if ( fxMesa->Depth.Bias != bias ) {
      fxMesa->Depth.Bias = bias;
      fxMesa->dirty |= TDFX_UPLOAD_DEPTH_BIAS;
   }
   if ( fxMesa->Depth.Func != func ) {
      fxMesa->Depth.Func = func;
      fxMesa->dirty |= TDFX_UPLOAD_DEPTH_FUNC | TDFX_UPLOAD_DEPTH_MASK;
   }
   if ( fxMesa->Depth.Mask != mask ) {
      fxMesa->Depth.Mask = mask;
      fxMesa->dirty |= TDFX_UPLOAD_DEPTH_MASK;
   }
}

static void tdfxDDDepthFunc( GLcontext *ctx, GLenum func )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_DEPTH;
}

static void tdfxDDDepthMask( GLcontext *ctx, GLboolean flag )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_DEPTH;
}

static void tdfxDDClearDepth( GLcontext *ctx, GLclampd d )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   /* FIXME: is this correct?
    */
   switch ( fxMesa->glVis->DepthBits ) {
   case 16:
      fxMesa->Depth.Clear = d * 0x0000ffff;
      break;
   case 24:
      fxMesa->Depth.Clear= d * 0x00ffffff;
      break;
   case 32:
      fxMesa->Depth.Clear = d * 0xffffffff;
      break;
   }
}



/* =============================================================
 * Stencil
 */


/* Evaluate all stencil state and make the Glide calls.
 */
static GrStencil_t tdfxConvertGLStencilOp( GLenum op )
{
   switch ( op ) {
   case GL_KEEP:
      return GR_STENCILOP_KEEP;
   case GL_ZERO:
      return GR_STENCILOP_ZERO;
   case GL_REPLACE:
      return GR_STENCILOP_REPLACE;
   case GL_INCR:
      return GR_STENCILOP_INCR_CLAMP;
   case GL_DECR:
      return GR_STENCILOP_DECR_CLAMP;
   case GL_INVERT:
      return GR_STENCILOP_INVERT;
   default:
      gl_problem( NULL, "bad stencil op in tdfxConvertGLStencilOp" );
   }
   return GR_STENCILOP_KEEP;   /* never get, silence compiler warning */
}


static void tdfxDDStencilFunc( GLcontext *ctx, GLenum func,
			       GLint ref, GLuint mask )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_STENCIL;
}

static void tdfxDDStencilMask( GLcontext *ctx, GLuint mask )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_STENCIL;
}

static void tdfxDDStencilOp( GLcontext *ctx, GLenum sfail,
			     GLenum zfail, GLenum zpass )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_STENCIL;
}


/* =============================================================
 * Fog - FIXME: This is broken.
 */

static void tdfxUpdateFogAttrib( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GrFogMode_t mode;
   GrColor_t color;

   if ( ctx->Fog.Enabled ) {
      mode = GR_FOG_WITH_TABLE_ON_Q;
   } else {
      mode = GR_FOG_DISABLE;
   }

   color = TDFXPACKCOLOR888((GLubyte)(ctx->Fog.Color[0]*255.0F),
			    (GLubyte)(ctx->Fog.Color[1]*255.0F),
			    (GLubyte)(ctx->Fog.Color[2]*255.0F));

   if ( fxMesa->Fog.Mode != mode ) {
      fxMesa->Fog.Mode = mode;
      fxMesa->dirty |= TDFX_UPLOAD_FOG_MODE;
   }
   if ( fxMesa->Fog.Color != color ) {
      fxMesa->Fog.Color = color;
      fxMesa->dirty |= TDFX_UPLOAD_FOG_COLOR;
   }
   if ( fxMesa->Fog.TableMode != ctx->Fog.Mode ||
	fxMesa->Fog.Density != ctx->Fog.Density ||
	fxMesa->Fog.Near != ctx->Fog.Start ||
	fxMesa->Fog.Far != ctx->Fog.End )
   {
      switch( ctx->Fog.Mode ) {
      case GL_EXP:
	 guFogGenerateExp( fxMesa->Fog.Table, ctx->Fog.Density );
	 break;
      case GL_EXP2:
	 guFogGenerateExp2( fxMesa->Fog.Table, ctx->Fog.Density );
	 break;
      case GL_LINEAR:
	 guFogGenerateLinear( fxMesa->Fog.Table,
			      ctx->Fog.Start, ctx->Fog.End );
	 break;
      }

      fxMesa->Fog.TableMode = ctx->Fog.Mode;
      fxMesa->Fog.Density = ctx->Fog.Density;
      fxMesa->Fog.Near = ctx->Fog.Start;
      fxMesa->Fog.Far = ctx->Fog.End;
      fxMesa->dirty |= TDFX_UPLOAD_FOG_TABLE;
   }
}

static void tdfxDDFogfv( GLcontext *ctx, GLenum pname, const GLfloat *param )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_FOG;
}


/* =============================================================
 * Clipping
 */

static void tdfxUpdateClipping( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   fxMesa->dirty |= TDFX_UPLOAD_CLIP;
}



/* =============================================================
 * Culling
 */

static void tdfxUpdateCull( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GrCullMode_t mode;

   /* XXX Gareth, had to remove PB->primitive check (texcyl demo) */
   if ( ctx->Polygon.CullFlag /*&& ctx->PB->primitive == GL_POLYGON */ ) {
      switch ( ctx->Polygon.CullFaceMode ) {
      case GL_FRONT:
	 if ( ctx->Polygon.FrontFace == GL_CCW ) {
	    mode = GR_CULL_POSITIVE;
	 } else {
	    mode = GR_CULL_NEGATIVE;
	 }
	 break;

      case GL_BACK:
	 if ( ctx->Polygon.FrontFace == GL_CCW ) {
	    mode = GR_CULL_NEGATIVE;
	 } else {
	    mode = GR_CULL_POSITIVE;
	 }
	 break;

      case GL_FRONT_AND_BACK:
      default:
	 mode = GR_CULL_DISABLE;
	 break;
      }
   } else {
      mode = GR_CULL_DISABLE;
   }

   if ( fxMesa->CullMode != mode ) {
      fxMesa->CullMode = mode;
      fxMesa->dirty |= TDFX_UPLOAD_CULL;
   }
}

static void tdfxDDCullFace( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_CULL;
}

static void tdfxDDFrontFace( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_CULL;
}


/* =============================================================
 * Color Attributes
 */

static GLboolean tdfxDDColorMask( GLcontext *ctx,
				  GLboolean r, GLboolean g,
				  GLboolean b, GLboolean a )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );

   if ( fxMesa->Color.ColorMask[RCOMP] != r ||
	fxMesa->Color.ColorMask[GCOMP] != g ||
	fxMesa->Color.ColorMask[BCOMP] != b ||
	fxMesa->Color.ColorMask[ACOMP] != a ) {
      fxMesa->Color.ColorMask[RCOMP] = r;
      fxMesa->Color.ColorMask[GCOMP] = g;
      fxMesa->Color.ColorMask[BCOMP] = b;
      fxMesa->Color.ColorMask[ACOMP] = a;
      fxMesa->dirty |= TDFX_UPLOAD_COLOR_MASK;
   }

   return GL_TRUE;
}

static void tdfxDDColor( GLcontext *ctx,
			 GLubyte r, GLubyte g, GLubyte b, GLubyte a )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GrColor_t color;

   FLUSH_BATCH( fxMesa );

   color = tdfxPackColor( fxMesa->fxScreen->cpp, r, g, b, a );

   if ( fxMesa->Color.MonoColor != color ) {
      fxMesa->Color.MonoColor = color;
      fxMesa->dirty |= TDFX_UPLOAD_CONSTANT_COLOR;
   }
}

static void tdfxDDClearColor( GLcontext *ctx,
			      GLubyte red, GLubyte green,
			      GLubyte blue, GLubyte alpha )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );

   fxMesa->Color.ClearColor = TDFXPACKCOLOR888( red, green, blue );
   fxMesa->Color.ClearAlpha = alpha;
}


/* =============================================================
 * Light Model
 */

static void tdfxDDLightModelfv( GLcontext *ctx, GLenum pname,
				const GLfloat *param )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   if ( pname == GL_LIGHT_MODEL_COLOR_CONTROL ) {
      FLUSH_BATCH( fxMesa );

      fxMesa->Fallback &= ~TDFX_FALLBACK_SPECULAR;

      if ( ctx->Light.Enabled &&
	   ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR ) {
	 fxMesa->Fallback |= TDFX_FALLBACK_SPECULAR;
      }
   }
}

static void tdfxDDShadeModel( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   /* FIXME: Can we implement native flat shading? */
   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_TEXTURE;
}


/* =============================================================
 * Viewport
 */

static void tdfxUpdateViewport( GLcontext *ctx )
{
   /* FIXME: Implement this when we're doing clip coordinates */
}

static void tdfxDDViewport( GLcontext *ctx, GLint x, GLint y,
			    GLsizei w, GLsizei h )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_VIEWPORT;
}

static void tdfxDDNearFar( GLcontext *ctx, GLfloat nearVal, GLfloat farVal )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   FLUSH_BATCH( fxMesa );
   fxMesa->new_state |= TDFX_NEW_VIEWPORT;
}


/* =============================================================
 * Texture
 */

static void
SetupTexEnvNapalm(GLcontext *ctx, FxU32 unit, GLboolean useIteratedRGBA,
                  GLenum envMode, GLenum baseFormat,
                  struct tdfx_texenv *env)
{
    GrTCCUColor_t incomingRGB, incomingAlpha;

    if (useIteratedRGBA) {
        incomingRGB = GR_CMBX_ITRGB;
        incomingAlpha = GR_CMBX_ITALPHA;
    }
    else {
        incomingRGB = GR_CMBX_OTHER_TEXTURE_RGB;
        incomingAlpha = GR_CMBX_OTHER_TEXTURE_ALPHA;
    }

    /* invariant: */
    env->Color.Shift = 0;
    env->Color.Invert = FXFALSE;
    env->Alpha.Shift = 0;
    env->Alpha.Invert = FXFALSE;

    switch (envMode) {
    case GL_REPLACE:
        /* -- Setup RGB combiner */
        if (baseFormat == GL_ALPHA) {
            /* Rv = Rf */
            env->Color.SourceA = incomingRGB;
        }
        else {
            /* Rv = Rt */
            env->Color.SourceA = GR_CMBX_LOCAL_TEXTURE_RGB;
        }
        env->Color.ModeA =  GR_FUNC_MODE_X;
        env->Color.SourceB = GR_CMBX_ZERO;
        env->Color.ModeB = GR_FUNC_MODE_ZERO;
        env->Color.SourceC = GR_CMBX_ZERO;
        env->Color.InvertC = FXTRUE;
        env->Color.SourceD = GR_CMBX_ZERO;
        env->Color.InvertD = FXFALSE;
        /* -- Setup Alpha combiner */
        if (baseFormat == GL_LUMINANCE || baseFormat == GL_RGB) {
            /* Av = Af */
           env->Alpha.SourceC = GR_CMBX_ZERO;
        }
        else {
            /* Av = At */
           env->Alpha.SourceC = GR_CMBX_LOCAL_TEXTURE_ALPHA;
        }
        env->Alpha.SourceA = GR_CMBX_ITALPHA;
        env->Alpha.ModeA = GR_FUNC_MODE_ZERO;
        env->Alpha.SourceB = GR_CMBX_ITALPHA;
        env->Alpha.ModeB = GR_FUNC_MODE_ZERO;
        env->Alpha.InvertC = FXFALSE;
        env->Alpha.SourceD = incomingAlpha;
        env->Alpha.InvertC = FXFALSE;
        break;

    case GL_MODULATE:
        /* -- Setup RGB combiner */
        if (baseFormat == GL_ALPHA) {
            /* Rv = Rf */
           env->Color.SourceC = GR_CMBX_ZERO;
           env->Color.InvertC = FXTRUE;
        }
        else {
            /* Result = Frag * Tex */
           env->Color.SourceC = GR_CMBX_LOCAL_TEXTURE_RGB;
           env->Color.InvertC = FXFALSE;
        }
        env->Color.SourceA = incomingRGB;
        env->Color.ModeA = GR_FUNC_MODE_X;
        env->Color.SourceB = GR_CMBX_ZERO;
        env->Color.ModeB = GR_FUNC_MODE_ZERO;
        env->Color.SourceD = GR_CMBX_ZERO;
        env->Color.InvertD = FXFALSE;
        /* -- Setup Alpha combiner */
        if (baseFormat == GL_LUMINANCE || baseFormat == GL_RGB) {
            /* Av = Af */
           env->Alpha.SourceA = incomingAlpha;
           env->Alpha.SourceC = GR_CMBX_ZERO;
           env->Alpha.InvertC = FXTRUE;
        }
        else {
            /* Av = Af * At */
           env->Alpha.SourceA = GR_CMBX_LOCAL_TEXTURE_ALPHA;
           env->Alpha.SourceC = incomingAlpha;
           env->Alpha.InvertC = FXFALSE;
        }
        env->Alpha.ModeA = GR_FUNC_MODE_X;
        env->Alpha.SourceB = GR_CMBX_ITALPHA;
        env->Alpha.ModeB = GR_FUNC_MODE_ZERO;
        env->Alpha.SourceD = GR_CMBX_ZERO;
        env->Alpha.InvertD = FXFALSE;
        break;

    case GL_DECAL:
        /* -- Setup RGB combiner */
        if (baseFormat == GL_RGB) {
            /* Rv = Rt */
           env->Color.SourceB = GR_CMBX_ZERO;
           env->Color.ModeB = GR_FUNC_MODE_X;
           env->Color.SourceC = GR_CMBX_ZERO;
           env->Color.InvertC = FXTRUE;
           env->Color.SourceD = GR_CMBX_ZERO;
           env->Color.InvertD = FXFALSE;
        }
        else {
            /* Rv = Rf * (1 - At) + Rt * At */
           env->Color.SourceB = incomingRGB;
           env->Color.ModeB = GR_FUNC_MODE_NEGATIVE_X;
           env->Color.SourceC = GR_CMBX_LOCAL_TEXTURE_ALPHA;
           env->Color.InvertC = FXFALSE;
           env->Color.SourceD = GR_CMBX_B;
           env->Color.InvertD = FXFALSE;
        }
        env->Color.SourceA = GR_CMBX_LOCAL_TEXTURE_RGB;
        env->Color.ModeA = GR_FUNC_MODE_X;
        /* -- Setup Alpha combiner */
        /* Av = Af */
        env->Alpha.SourceA = incomingAlpha;
        env->Alpha.ModeA = GR_FUNC_MODE_X;
        env->Alpha.SourceB = GR_CMBX_ITALPHA;
        env->Alpha.ModeB = GR_FUNC_MODE_ZERO;
        env->Alpha.SourceC = GR_CMBX_ZERO;
        env->Alpha.InvertC = FXTRUE;
        env->Alpha.SourceD = GR_CMBX_ZERO;
        env->Alpha.InvertD = FXFALSE;
        break;

    case GL_BLEND:
        /* -- Setup RGB combiner */
        if (baseFormat == GL_ALPHA) {
            /* Rv = Rf */
            env->Color.SourceA = incomingRGB;
            env->Color.ModeA = GR_FUNC_MODE_X;
            env->Color.SourceB = GR_CMBX_ZERO;
            env->Color.ModeB = GR_FUNC_MODE_ZERO;
            env->Color.SourceC = GR_CMBX_ZERO;
            env->Color.InvertC = FXTRUE;
            env->Color.SourceD = GR_CMBX_ZERO;
            env->Color.InvertD = FXFALSE;
        }
        else {
            /* Rv = Rf * (1 - Rt) + Rc * Rt */
            env->Color.SourceA = GR_CMBX_TMU_CCOLOR;
            env->Color.ModeA = GR_FUNC_MODE_X;
            env->Color.SourceB = incomingRGB;
            env->Color.ModeB = GR_FUNC_MODE_NEGATIVE_X;
            env->Color.SourceC = GR_CMBX_LOCAL_TEXTURE_RGB;
            env->Color.InvertC = FXFALSE;
            env->Color.SourceD = GR_CMBX_B;
            env->Color.InvertD = FXFALSE;
        }
        /* -- Setup Alpha combiner */
        if (baseFormat == GL_LUMINANCE || baseFormat == GL_RGB) {
            /* Av = Af */
            env->Alpha.SourceA = incomingAlpha;
            env->Alpha.ModeA = GR_FUNC_MODE_X;
            env->Alpha.SourceB = GR_CMBX_ZERO;
            env->Alpha.ModeB = GR_FUNC_MODE_ZERO;
            env->Alpha.SourceC = GR_CMBX_ZERO;
            env->Alpha.InvertC = FXTRUE;
            env->Alpha.SourceD = GR_CMBX_ZERO;
            env->Alpha.InvertD = FXFALSE;
        }
        else if (baseFormat == GL_INTENSITY) {
            /* Av = Af * (1 - It) + Ac * It */
            env->Alpha.SourceA = GR_CMBX_TMU_CALPHA;
            env->Alpha.ModeA = GR_FUNC_MODE_X;
            env->Alpha.SourceB = incomingAlpha;
            env->Alpha.ModeB = GR_FUNC_MODE_NEGATIVE_X;
            env->Alpha.SourceC = GR_CMBX_LOCAL_TEXTURE_ALPHA;
            env->Alpha.InvertC = FXFALSE;
            env->Alpha.SourceD = GR_CMBX_B;
            env->Alpha.InvertD = FXFALSE;
        }
        else {
            /* Av = Af * At */
            env->Alpha.SourceA = GR_CMBX_LOCAL_TEXTURE_ALPHA;
            env->Alpha.ModeA = GR_FUNC_MODE_X;
            env->Alpha.SourceB = GR_CMBX_ITALPHA;
            env->Alpha.ModeB = GR_FUNC_MODE_ZERO;
            env->Alpha.SourceC = incomingAlpha;
            env->Alpha.InvertC = FXFALSE;
            env->Alpha.SourceD = GR_CMBX_ZERO;
            env->Alpha.InvertD = FXFALSE;
        }
        /* Also have to set up the tex env constant color */
        {
            env->EnvColor[0] = ctx->Texture.Unit[unit].EnvColor[0] * 255.0F;
            env->EnvColor[1] = ctx->Texture.Unit[unit].EnvColor[1] * 255.0F;
            env->EnvColor[2] = ctx->Texture.Unit[unit].EnvColor[2] * 255.0F;
            env->EnvColor[3] = ctx->Texture.Unit[unit].EnvColor[3] * 255.0F;
        }
        break;
    case GL_ADD:
        /* -- Setup RGB combiner */
        if (baseFormat == GL_ALPHA) {
            /* Rv = Rf */
           env->Color.SourceB = GR_CMBX_ZERO;
           env->Color.ModeB = GR_FUNC_MODE_ZERO;
        }
        else {
            /* Rv = Rf + Tt */
           env->Color.SourceB = GR_CMBX_LOCAL_TEXTURE_RGB;
           env->Color.ModeB = GR_FUNC_MODE_X;
        }
        env->Color.SourceA = incomingRGB;
        env->Color.ModeA = GR_FUNC_MODE_X;
        env->Color.SourceC = GR_CMBX_ZERO;
        env->Color.InvertC = FXTRUE;
        env->Color.SourceD = GR_CMBX_ZERO;
        env->Color.InvertD = FXFALSE;
        /* -- Setup Alpha combiner */
        if (baseFormat == GL_LUMINANCE || baseFormat == GL_RGB) {
            /* Av = Af */
           env->Alpha.SourceA = incomingAlpha;
           env->Alpha.SourceB = GR_CMBX_ITALPHA;
           env->Alpha.ModeB = GR_FUNC_MODE_ZERO;
           env->Alpha.SourceC = GR_CMBX_ZERO;
           env->Alpha.InvertC = FXTRUE;

        }
        else if (baseFormat == GL_INTENSITY) {
            /* Av = Af + It */
           env->Alpha.SourceA = incomingAlpha;
           env->Alpha.SourceB = GR_CMBX_LOCAL_TEXTURE_ALPHA;
           env->Alpha.ModeB = GR_FUNC_MODE_X;
           env->Alpha.SourceC = GR_CMBX_ZERO;
           env->Alpha.InvertC = FXTRUE;
        }
        else {
            /* Av = Af * At */
           env->Alpha.SourceA = GR_CMBX_LOCAL_TEXTURE_ALPHA;
           env->Alpha.SourceB = GR_CMBX_ITALPHA;
           env->Alpha.ModeB = GR_FUNC_MODE_ZERO;
           env->Alpha.SourceC = incomingAlpha;
           env->Alpha.InvertC = FXFALSE;
        }
        env->Alpha.ModeA = GR_FUNC_MODE_X;
        env->Alpha.SourceD = GR_CMBX_ZERO;
        env->Alpha.InvertD = FXFALSE;
        break;

    case GL_COMBINE_EXT:
        /* XXX to do someday */

    default:
        gl_problem(ctx, "Bad baseFormat in SetupTexEnvNapalm");
    }

#if 00
    /* setup Color and Alpha combine always the same */
    (*grColorCombineExtPtr)(GR_CMBX_TEXTURE_RGB, GR_FUNC_MODE_X, 
                            GR_CMBX_ZERO, GR_FUNC_MODE_X, 
                            GR_CMBX_ZERO, FXTRUE,
                            GR_CMBX_ZERO, FXFALSE,
                            0, FXFALSE);
    (*grAlphaCombineExtPtr)(GR_CMBX_TEXTURE_ALPHA, GR_FUNC_MODE_X, 
                            GR_CMBX_ZERO, GR_FUNC_MODE_X, 
                            GR_CMBX_ZERO, FXTRUE,
                            GR_CMBX_ZERO, FXFALSE,
                            0, FXFALSE);
#endif
}


static void SetupSingleTexEnvVoodoo3(GLcontext *ctx, int unit,
                                     GLenum envMode, GLenum baseFormat)
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GrCombineLocal_t localc, locala;
   struct tdfx_combine alphaComb, colorComb;

   if (1 /*iteratedRGBA*/)
      localc = locala = GR_COMBINE_LOCAL_ITERATED;
   else
      localc = locala = GR_COMBINE_LOCAL_CONSTANT;

   switch (envMode) {
   case GL_DECAL:
      alphaComb.Function = GR_COMBINE_FUNCTION_LOCAL;
      alphaComb.Factor = GR_COMBINE_FACTOR_NONE;
      alphaComb.Local = locala;
      alphaComb.Other = GR_COMBINE_OTHER_NONE;
      alphaComb.Invert = FXFALSE;
      colorComb.Function = GR_COMBINE_FUNCTION_BLEND;
      colorComb.Factor = GR_COMBINE_FACTOR_TEXTURE_ALPHA;
      colorComb.Local = localc;
      colorComb.Other = GR_COMBINE_OTHER_TEXTURE;
      colorComb.Invert = FXFALSE;
      break;
   case GL_MODULATE:
      alphaComb.Function = GR_COMBINE_FUNCTION_SCALE_OTHER;
      alphaComb.Factor = GR_COMBINE_FACTOR_LOCAL;
      alphaComb.Local = locala;
      alphaComb.Other = GR_COMBINE_OTHER_TEXTURE;
      alphaComb.Invert =FXFALSE;
      if (baseFormat == GL_ALPHA) {
         colorComb.Function = GR_COMBINE_FUNCTION_LOCAL;
         colorComb.Factor = GR_COMBINE_FACTOR_NONE;
         colorComb.Local = localc;
         colorComb.Other = GR_COMBINE_OTHER_NONE;
         colorComb.Invert = FXFALSE;
      }
      else {
         colorComb.Function = GR_COMBINE_FUNCTION_SCALE_OTHER;
         colorComb.Factor = GR_COMBINE_FACTOR_LOCAL;
         colorComb.Local = localc;
         colorComb.Other = GR_COMBINE_OTHER_TEXTURE;
         colorComb.Invert = FXFALSE;
      }
      break;

   case GL_BLEND:
      /* XXX can't do this.  Gareth, how do we go to software path? */
      break;

   case GL_REPLACE:
      if ((baseFormat == GL_RGB) || (baseFormat == GL_LUMINANCE)) {
         alphaComb.Function = GR_COMBINE_FUNCTION_LOCAL;
         alphaComb.Factor = GR_COMBINE_FACTOR_NONE;
         alphaComb.Local = locala;
         alphaComb.Other = GR_COMBINE_OTHER_NONE;
         alphaComb.Invert = FXFALSE;
      }
      else {
         alphaComb.Function = GR_COMBINE_FUNCTION_SCALE_OTHER;
         alphaComb.Factor = GR_COMBINE_FACTOR_ONE;
         alphaComb.Local = locala;
         alphaComb.Other = GR_COMBINE_OTHER_TEXTURE;
         alphaComb.Invert = FXFALSE;
      }
      if (baseFormat == GL_ALPHA) {
         colorComb.Function = GR_COMBINE_FUNCTION_LOCAL;
         colorComb.Factor = GR_COMBINE_FACTOR_NONE;
         colorComb.Local = localc;
         colorComb.Other = GR_COMBINE_OTHER_NONE;
         colorComb.Invert = FXFALSE;
      }
      else {
         colorComb.Function = GR_COMBINE_FUNCTION_SCALE_OTHER;
         colorComb.Factor = GR_COMBINE_FACTOR_ONE;
         colorComb.Local = localc;
         colorComb.Other = GR_COMBINE_OTHER_TEXTURE;
         colorComb.Invert = FXFALSE;
      }
      break;

   case GL_ADD:
      if (baseFormat == GL_ALPHA ||
          baseFormat == GL_LUMINANCE_ALPHA ||
          baseFormat == GL_RGBA) {
         /* product of texel and fragment alpha */
         alphaComb.Function = GR_COMBINE_FUNCTION_SCALE_OTHER;
         alphaComb.Factor = GR_COMBINE_FACTOR_LOCAL;
         alphaComb.Local = locala;
         alphaComb.Other = GR_COMBINE_OTHER_TEXTURE;
         alphaComb.Invert = FXFALSE;
      }
      else if (baseFormat == GL_LUMINANCE || baseFormat == GL_RGB) {
         /* fragment alpha is unchanged */
         alphaComb.Function = GR_COMBINE_FUNCTION_LOCAL;
         alphaComb.Factor = GR_COMBINE_FACTOR_NONE;
         alphaComb.Local = locala;
         alphaComb.Other = GR_COMBINE_OTHER_NONE;
         alphaComb.Invert = FXFALSE;
      }
      else {
         ASSERT(baseFormat == GL_INTENSITY);
         /* sum of texel and fragment alpha */
         alphaComb.Function = GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL,
         alphaComb.Factor = GR_COMBINE_FACTOR_ONE;
         alphaComb.Local = locala;
         alphaComb.Other = GR_COMBINE_OTHER_TEXTURE;
         alphaComb.Invert = FXFALSE;
      }
      if (baseFormat == GL_ALPHA) {
         /* rgb unchanged */
         colorComb.Function = GR_COMBINE_FUNCTION_LOCAL;
         colorComb.Factor = GR_COMBINE_FACTOR_NONE;
         colorComb.Local = localc;
         colorComb.Other = GR_COMBINE_OTHER_NONE;
         colorComb.Invert = FXFALSE;
      }
      else {
         /* sum of texel and fragment rgb */
         colorComb.Function = GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL,
         colorComb.Factor = GR_COMBINE_FACTOR_ONE;
         colorComb.Local = localc;
         colorComb.Other = GR_COMBINE_OTHER_TEXTURE;
         colorComb.Invert = FXFALSE;
      }
      break;

   default:
      printf("unexpected env\n");
   }

   if (colorComb.Function != fxMesa->ColorCombine.Function ||
       colorComb.Factor != fxMesa->ColorCombine.Factor ||
       colorComb.Local != fxMesa->ColorCombine.Local ||
       colorComb.Other != fxMesa->ColorCombine.Other ||
       colorComb.Invert != fxMesa->ColorCombine.Invert) {
      fxMesa->ColorCombine = colorComb;
      fxMesa->dirty |= TDFX_UPLOAD_COLOR_COMBINE;
   }

   if (alphaComb.Function != fxMesa->AlphaCombine.Function ||
       alphaComb.Factor != fxMesa->AlphaCombine.Factor ||
       alphaComb.Local != fxMesa->AlphaCombine.Local ||
       alphaComb.Other != fxMesa->AlphaCombine.Other ||
       alphaComb.Invert != fxMesa->AlphaCombine.Invert) {
      fxMesa->AlphaCombine = alphaComb;
      fxMesa->dirty |= TDFX_UPLOAD_ALPHA_COMBINE;
   }
}


static void SetupDoubleTexEnvVoodoo3(GLcontext *ctx)
{


}


static void tdfxUpdateTextureState( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   /* have to: make bound texture resident, setup Glide tex source,
    * set glide texture color combiners
    */

   if (ctx->Texture.ReallyEnabled == TEXTURE0_2D ||
       ctx->Texture.ReallyEnabled == TEXTURE1_2D ||
       ctx->Texture.ReallyEnabled == (TEXTURE0_2D | TEXTURE1_2D)) {

      if (0/*TDFX_IS_VOODOO5(fxMesa)*/) {
         /* No real special cases - yeah! */
         GLint u;
         for (u = 0; u < ctx->Const.MaxTextureUnits; u++) {
            if (ctx->Texture.Unit[u].ReallyEnabled) {
               struct gl_texture_object *tObj = ctx->Texture.Unit[u].CurrentD[2];
               const tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
               if (!ti->validated)
                  tdfxTexValidate(ctx, tObj);
               if (!ti->isInTM)
                  tdfxTMMoveInTM(fxMesa, tObj, TDFX_TMU0); /* XXX UMA */
               SetupTexEnvNapalm(ctx, u, u==0, ctx->Texture.Unit[u].EnvMode,
                                 tObj->Image[tObj->BaseLevel]->Format,
                                 &fxMesa->TexEnv[u]);

            }
         }
      }
      else {
         /* Voodoo5, Banshee - lots of special cases */
         if (ctx->Texture.ReallyEnabled == TEXTURE0_2D) {
            struct gl_texture_object *tObj = ctx->Texture.Unit[0].CurrentD[2];
            const tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
            const GLenum baseFormat = tObj->Image[tObj->BaseLevel]->Format;
            const GLenum envMode = ctx->Texture.Unit[0].EnvMode;

            if (!ti->validated)
               tdfxTexValidate(ctx, tObj);

            if (!ti->isInTM)
               tdfxTMMoveInTM(fxMesa, tObj, TDFX_TMU0); /* XXX UMA */

            if (fxMesa->TexEnv[0].BaseFormat != baseFormat ||
                fxMesa->TexEnv[0].EnvMode != envMode) {
               SetupSingleTexEnvVoodoo3(ctx, 0, envMode, baseFormat);
               fxMesa->TexEnv[0].BaseFormat = baseFormat;
               fxMesa->TexEnv[0].EnvMode = envMode;
            }

            if (ti->minFilt != fxMesa->TexEnv[0].minFilt ||
                ti->magFilt != fxMesa->TexEnv[0].magFilt ||
                ti->LODblend != fxMesa->TexEnv[0].LODblend ||
                ti->sClamp != fxMesa->TexEnv[0].sClamp ||
                ti->tClamp != fxMesa->TexEnv[0].tClamp ||
                ti->mmMode != fxMesa->TexEnv[0].mmMode) {
               fxMesa->TexEnv[0].minFilt = ti->minFilt;
               fxMesa->TexEnv[0].magFilt = ti->magFilt;
               fxMesa->TexEnv[0].LODblend = ti->LODblend;
               fxMesa->TexEnv[0].sClamp = ti->sClamp;
               fxMesa->TexEnv[0].tClamp = ti->tClamp;
               fxMesa->TexEnv[0].mmMode = ti->mmMode;
               fxMesa->dirty |= TDFX_UPLOAD_TEXTURE_PARAMS;
            }
         }
         else if (ctx->Texture.ReallyEnabled == TEXTURE1_2D) {
            struct gl_texture_object *tObj = ctx->Texture.Unit[1].CurrentD[2];
            const tdfxTexInfo *ti = TDFX_TEXTURE_DATA(tObj);
            const GLenum baseFormat = tObj->Image[tObj->BaseLevel]->Format;
            const GLenum envMode = ctx->Texture.Unit[1].EnvMode;

            if (!ti->validated)
               tdfxTexValidate(ctx, tObj);

            if (!ti->isInTM)
               tdfxTMMoveInTM(fxMesa, tObj, TDFX_TMU1); /* XXX UMA */

            if (fxMesa->TexEnv[0].BaseFormat != baseFormat ||
                fxMesa->TexEnv[0].EnvMode != envMode) {
               SetupSingleTexEnvVoodoo3(ctx, 1, envMode, baseFormat);
               fxMesa->TexEnv[1].BaseFormat = baseFormat;
               fxMesa->TexEnv[1].EnvMode = envMode;
            }

            /* XXX clamp, filter, lodbias */

         }
         else {
            assert(ctx->Texture.ReallyEnabled == (TEXTURE0_2D | TEXTURE1_2D));
            SetupDoubleTexEnvVoodoo3(ctx);
         }
      }

      /* setup color/alpha combine params */
      fxMesa->dirty |= TDFX_UPLOAD_TEXTURE_ENV;
   }
   else {
      /* disable hw texture */
      fxMesa->TexEnv[0].BaseFormat = 0;
      fxMesa->TexEnv[0].EnvMode = 0;
      fxMesa->TexEnv[1].BaseFormat = 0;
      fxMesa->TexEnv[1].EnvMode = 0;

      fxMesa->ColorCombine.Function = GR_COMBINE_FUNCTION_LOCAL;
      fxMesa->ColorCombine.Factor = GR_COMBINE_FACTOR_NONE;
      fxMesa->ColorCombine.Local = GR_COMBINE_LOCAL_ITERATED;
      fxMesa->ColorCombine.Other = GR_COMBINE_OTHER_NONE;
      fxMesa->ColorCombine.Invert = FXFALSE;
      fxMesa->AlphaCombine.Function = GR_COMBINE_FUNCTION_LOCAL;
      fxMesa->AlphaCombine.Factor = GR_COMBINE_FACTOR_NONE;
      fxMesa->AlphaCombine.Local = GR_COMBINE_LOCAL_ITERATED;
      fxMesa->AlphaCombine.Other = GR_COMBINE_OTHER_NONE;
      fxMesa->AlphaCombine.Invert = FXFALSE;
      fxMesa->dirty |= TDFX_UPLOAD_COLOR_COMBINE;
      fxMesa->dirty |= TDFX_UPLOAD_ALPHA_COMBINE;
   }
}


/* =============================================================
 * State enable/disable
 */

static void tdfxDDEnable( GLcontext *ctx, GLenum cap, GLboolean state )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );

   switch ( cap ) {
   case GL_ALPHA_TEST:
   case GL_BLEND:
      FLUSH_BATCH( fxMesa );
      fxMesa->new_state |= TDFX_NEW_ALPHA;
      break;

   case GL_CULL_FACE:
      FLUSH_BATCH( fxMesa );
      fxMesa->new_state |= TDFX_NEW_CULL;
      break;

   case GL_DEPTH_TEST:
      FLUSH_BATCH( fxMesa );
      fxMesa->new_state |= TDFX_NEW_DEPTH;
      break;

   case GL_DITHER:
      FLUSH_BATCH( fxMesa );
      if ( state ) {
	 fxMesa->Color.Dither = GR_DITHER_2x2;
      } else {
	 fxMesa->Color.Dither = GR_DITHER_DISABLE;
      }
      fxMesa->dirty |= TDFX_UPLOAD_DITHER;
      break;

   case GL_FOG:
      FLUSH_BATCH( fxMesa );
      fxMesa->new_state |= TDFX_NEW_FOG;
      break;

   case GL_INDEX_LOGIC_OP:
   case GL_COLOR_LOGIC_OP:
      FLUSH_BATCH( fxMesa );
      if ( state && ctx->Color.LogicOp != GL_COPY ) {
         fxMesa->Fallback |= TDFX_FALLBACK_LOGICOP;
      } else {
         fxMesa->Fallback &= ~TDFX_FALLBACK_LOGICOP;
      }
      break;

   case GL_SCISSOR_TEST:
      FLUSH_BATCH( fxMesa );
      fxMesa->new_state |= TDFX_NEW_CLIP;
      break;

   case GL_STENCIL_TEST:
      FLUSH_BATCH( fxMesa );
      fxMesa->new_state |= TDFX_NEW_STENCIL;
      break;

   case GL_TEXTURE_1D:
   case GL_TEXTURE_2D:
   case GL_TEXTURE_3D:
      FLUSH_BATCH( fxMesa );
      fxMesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   default:
      return;
   }
}







/* Set the buffer used for drawing */
/* XXX support for separate read/draw buffers hasn't been tested */
static GLboolean tdfxDDSetDrawBuffer( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s()\n", __FUNCTION__ );
   }

   FLUSH_BATCH( fxMesa );

   fxMesa->Fallback &= ~TDFX_FALLBACK_BUFFER;

   switch ( mode ) {
   case GL_FRONT_LEFT:
      fxMesa->DrawBuffer = GR_BUFFER_FRONTBUFFER;
      fxMesa->dirty |= TDFX_UPLOAD_RENDER_BUFFER;
      return GL_TRUE;

   case GL_BACK_LEFT:
      fxMesa->DrawBuffer = GR_BUFFER_BACKBUFFER;
      fxMesa->dirty |= TDFX_UPLOAD_RENDER_BUFFER;
      return GL_TRUE;

   case GL_NONE:
      /* FIXME: */
      FX_grColorMaskv( ctx, false4 );
      return GL_TRUE;

   default:
      fxMesa->Fallback |= TDFX_FALLBACK_BUFFER;
      return GL_FALSE;
   }
}


/* Set the buffer used for reading */
/* XXX support for separate read/draw buffers hasn't been tested */
static void tdfxDDSetReadBuffer( GLcontext *ctx,
				 GLframebuffer *buffer, GLenum mode )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   (void) buffer;

   FLUSH_BATCH( fxMesa );

   fxMesa->Fallback &= ~TDFX_FALLBACK_BUFFER;

   switch ( mode ) {
   case GL_FRONT_LEFT:
      fxMesa->ReadBuffer = GR_BUFFER_FRONTBUFFER;
      break;

   case GL_BACK_LEFT:
      fxMesa->ReadBuffer = GR_BUFFER_BACKBUFFER;
      break;

   default:
      fxMesa->Fallback |= TDFX_FALLBACK_BUFFER;
      break;
   }
}


/* This routine is used in managing the lock state, and therefore can't lock */
void tdfxEmitScissorLocked( tdfxContextPtr fxMesa )
{
   GLcontext *ctx = fxMesa->glCtx;
   int xmin, xmax, ymin, ymax;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s()\n", __FUNCTION__ );
   }

   if ( ctx->Scissor.Enabled ) {
      xmin = ctx->Scissor.X;
      xmax = ctx->Scissor.X + ctx->Scissor.Width;
      ymin = ctx->Scissor.Y;
      ymax = ctx->Scissor.Y + ctx->Scissor.Height;
   } else {
      xmin = 0;
      ymin = 0;
      xmax = fxMesa->width;
      ymax = fxMesa->height;
   }
   /* translate to screen coords */
   xmin += fxMesa->x_offset;
   xmax += fxMesa->x_offset;
   ymin += fxMesa->y_delta;
   ymax += fxMesa->y_delta;

   /* intersect scissor region with first clip rect */
   if ( xmin < fxMesa->Scissor.minX ) {
      xmin = fxMesa->Scissor.minX;
   } else if ( xmin > fxMesa->Scissor.maxX ) {
      xmin = fxMesa->Scissor.maxX;
   }

   if ( xmax > fxMesa->Scissor.maxX )
      xmax = fxMesa->Scissor.maxX;

   if ( ymin < fxMesa->screen_height - fxMesa->Scissor.maxY ) {
      ymin = fxMesa->screen_height - fxMesa->Scissor.maxY;
   } else if ( ymin > fxMesa->screen_height - fxMesa->Scissor.minY ) {
      ymin = fxMesa->screen_height - fxMesa->Scissor.minY;
   }

   if ( ymax > fxMesa->screen_height - fxMesa->Scissor.minY )
      ymax = fxMesa->screen_height - fxMesa->Scissor.minY;

   /* prevent wrap-around problems */
   if ( xmax < xmin )
      xmax = xmin;
   if ( ymax < ymin )
      ymax = ymin;

   FX_grClipWindow_NoLock( xmin, ymin, xmax, ymax );
}



/* ================================================================
 * End of new code for a while...
 */

#if 0



static void tdfxSetupScissor( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = (tdfxContextPtr) ctx->DriverCtx;

   if ( !fxMesa->needClip ) {
      LOCK_HARDWARE( fxMesa );
      tdfxEmitScissorLocked( fxMesa );
      UNLOCK_HARDWARE( fxMesa );
   }
}

void tdfxDDScissor(GLcontext * ctx, GLint x, GLint y, GLsizei w, GLsizei h)
{
   FX_CONTEXT(ctx)->new_state |= FX_NEW_SCISSOR;
   ctx->Driver.RenderStart = fxSetupFXUnits;
}





/*
 * This function is called just before any rendering is done.
 * It will validate the stencil parameters.
 */
static void
fxSetupStencilTest(GLcontext * ctx)
{
   tdfxContextPtr fxMesa = FX_CONTEXT(ctx);
   if (fxMesa->haveHwStencil) {
      if (ctx->Stencil.Enabled) {
	 GrStencil_t sfail = fxConvertGLStencilOp(ctx->Stencil.FailFunc);
	 GrStencil_t zfail = fxConvertGLStencilOp(ctx->Stencil.ZFailFunc);
	 GrStencil_t zpass = fxConvertGLStencilOp(ctx->Stencil.ZPassFunc);
	 FX_grStencilOp(fxMesa, sfail, zfail, zpass);
	 FX_grStencilFunc(fxMesa, ctx->Stencil.Function - GL_NEVER,
			  ctx->Stencil.Ref, ctx->Stencil.ValueMask);
	 FX_grStencilMask(fxMesa, ctx->Stencil.WriteMask);
	 FX_grEnable(fxMesa, GR_STENCIL_MODE_EXT);
      }
      else {
	 FX_grDisable(fxMesa, GR_STENCIL_MODE_EXT);
      }
   }
}


/*
 * Set the state so that stencil is either enabled or disabled.
 * This is called from Mesa only.  Glide is invoked at
 * setup time, not now.
 */
static void
fxDDEnableStencil(GLcontext * ctx, GLboolean state)
{
   tdfxContextPtr fxMesa = FX_CONTEXT(ctx);
   (void) state;
   fxMesa->new_state |= FX_NEW_STENCIL;
   ctx->Driver.RenderStart = fxSetupFXUnits;
}


/************************************************************************/
/**************************** Color Mask SetUp **************************/
/************************************************************************/

GLboolean
fxDDColorMask(GLcontext *ctx,
              GLboolean r, GLboolean g, GLboolean b, GLboolean a)
{
   tdfxContextPtr fxMesa = (tdfxContextPtr) ctx->DriverCtx;
   fxMesa->new_state |= FX_NEW_COLOR_MASK;
   ctx->Driver.RenderStart = fxSetupFXUnits;
   (void) r;
   (void) g;
   (void) b;
   (void) a;
   return GL_FALSE;
}

static void
fxSetupColorMask(GLcontext *ctx)
{
   if (ctx->Color.DrawBuffer == GL_NONE) {
      FX_grColorMask(ctx, GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE);
   }
   else {
      tdfxContextPtr fxMesa = FX_CONTEXT(ctx);
      /* XXX need to call grRenderBuffer to work around strange mask bug */
      FX_grRenderBuffer(fxMesa, fxMesa->currentFB);
      FX_grColorMaskv(ctx, ctx->Color.ColorMask);
   }
}


/************************************************************************/
/**************************** Fog Mode SetUp ****************************/
/************************************************************************/

/*
 * This is called during state update in order to update the Glide fog state.
 */
static void
fxSetupFog(GLcontext * ctx)
{
   tdfxContextPtr fxMesa = FX_CONTEXT(ctx);
   if (ctx->Fog.Enabled && ctx->FogMode == FOG_FRAGMENT) {

      /* update fog color */
      GLubyte col[4];
      col[0] = (unsigned int) (255 * ctx->Fog.Color[0]);
      col[1] = (unsigned int) (255 * ctx->Fog.Color[1]);
      col[2] = (unsigned int) (255 * ctx->Fog.Color[2]);
      col[3] = (unsigned int) (255 * ctx->Fog.Color[3]);
      FX_grFogColorValue(fxMesa, FXCOLOR4(col));

      if (fxMesa->fogTableMode != ctx->Fog.Mode ||
	  fxMesa->fogDensity != ctx->Fog.Density ||
	  fxMesa->fogStart != ctx->Fog.Start ||
	  fxMesa->fogEnd != ctx->Fog.End) {
	 /* reload the fog table */
	 switch (ctx->Fog.Mode) {
	 case GL_LINEAR:
	    guFogGenerateLinear(fxMesa->fogTable, ctx->Fog.Start,
				ctx->Fog.End);
	    break;
	 case GL_EXP:
	    guFogGenerateExp(fxMesa->fogTable, ctx->Fog.Density);
	    break;
	 case GL_EXP2:
	    guFogGenerateExp2(fxMesa->fogTable, ctx->Fog.Density);
	    break;
	 default:
	    ;
	 }
	 fxMesa->fogTableMode = ctx->Fog.Mode;
	 fxMesa->fogDensity = ctx->Fog.Density;
	 fxMesa->fogStart = ctx->Fog.Start;
	 fxMesa->fogEnd = ctx->Fog.End;
      }

      FX_grFogTable(fxMesa, fxMesa->fogTable);
      FX_grFogMode(fxMesa, GR_FOG_WITH_TABLE);
   }
   else {
      FX_grFogMode(fxMesa, GR_FOG_DISABLE);
   }
}

void
fxDDFogfv(GLcontext * ctx, GLenum pname, const GLfloat * params)
{
   FX_CONTEXT(ctx)->new_state |= FX_NEW_FOG;
   ctx->Driver.RenderStart = fxSetupFXUnits; /* XXX why is this here? */
}

/************************************************************************/
/************************** Scissor Test SetUp **************************/
/************************************************************************/


/************************************************************************/
/*************************** Cull mode setup ****************************/
/************************************************************************/


void
fxDDCullFace(GLcontext * ctx, GLenum mode)
{
   (void) mode;
   FX_CONTEXT(ctx)->new_state |= FX_NEW_CULL;
   ctx->Driver.RenderStart = fxSetupFXUnits;
}

void
fxDDFrontFace(GLcontext * ctx, GLenum mode)
{
   (void) mode;
   FX_CONTEXT(ctx)->new_state |= FX_NEW_CULL;
   ctx->Driver.RenderStart = fxSetupFXUnits;
}


static void
fxSetupCull(GLcontext * ctx)
{
   tdfxContextPtr fxMesa = FX_CONTEXT(ctx);
   if (ctx->Polygon.CullFlag) {
      switch (ctx->Polygon.CullFaceMode) {
      case GL_BACK:
	 if (ctx->Polygon.FrontFace == GL_CCW)
	    FX_CONTEXT(ctx)->cullMode = GR_CULL_NEGATIVE;
	 else
	    FX_CONTEXT(ctx)->cullMode = GR_CULL_POSITIVE;
	 break;
      case GL_FRONT:
	 if (ctx->Polygon.FrontFace == GL_CCW)
	    FX_CONTEXT(ctx)->cullMode = GR_CULL_POSITIVE;
	 else
	    FX_CONTEXT(ctx)->cullMode = GR_CULL_NEGATIVE;
	 break;
      case GL_FRONT_AND_BACK:
	 FX_CONTEXT(ctx)->cullMode = GR_CULL_DISABLE;
	 break;
      default:
	 break;
      }
   }
   else {
      FX_CONTEXT(ctx)->cullMode = GR_CULL_DISABLE;
   }
   FX_grCullMode(fxMesa, FX_CONTEXT(ctx)->cullMode);
}


/************************************************************************/
/****************************** DD Enable ******************************/
/************************************************************************/

void
fxDDEnable(GLcontext * ctx, GLenum cap, GLboolean state)
{
   tdfxContextPtr fxMesa = FX_CONTEXT(ctx);
   tfxUnitsState *us = &fxMesa->unitsState;

   if (MESA_VERBOSE & VERBOSE_DRIVER) {
      fprintf(stderr, "fxmesa: fxDDEnable(...)\n");
   }

   switch (cap) {
   case GL_ALPHA_TEST:
      if (state != us->alphaTestEnabled) {
	 us->alphaTestEnabled = state;
	 fxMesa->new_state |= FX_NEW_ALPHA;
	 ctx->Driver.RenderStart = fxSetupFXUnits;
      }
      break;
   case GL_BLEND:
      if (state != us->blendEnabled) {
	 us->blendEnabled = state;
	 fxMesa->new_state |= FX_NEW_BLEND;
	 ctx->Driver.RenderStart = fxSetupFXUnits;
      }
      break;
   case GL_DEPTH_TEST:
      fxMesa->new_state |= FX_NEW_DEPTH;
      ctx->Driver.RenderStart = fxSetupFXUnits;
      break;
   case GL_DITHER:
      if (state)
	 FX_grDitherMode(fxMesa, GR_DITHER_4x4);
      else
	 FX_grDitherMode(fxMesa, GR_DITHER_DISABLE);
      break;
   case GL_SCISSOR_TEST:
      fxMesa->new_state |= FX_NEW_SCISSOR;
      ctx->Driver.RenderStart = fxSetupFXUnits;
      break;
   case GL_SHARED_TEXTURE_PALETTE_EXT:
      fxDDTexUseGlbPalette(ctx, state);
      break;
   case GL_FOG:
      fxMesa->new_state |= FX_NEW_FOG;
      ctx->Driver.RenderStart = fxSetupFXUnits;
      break;
   case GL_CULL_FACE:
      fxMesa->new_state |= FX_NEW_CULL;
      ctx->Driver.RenderStart = fxSetupFXUnits;
      break;
   case GL_LINE_SMOOTH:
   case GL_LINE_STIPPLE:
   case GL_POINT_SMOOTH:
   case GL_POLYGON_SMOOTH:
   case GL_TEXTURE_2D:
      fxMesa->new_state |= FX_NEW_TEXTURING;
      ctx->Driver.RenderStart = fxSetupFXUnits;
      break;
   case GL_STENCIL_TEST:
      fxMesa->new_state |= FX_NEW_STENCIL;
      ctx->Driver.RenderStart = fxSetupFXUnits;
      break;
   default:
      ;                       /* no-op */
   }
}


#if 0
/*
  Multipass to do GL_BLEND texture functions
  Cf*(1-Ct) has already been written to the buffer during the first pass
  Cc*Ct gets written during the second pass (in this function)
  Everything gets reset in the third call (in this function)
*/
static GLboolean
fxMultipassBlend(struct vertex_buffer *VB, GLuint pass)
{
   GLcontext *ctx = VB->ctx;
   tdfxContextPtr fxMesa = FX_CONTEXT(ctx);

   switch (pass) {
   case 1:
      /* Add Cc*Ct */
      fxMesa->restoreUnitsState = fxMesa->unitsState;
      if (ctx->Depth.Mask) {
	 /* We don't want to check or change the depth buffers */
	 switch (ctx->Depth.Func) {
	 case GL_NEVER:
	 case GL_ALWAYS:
	    break;
	 default:
	    fxDDDepthFunc(ctx, GL_EQUAL);
	    break;
	 }
	 fxDDDepthMask(ctx, FALSE);
      }
      /*
       * Disable stencil as well.
       */
      if (ctx->Stencil.Enabled) {
	 fxDDEnableStencil(ctx, GL_FALSE);
      }
      /* Enable Cc*Ct mode */
      /* XXX Set the Constant Color ? */
      fxDDEnable(ctx, GL_BLEND, GL_TRUE);
      fxDDBlendFunc(ctx, XXX, XXX);
      fxSetupTextureSingleTMU(ctx, XXX);
      fxSetupBlend(ctx);
      fxSetupDepthTest(ctx);
      break;

   case 2:
      /* Reset everything back to normal */
      fxMesa->unitsState = fxMesa->restoreUnitsState;
      fxMesa->setupdone &= XXX;
      fxSetupTextureSingleTMU(ctx, XXX);
      fxSetupBlend(ctx);
      fxSetupDepthTest(ctx);
      fxSetupStencilText(ctx);
      break;
   }

   return pass == 1;
}
#endif

/************************************************************************/
/******************** Fake Multitexture Support *************************/
/************************************************************************/

/* Its considered cheeky to try to fake ARB multitexture by doing
 * multipass rendering, because it is not possible to emulate the full
 * spec in this way.  The fact is that the voodoo 2 supports only a
 * subset of the possible multitexturing modes, and it is possible to
 * support almost the same subset using multipass blending on the
 * voodoo 1.  In all other cases for both voodoo 1 and 2, we fall back
 * to software rendering, satisfying the spec if not the user.
 */
static GLboolean
fxMultipassTexture(struct vertex_buffer *VB, GLuint pass)
{
   GLcontext *ctx = VB->ctx;
   fxVertex *v = FX_DRIVER_DATA(VB)->verts;
   fxVertex *last = FX_DRIVER_DATA(VB)->last_vert;
   tdfxContextPtr fxMesa = FX_CONTEXT(ctx);

   switch (pass) {
   case 1:
      if (MESA_VERBOSE &
	  (VERBOSE_DRIVER | VERBOSE_PIPELINE | VERBOSE_TEXTURE))
	 fprintf(stderr, "fxmesa: Second texture pass\n");

      for (; v != last; v++) {
	 v->f[S0COORD] = v->f[S1COORD];
	 v->f[T0COORD] = v->f[T1COORD];
      }

      fxMesa->restoreUnitsState = fxMesa->unitsState;
      fxMesa->tmu_source[0] = 1;

      if (ctx->Depth.Mask) {
	 switch (ctx->Depth.Func) {
	 case GL_NEVER:
	 case GL_ALWAYS:
	    break;
	 default:
	    /*fxDDDepthFunc( ctx, GL_EQUAL ); */
	    FX_grDepthBufferFunction(fxMesa, GR_CMP_EQUAL);
	    break;
	 }

	 /*fxDDDepthMask( ctx, GL_FALSE ); */
	 FX_grDepthMask(fxMesa, FXFALSE);
      }
      fxDDEnableStencil(ctx, GL_FALSE);
      if (ctx->Texture.Unit[1].EnvMode == GL_MODULATE) {
	 fxDDEnable(ctx, GL_BLEND, GL_TRUE);
	 fxDDBlendFunc(ctx, GL_DST_COLOR, GL_ZERO);
      }

      fxSetupTextureSingleTMU(ctx, 1);
      fxSetupBlend(ctx);
      fxSetupDepthTest(ctx);
      break;

   case 2:
      /* Restore original state.
       */
      fxMesa->tmu_source[0] = 0;
      fxMesa->unitsState = fxMesa->restoreUnitsState;
      fxMesa->setupdone &= ~SETUP_TMU0;
      fxSetupTextureSingleTMU(ctx, 0);
      fxSetupBlend(ctx);
      fxSetupDepthTest(ctx);
      fxSetupStencilTest(ctx);
      break;
   }

   return pass == 1;
}


/************************************************************************/
/************************** Changes to units state **********************/
/************************************************************************/


/* All units setup is handled under texture setup.
 */
void
fxDDShadeModel(GLcontext * ctx, GLenum mode)
{
   FX_CONTEXT(ctx)->new_state |= FX_NEW_TEXTURING;
   ctx->Driver.RenderStart = fxSetupFXUnits;
}



/************************************************************************/
/****************************** Units SetUp *****************************/
/************************************************************************/
static void
gl_print_fx_state_flags(const char *msg, GLuint flags)
{
   fprintf(stderr,
	   "%s: (0x%x) %s%s%s%s%s%s%s\n",
	   msg,
	   flags,
	   (flags & FX_NEW_TEXTURING) ? "texture, " : "",
	   (flags & FX_NEW_BLEND) ? "blend, " : "",
	   (flags & FX_NEW_ALPHA) ? "alpha, " : "",
	   (flags & FX_NEW_FOG) ? "fog, " : "",
	   (flags & FX_NEW_SCISSOR) ? "scissor, " : "",
	   (flags & FX_NEW_COLOR_MASK) ? "colormask, " : "",
	   (flags & FX_NEW_CULL) ? "cull, " : "");
}

void
fxSetupFXUnits(GLcontext * ctx)
{
   tdfxContextPtr fxMesa = (tdfxContextPtr) ctx->DriverCtx;
   GLuint newstate = fxMesa->new_state;

   if (MESA_VERBOSE & VERBOSE_DRIVER)
      gl_print_fx_state_flags("fxmesa: fxSetupFXUnits", newstate);

   if (newstate) {
      if (newstate & FX_NEW_TEXTURING)
	 fxSetupTexture(ctx);

      if (newstate & FX_NEW_BLEND)
	 fxSetupBlend(ctx);

      if (newstate & FX_NEW_ALPHA)
	 fxSetupAlphaTest(ctx);

      if (newstate & FX_NEW_DEPTH)
	 fxSetupDepthTest(ctx);

      if (newstate & FX_NEW_STENCIL)
	 fxSetupStencilTest(ctx);

      if (newstate & FX_NEW_FOG)
	 fxSetupFog(ctx);

      if (newstate & FX_NEW_SCISSOR)
	 fxSetupScissor(ctx);

      if (newstate & FX_NEW_COLOR_MASK)
	 fxSetupColorMask(ctx);

      if (newstate & FX_NEW_CULL)
	 fxSetupCull(ctx);
      fxMesa->new_state = 0;
/*       ctx->Driver.RenderStart = 0; */
   }
}








static void
fxDDReducedPrimitiveChange(GLcontext * ctx, GLenum prim)
{
   if (ctx->Polygon.CullFlag) {
      if (ctx->PB->primitive != GL_POLYGON) { /* Lines or Points */
	 tdfxContextPtr fxMesa = FX_CONTEXT(ctx);
	 FX_grCullMode(fxMesa, GR_CULL_DISABLE);
	 fxMesa->cullMode = GR_CULL_DISABLE;
      }
   }
}











/* Check if the hardware supports the current context
 *
 * Performs similar work to fxDDChooseRenderState() - should be merged.
 */
static GLboolean
fxIsInHardware(GLcontext * ctx)
{
   tdfxContextPtr fxMesa = (tdfxContextPtr) ctx->DriverCtx;

   if (!ctx->Hint.AllowDrawMem)
      return GL_TRUE;         /* you'll take it and like it */

   if (ctx->Color.BlendEnabled
       && ctx->Color.BlendEquation != GL_FUNC_ADD_EXT) {
      return GL_FALSE;
   }

   if (ctx->Color.ColorLogicOpEnabled && ctx->Color.LogicOp != GL_COPY) {
      return GL_FALSE;
   }

   if (ctx->Light.Enabled &&
       ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR) {
      return GL_FALSE;
   }

   if (ctx->Visual->RedBits < 8 &&
       (ctx->Color.ColorMask[RCOMP] != ctx->Color.ColorMask[GCOMP] ||
	ctx->Color.ColorMask[GCOMP] != ctx->Color.ColorMask[BCOMP])) {
      /* can't individually mask R, G, B in 16bpp/Voodoo3 mode */
      return GL_FALSE;
   }


#if 000
   if (
      ((ctx->Color.BlendEnabled)
       && (ctx->Color.BlendEquation != GL_FUNC_ADD_EXT))
      || ((ctx->Color.ColorLogicOpEnabled)
	  && (ctx->Color.LogicOp != GL_COPY))
      || (ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR)
      ||
      (!((ctx->Color.ColorMask[RCOMP] == ctx->Color.ColorMask[GCOMP])
	 && (ctx->Color.ColorMask[GCOMP] == ctx->Color.ColorMask[BCOMP])
	 && (ctx->Color.ColorMask[ACOMP] == ctx->Color.ColorMask[ACOMP])))
      ) {
      return GL_FALSE;
   }
#endif


   /* Unsupported texture/multitexture cases */

   if (fxMesa->emulateTwoTMUs) {
      if ((ctx->Enabled & (TEXTURE0_3D | TEXTURE1_3D)) ||
	  /* Not very well written ... */
	  ((ctx->Enabled & (TEXTURE0_1D | TEXTURE1_1D)) &&
	   ((ctx->Enabled & (TEXTURE0_2D | TEXTURE1_2D)) !=
	    (TEXTURE0_2D | TEXTURE1_2D)))) {
	 return GL_FALSE;
      }

      if (ctx->Texture.ReallyEnabled & TEXTURE0_2D) {
#if 0
	 if (ctx->Texture.Unit[0].EnvMode == GL_BLEND) {
	    return GL_FALSE;
	 }
#endif
	 if (ctx->Texture.Unit[0].EnvMode == GL_BLEND &&
	     (ctx->Texture.ReallyEnabled & TEXTURE1_2D ||
	      ctx->Texture.Unit[0].EnvColor[0] != 0 ||
	      ctx->Texture.Unit[0].EnvColor[1] != 0 ||
	      ctx->Texture.Unit[0].EnvColor[2] != 0 ||
	      ctx->Texture.Unit[0].EnvColor[3] != 1)) {
	    return GL_FALSE;
	 }
	 if (ctx->Texture.Unit[0].Current->Image[0]->Border > 0)
	    return GL_FALSE;
      }

      if (ctx->Texture.ReallyEnabled & TEXTURE1_2D) {
	 if (ctx->Texture.Unit[1].EnvMode == GL_BLEND)
	    return GL_FALSE;
	 if (ctx->Texture.Unit[1].Current->Image[0]->Border > 0)
	    return GL_FALSE;
      }

      if (MESA_VERBOSE & (VERBOSE_DRIVER | VERBOSE_TEXTURE))
	 fprintf(stderr, "fxMesa: fxIsInHardware, envmode is %s/%s\n",
		 gl_lookup_enum_by_nr(ctx->Texture.Unit[0].EnvMode),
		 gl_lookup_enum_by_nr(ctx->Texture.Unit[1].EnvMode));

      /* KW: This was wrong (I think) and I changed it... which doesn't mean
       * it is now correct...
       */
      if ((ctx->Enabled & (TEXTURE0_1D | TEXTURE0_2D | TEXTURE0_3D)) &&
	  (ctx->Enabled & (TEXTURE1_1D | TEXTURE1_2D | TEXTURE1_3D))) {
	 /* Can't use multipass to blend a multitextured triangle - fall
	  * back to software.
	  */
	 if (!fxMesa->haveTwoTMUs && ctx->Color.BlendEnabled) {
	    return GL_FALSE;
	 }

	 if ((ctx->Texture.Unit[0].EnvMode != ctx->Texture.Unit[1].EnvMode)
	     && (ctx->Texture.Unit[0].EnvMode != GL_MODULATE)
	     && (ctx->Texture.Unit[0].EnvMode != GL_REPLACE)) { /* q2, seems ok... */
	    if (MESA_VERBOSE & VERBOSE_DRIVER)
	       fprintf(stderr,
		       "fxMesa: unsupported multitex env mode\n");
	    return GL_FALSE;
	 }
      }
   }
   else {
      if ((ctx->Enabled & (TEXTURE1_1D | TEXTURE1_2D | TEXTURE1_3D)) ||
	  /* Not very well written ... */
	  ((ctx->Enabled & TEXTURE0_1D) && (!(ctx->Enabled & TEXTURE0_2D)))
	 ) {
	 return GL_FALSE;
      }


      if ((ctx->Texture.ReallyEnabled & TEXTURE0_2D) &&
	  (ctx->Texture.Unit[0].EnvMode == GL_BLEND)) {
	 return GL_FALSE;
      }
   }

   if (ctx->Stencil.Enabled && !fxMesa->haveHwStencil)
      return GL_FALSE;

   return GL_TRUE;
}

#define INTERESTED (~(NEW_MODELVIEW|NEW_PROJECTION|NEW_PROJECTION|NEW_TEXTURE_MATRIX|NEW_USER_CLIP|NEW_CLIENT_STATE|NEW_TEXTURE_ENABLE))

static void
fxDDUpdateDDPointers(GLcontext * ctx)
{
   tdfxContextPtr fxMesa = (tdfxContextPtr) ctx->DriverCtx;
   GLuint new_state = ctx->NewState;

   if (MESA_VERBOSE & (VERBOSE_DRIVER | VERBOSE_STATE))
      fprintf(stderr, "fxmesa: fxDDUpdateDDPointers(...)\n");

   if (new_state & (NEW_RASTER_OPS | NEW_TEXTURING))
      fxMesa->is_in_hardware = fxIsInHardware(ctx);

   if (fxMesa->is_in_hardware) {
      if (fxMesa->new_state)
	 fxSetupFXUnits(ctx);

      if (new_state & INTERESTED) {
	 fxDDChooseRenderState(ctx);
	 fxMesa->RenderVBTables = fxDDChooseRenderVBTables(ctx);
	 fxMesa->RenderVBClippedTab = fxMesa->RenderVBTables[0];
	 fxMesa->RenderVBCulledTab = fxMesa->RenderVBTables[1];
	 fxMesa->RenderVBRawTab = fxMesa->RenderVBTables[2];

	 ctx->Driver.RasterSetup = fxDDChooseSetupFunction(ctx);
      }

      ctx->Driver.PointsFunc = fxMesa->PointsFunc;
      ctx->Driver.LineFunc = fxMesa->LineFunc;
      ctx->Driver.TriangleFunc = fxMesa->TriangleFunc;
      ctx->Driver.QuadFunc = fxMesa->QuadFunc;
   }
   else {
      fxMesa->render_index = FX_FALLBACK;
   }
}

#endif  /* end of old, disabled code */



/* ================================================================
 * Begin new code again
 */


static void tdfxDDReducedPrimitiveChange( GLcontext *ctx, GLenum prim )
{
#if 0
   if ( ctx->Polygon.CullFlag ) {
      if ( ctx->PB->primitive != GL_POLYGON ) {
	 tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

	 grCullMode( GR_CULL_DISABLE );
	 fxMesa->CullMode = GR_CULL_DISABLE;
      }
   }
#endif
}



static void tdfxDDPrintState( const char *msg, GLuint flags )
{
#if 0
   fprintf( stderr,
	    "%s: (0x%x) %s%s%s%s%s%s%s%s%s\n",
	    msg,
	    flags,
	    (flags & TDFX_NEW_CONTEXT)	? "context, " : "",
	    (flags & TDFX_NEW_ALPHA)	? "alpha, " : "",
	    (flags & TDFX_NEW_DEPTH)	? "depth, " : "",
	    (flags & TDFX_NEW_FOG)	? "fog, " : "",
	    (flags & TDFX_NEW_CLIP)	? "clip, " : "",
	    (flags & TDFX_NEW_TEXTURE)	? "texture, " : "",
	    (flags & TDFX_NEW_CULL)	? "cull, " : "",
	    (flags & TDFX_NEW_MASKS)	? "masks, " : "",
	    (flags & TDFX_NEW_WINDOW)	? "window, " : "" );
#endif
}


void tdfxDDUpdateHwState( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   int new_state = fxMesa->new_state;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s()\n", __FUNCTION__ );
   }

   if ( new_state )
   {
      FLUSH_BATCH( fxMesa );

      fxMesa->new_state = 0;

      if ( 0 )
	 tdfxDDPrintState( "tdfxUpdateHwState", new_state );

      /* Update the various parts of the context's state.
       */
      if ( new_state & TDFX_NEW_ALPHA )
	 tdfxUpdateAlphaMode( ctx );

      if ( new_state & TDFX_NEW_DEPTH )
	 tdfxUpdateZMode( ctx );

      if ( new_state & TDFX_NEW_FOG )
	 tdfxUpdateFogAttrib( ctx );

      if ( new_state & TDFX_NEW_CLIP )
	 tdfxUpdateClipping( ctx );

      if ( new_state & TDFX_NEW_CULL )
	 tdfxUpdateCull( ctx );

      if ( new_state & TDFX_NEW_VIEWPORT )
	 tdfxUpdateViewport( ctx );

#if 0
      if ( new_state & TDFX_NEW_RENDER )
	 tdfxUpdateRenderAttrib( ctx );

      if ( new_state & TDFX_NEW_WINDOW )
	 tdfxUpdateWindow( ctx );
#endif

      if ( new_state & TDFX_NEW_TEXTURE )
	 tdfxUpdateTextureState( ctx );

   }

   if ( 0 ) {
      FxI32 bias = (FxI32) (ctx->Polygon.OffsetUnits * TDFX_DEPTH_BIAS_SCALE);

      if ( fxMesa->Depth.Bias != bias ) {
	 fxMesa->Depth.Bias = bias;
	 fxMesa->dirty |= TDFX_UPLOAD_DEPTH_BIAS;
      }
   }

   /* HACK: Force this for now...
    */
   if ( fxMesa->dirty ) {
      LOCK_HARDWARE( fxMesa );
      tdfxEmitHwStateLocked( fxMesa );
      UNLOCK_HARDWARE( fxMesa );
   }
}


/*
 * This function sends the window position and cliprect list to
 * Glide for the given context.
 */
void tdfxUpdateWindowLocked( tdfxContextPtr fxMesa )
{
   __DRIdrawablePrivate *dPriv = fxMesa->driDrawable;
   /*GLcontext *ctx = fxMesa->glCtx;*/

   grDRIPosition( dPriv->x, dPriv->y, dPriv->w, dPriv->h,
		  dPriv->numClipRects, dPriv->pClipRects );

   fxMesa->numClipRects = dPriv->numClipRects;
   fxMesa->pClipRects = dPriv->pClipRects;

   if ( dPriv->x != fxMesa->x_offset || dPriv->y != fxMesa->y_offset ||
	dPriv->w != fxMesa->width || dPriv->h != fxMesa->height ) {
      fxMesa->x_offset = dPriv->x;
      fxMesa->y_offset = dPriv->y;
      fxMesa->width = dPriv->w;
      fxMesa->height = dPriv->h;
      fxMesa->y_delta =
	 fxMesa->screen_height - fxMesa->y_offset - fxMesa->height;
   }

   switch ( dPriv->numClipRects ) {
   case 0:
      fxMesa->Scissor.minX = dPriv->x;
      fxMesa->Scissor.maxX = dPriv->x + dPriv->w;
      fxMesa->Scissor.minY = dPriv->y;
      fxMesa->Scissor.maxY = dPriv->y + dPriv->h;
      tdfxEmitScissorLocked( fxMesa );
      fxMesa->needClip = 0;
      break;
   case 1:
      fxMesa->Scissor.minX = dPriv->pClipRects[0].x1;
      fxMesa->Scissor.maxX = dPriv->pClipRects[0].x2;
      fxMesa->Scissor.minY = dPriv->pClipRects[0].y1;
      fxMesa->Scissor.maxY = dPriv->pClipRects[0].y2;
      tdfxEmitScissorLocked( fxMesa );
      fxMesa->needClip = 0;
      break;
   default:
      fxMesa->needClip = 1;
   }
}


#define INTERESTED (~(NEW_MODELVIEW |		\
		      NEW_PROJECTION |		\
		      NEW_TEXTURE_MATRIX |	\
		      NEW_USER_CLIP |		\
		      NEW_CLIENT_STATE |	\
		      NEW_TEXTURE_ENABLE))

static void tdfxDDUpdateState( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s()\n", __FUNCTION__ );
   }

   /* Have to do this here to detect texture fallbacks in time:
    */
   if ( fxMesa->new_state & TDFX_NEW_TEXTURE )
      tdfxDDUpdateHwState( ctx );

   if ( ctx->NewState & INTERESTED ) {
      tdfxDDChooseRenderState( ctx );
      tdfxDDChooseRasterSetupFunc( ctx );
   }

   if ( 0 )
      fprintf( stderr, "fallback %x indirect %x\n",
	       fxMesa->Fallback, fxMesa->IndirectTriangles );

   if ( !fxMesa->Fallback ) {
      ctx->IndirectTriangles &= ~DD_SW_RASTERIZE;
      ctx->IndirectTriangles |= fxMesa->IndirectTriangles;

      ctx->Driver.PointsFunc	= fxMesa->PointsFunc;
      ctx->Driver.LineFunc	= fxMesa->LineFunc;
      ctx->Driver.TriangleFunc	= fxMesa->TriangleFunc;
      ctx->Driver.QuadFunc	= fxMesa->QuadFunc;
   }
}



/* Initialize the context's Glide state mirror.  These values will be
 * used as Glide function call parameters when the time comes.
 */
void tdfxInitState( tdfxContextPtr fxMesa )
{
   GLcontext *ctx = fxMesa->glCtx;
   GLint i;

   fxMesa->ColorCombine.Function	= GR_COMBINE_FUNCTION_LOCAL;
   fxMesa->ColorCombine.Factor		= GR_COMBINE_FACTOR_NONE;
   fxMesa->ColorCombine.Local		= GR_COMBINE_LOCAL_ITERATED;
   fxMesa->ColorCombine.Other		= GR_COMBINE_OTHER_NONE;
   fxMesa->ColorCombine.Invert		= FXFALSE;

   fxMesa->AlphaCombine.Function	= GR_COMBINE_FUNCTION_LOCAL;
   fxMesa->AlphaCombine.Factor		= GR_COMBINE_FACTOR_NONE;
   fxMesa->AlphaCombine.Local		= GR_COMBINE_LOCAL_ITERATED;
   fxMesa->AlphaCombine.Other		= GR_COMBINE_OTHER_NONE;
   fxMesa->AlphaCombine.Invert		= FXFALSE;

   for ( i = 0 ; i < TDFX_NUM_TMU ; i++ ) {
      fxMesa->TexEnv[i].BaseFormat	= 0;
      fxMesa->TexEnv[i].EnvMode		= 0;
      fxMesa->TexEnv[i].Alpha.SourceA	= 0;
      fxMesa->TexEnv[i].Color.SourceA	= 0;
      /* XXX more state to init here */
   }

   if ( ctx->Color.DriverDrawBuffer == GL_BACK_LEFT ) {
      fxMesa->DrawBuffer		= GR_BUFFER_BACKBUFFER;
      fxMesa->ReadBuffer		= GR_BUFFER_BACKBUFFER;
   } else {
      fxMesa->DrawBuffer		= GR_BUFFER_FRONTBUFFER;
      fxMesa->ReadBuffer		= GR_BUFFER_FRONTBUFFER;
   }

   fxMesa->Color.ClearColor		= 0x00000000;
   fxMesa->Color.ClearAlpha		= 0x00;
   fxMesa->Color.ColorMask[RCOMP]	= FXTRUE;
   fxMesa->Color.ColorMask[BCOMP]	= FXTRUE;
   fxMesa->Color.ColorMask[GCOMP]	= FXTRUE;
   fxMesa->Color.ColorMask[ACOMP]	= FXTRUE;
   fxMesa->Color.MonoColor		= 0xffffffff;

   fxMesa->Color.AlphaFunc		= GR_CMP_ALWAYS;
   fxMesa->Color.AlphaRef		= 0x00;
   fxMesa->Color.BlendSrcRGB		= GR_BLEND_ONE;
   fxMesa->Color.BlendDstRGB		= GR_BLEND_ZERO;
   fxMesa->Color.BlendSrcA		= GR_BLEND_ONE;
   fxMesa->Color.BlendSrcA		= GR_BLEND_ZERO;

   fxMesa->Color.Dither			= GR_DITHER_2x2;

   if ( fxMesa->glVis->DepthBits > 0 ) {
      fxMesa->Depth.Mode		= GR_DEPTHBUFFER_ZBUFFER;
   } else {
      fxMesa->Depth.Mode		= GR_DEPTHBUFFER_DISABLE;
   }
   fxMesa->Depth.Bias			= 0;
   fxMesa->Depth.Func			= GR_CMP_LESS;
#if 0
   fxMesa->Depth.Clear			= ; /* init */
#endif
   fxMesa->Depth.Mask			= FXTRUE;


   fxMesa->Fog.Mode			= GR_FOG_DISABLE;
   fxMesa->Fog.Color			= 0x00000000;
   fxMesa->Fog.Table			= NULL;
   fxMesa->Fog.Density			= 1.0;
   fxMesa->Fog.Near			= 1.0;
   fxMesa->Fog.Far			= 1.0;

   fxMesa->Stencil.Function		= GR_CMP_ALWAYS;
   fxMesa->Stencil.RefValue		= 0;
   fxMesa->Stencil.ValueMask		= 0;
   fxMesa->Stencil.WriteMask		= 0;
   fxMesa->Stencil.FailFunc		= 0;
   fxMesa->Stencil.ZFailFunc		= 0;
   fxMesa->Stencil.ZPassFunc		= 0;
   fxMesa->Stencil.Clear		= 0;

   fxMesa->Scissor.minX			= 0;
   fxMesa->Scissor.minY			= 0;
   fxMesa->Scissor.maxX			= 0;
   fxMesa->Scissor.maxY			= 0;

   fxMesa->Viewport.Mode		= GR_WINDOW_COORDS;
   fxMesa->Viewport.X			= 0;
   fxMesa->Viewport.Y			= 0;
   fxMesa->Viewport.Width		= 0;
   fxMesa->Viewport.Height		= 0;
   fxMesa->Viewport.Near		= 0.0;
   fxMesa->Viewport.Far			= 0.0;

   fxMesa->CullMode			= GR_CULL_DISABLE;

   fxMesa->Glide.ColorFormat		= GR_COLORFORMAT_ABGR;
   fxMesa->Glide.Origin			= GR_ORIGIN_LOWER_LEFT;
   fxMesa->Glide.Initialized		= FXFALSE;
}



void tdfxDDInitStateFuncs( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   ctx->Driver.UpdateState		= tdfxDDUpdateState;

   ctx->Driver.ClearIndex		= NULL;
   ctx->Driver.ClearColor		= tdfxDDClearColor;
   ctx->Driver.Index			= NULL;
   ctx->Driver.Color			= tdfxDDColor;
   ctx->Driver.SetDrawBuffer		= tdfxDDSetDrawBuffer;
   ctx->Driver.SetReadBuffer		= tdfxDDSetReadBuffer;

   ctx->Driver.IndexMask		= NULL;
   ctx->Driver.ColorMask		= tdfxDDColorMask;
#if 0
   ctx->Driver.LogicOp			= NULL;
   ctx->Driver.Dither			= tdfxDDDither;
#endif

   ctx->Driver.NearFar			= tdfxDDNearFar;

   ctx->Driver.RenderStart		= tdfxDDUpdateHwState;
   ctx->Driver.RenderFinish		= NULL;
   ctx->Driver.RasterSetup		= NULL;

   ctx->Driver.RenderVBClippedTab	= NULL;
   ctx->Driver.RenderVBCulledTab	= NULL;
   ctx->Driver.RenderVBRawTab		= NULL;

   ctx->Driver.ReducedPrimitiveChange	= tdfxDDReducedPrimitiveChange;
   ctx->Driver.MultipassFunc		= NULL;

   ctx->Driver.AlphaFunc		= tdfxDDAlphaFunc;
   ctx->Driver.BlendEquation		= tdfxDDBlendEquation;
   ctx->Driver.BlendFunc		= tdfxDDBlendFunc;
   ctx->Driver.BlendFuncSeparate	= tdfxDDBlendFuncSeparate;
   ctx->Driver.ClearDepth		= tdfxDDClearDepth;
   ctx->Driver.ClearStencil		= NULL;
   ctx->Driver.CullFace			= tdfxDDCullFace;
   ctx->Driver.FrontFace		= tdfxDDFrontFace;
   ctx->Driver.DepthFunc		= tdfxDDDepthFunc;
   ctx->Driver.DepthMask		= tdfxDDDepthMask;
   ctx->Driver.DepthRange		= NULL;
   ctx->Driver.Enable			= tdfxDDEnable;
   ctx->Driver.Fogfv			= tdfxDDFogfv;
   ctx->Driver.Hint			= NULL;
   ctx->Driver.Lightfv			= NULL;
   ctx->Driver.LightModelfv		= tdfxDDLightModelfv;
   ctx->Driver.LineStipple		= NULL;
   ctx->Driver.LineWidth		= NULL;
#if 0
   ctx->Driver.LogicOpcode		= tdfxDDLogicOpCode;
   ctx->Driver.PolygonMode		= NULL;
   ctx->Driver.PolygonStipple		= tdfxDDPolygonStipple;
   ctx->Driver.Scissor			= tdfxDDScissor;
#endif
   ctx->Driver.ShadeModel		= tdfxDDShadeModel;

   ctx->Driver.BindTexture		= tdfxDDBindTexture;
   ctx->Driver.TexEnv			= tdfxDDTexEnv;
   ctx->Driver.TexParameter		= tdfxDDTexParameter;
   ctx->Driver.TexImage2D		= tdfxDDTexImage2D;
   ctx->Driver.TexSubImage2D		= tdfxDDTexSubImage2D;

   if ( fxMesa->haveHwStencil ) {
      ctx->Driver.StencilFunc		= tdfxDDStencilFunc;
      ctx->Driver.StencilMask		= tdfxDDStencilMask;
      ctx->Driver.StencilOp		= tdfxDDStencilOp;
   } else {
      ctx->Driver.StencilFunc		= NULL;
      ctx->Driver.StencilMask		= NULL;
      ctx->Driver.StencilOp		= NULL;
   }

   ctx->Driver.Viewport			= tdfxDDViewport;
}
