/* $XFree86$ */
/*
 * Copyright 2000 VA Linux Systems Inc., Fremont, California.
 *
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
 * VA LINUX SYSTEMS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
 * OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * Original rewrite:
 *    Gareth Hughes <gareth@valinux.com>, 29 Sep - 1 Oct 2000
 *
 * Authors:
 *    Gareth Hughes <gareth@valinux.com>
 *    Brian Paul <brianp@valinux.com>
 *    Keith Whitwell <keithw@valinux.com> (port to 3.5)
 */

#include "colormac.h"
#include "enums.h"
#include "mtypes.h"
#include "texformat.h"
#include "texstore.h"

#include "dri_glide.h"

#include "tdfx_context.h"
#include "tdfx_state.h"
#include "tdfx_vb.h"
#include "tdfx_tex.h"
#include "tdfx_texman.h"
#include "tdfx_tris.h"
#include "tdfx_render.h"

#include "swrast/swrast.h"
#include "array_cache/acache.h"
#include "tnl/tnl.h"
#include "tnl/t_pipeline.h"
#include "swrast_setup/swrast_setup.h"

#define TDFX_CONVERT_CMP_FUNC(f)	((f) - GL_NEVER)


/* =============================================================
 * Alpha blending
 */

static void tdfxAlphaFunc( GLcontext *ctx, GLenum func, GLchan ref )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%s = 0x%x", _mesa_lookup_enum_by_nr( func ), ref );

   tmesa->state.alpha.function = TDFX_CONVERT_CMP_FUNC( func );
   tmesa->state.alpha.value = CHAN_TO_UBYTE( ref );

   LOCK( grAlphaTestFunction( tmesa->state.alpha.function );
	 grAlphaTestReferenceValue( tmesa->state.alpha.value ); );
}


/* =============================================================
 * Voodoo3-specific alpha blending
 */

static void tdfxBlendEquationV3( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%s", _mesa_lookup_enum_by_nr( mode ) );

   /* FIXME: Combine this into one call...
    */
   FALLBACK( tmesa, TDFX_FALLBACK_BLEND_EQ, mode != GL_FUNC_ADD_EXT );
   FALLBACK( tmesa, TDFX_FALLBACK_BLEND_EQ,
	     ctx->Color.ColorLogicOpEnabled && ctx->Color.LogicOp != GL_COPY );
}

/* This is nasty, as vanilla Glide3 doesn't support source or
 * destination alpha factors of anything other than GL_ZERO and GL_ONE.
 */
static void tdfxBlendFuncV3( GLcontext *ctx, GLenum sfactor, GLenum dfactor )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GrAlphaBlendFnc_t sf, df;
   GLboolean fallback = GL_FALSE;
   TDFX_API( "%s, %s",
	     _mesa_lookup_enum_by_nr( sfactor ),
	     _mesa_lookup_enum_by_nr( dfactor ) );

   switch ( sfactor ) {
   case GL_ZERO:
      sf = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      sf = GR_BLEND_ONE;
      break;
   case GL_DST_COLOR:
   case GL_ONE_MINUS_DST_COLOR:
   case GL_SRC_ALPHA:
   case GL_ONE_MINUS_SRC_ALPHA:
   case GL_DST_ALPHA:
   case GL_ONE_MINUS_DST_ALPHA:
   case GL_SRC_ALPHA_SATURATE:
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      sf = GR_BLEND_ONE;
      fallback = GL_TRUE;
      break;
   }

   switch ( dfactor ) {
   case GL_ZERO:
      df = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      df = GR_BLEND_ONE;
      break;
   case GL_SRC_COLOR:
   case GL_ONE_MINUS_SRC_COLOR:
   case GL_SRC_ALPHA:
   case GL_ONE_MINUS_SRC_ALPHA:
   case GL_DST_ALPHA:
   case GL_ONE_MINUS_DST_ALPHA:
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      df = GR_BLEND_ZERO;
      fallback = GL_TRUE;
      break;
   }

   FALLBACK( tmesa, TDFX_FALLBACK_BLEND_FUNC, fallback );
   if ( !fallback ) {
      tmesa->state.alpha.rgb_sf = sf;
      tmesa->state.alpha.rgb_df = df;
      tmesa->state.alpha.alpha_sf = sf;
      tmesa->state.alpha.alpha_df = df;

      LOCK( grAlphaBlendFunction( tmesa->state.alpha.rgb_sf,
				  tmesa->state.alpha.rgb_df,
				  tmesa->state.alpha.alpha_sf,
				  tmesa->state.alpha.alpha_df ); );
   }
}

static void tdfxBlendFuncSeparateV3( GLcontext *ctx,
				     GLenum sfactorRGB, GLenum dfactorRGB,
				     GLenum sfactorA, GLenum dfactorA )
{
   tdfxBlendFuncV3( ctx, sfactorRGB, dfactorRGB );
}


/* =============================================================
 * Voodoo5-specific alpha blending
 */

static void tdfxBlendEquationV5( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GrAlphaBlendOp_t op;
   GLboolean fallback = GL_FALSE;
   TDFX_API( "%s", _mesa_lookup_enum_by_nr( mode ) );

   switch ( mode ) {
   case GL_FUNC_ADD_EXT:
      op = GR_BLEND_OP_ADD;
      break;
   case GL_FUNC_SUBTRACT_EXT:
      op = GR_BLEND_OP_SUB;
      break;
   case GL_FUNC_REVERSE_SUBTRACT_EXT:
      op = GR_BLEND_OP_REVSUB;
      break;
   default:
      op = GR_BLEND_OP_ADD;
      fallback = GL_TRUE;
      break;
   }

   FALLBACK( tmesa, TDFX_FALLBACK_BLEND_EQ,
	     fallback || ( ctx->Color.ColorLogicOpEnabled &&
			   ctx->Color.LogicOp != GL_COPY ) );
   if ( !fallback ) {
      tmesa->state.alpha.rgb_op = op;
      tmesa->state.alpha.alpha_op = op;

      LOCK( __grAlphaBlendFunctionExt( tmesa->state.alpha.rgb_sf,
				       tmesa->state.alpha.rgb_df,
				       tmesa->state.alpha.rgb_op,
				       tmesa->state.alpha.alpha_sf,
				       tmesa->state.alpha.alpha_df,
				       tmesa->state.alpha.alpha_op ); );
   }
}

/* Voodoo5 seems to suffer from precision problems in some blend modes.
 * To pass all the conformance tests we'd have to fall back to software
 * for many modes.  Revisit someday.
 */
static void tdfxBlendFuncV5( GLcontext *ctx, GLenum sfactor, GLenum dfactor )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GrAlphaBlendFnc_t sf, df;
   GLboolean fallback = GL_FALSE;
   TDFX_API( "%s, %s",
	     _mesa_lookup_enum_by_nr( sfactor ),
	     _mesa_lookup_enum_by_nr( dfactor ) );

   switch ( sfactor ) {
   case GL_ZERO:
      sf = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      sf = GR_BLEND_ONE;
      break;
   case GL_DST_COLOR:
      sf = GR_BLEND_DST_COLOR;
      break;
   case GL_ONE_MINUS_DST_COLOR:
      sf = GR_BLEND_ONE_MINUS_DST_COLOR;
      break;
   case GL_SRC_ALPHA:
      sf = GR_BLEND_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      sf = GR_BLEND_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      sf = GR_BLEND_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      sf = GR_BLEND_ONE_MINUS_DST_ALPHA;
      break;
   case GL_SRC_ALPHA_SATURATE:
      /* Can't do GL_SRC_ALPHA_SATURATE on source alpha factor.
       */
   case GL_SRC_COLOR:
   case GL_ONE_MINUS_SRC_COLOR:
      /* Can't do NV_blend_square on source alpha factor.
       */
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      sf = GR_BLEND_ONE;
      fallback = GL_TRUE;
      break;
   }

   switch ( dfactor ) {
   case GL_ZERO:
      df = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      df = GR_BLEND_ONE;
      break;
   case GL_SRC_COLOR:
      df = GR_BLEND_SRC_COLOR;
      break;
   case GL_ONE_MINUS_SRC_COLOR:
      df = GR_BLEND_ONE_MINUS_SRC_COLOR;
      break;
   case GL_SRC_ALPHA:
      df = GR_BLEND_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      df = GR_BLEND_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      df = GR_BLEND_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      df = GR_BLEND_ONE_MINUS_DST_ALPHA;
      break;
   case GL_DST_COLOR:
   case GL_ONE_MINUS_DST_COLOR:
      /* Can't do NV_blend_square on destination alpha factor.
       */
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      df = GR_BLEND_ZERO;
      fallback = GL_TRUE;
      break;
   }

   FALLBACK( tmesa, TDFX_FALLBACK_BLEND_FUNC, fallback );
   if ( !fallback ) {
      tmesa->state.alpha.rgb_sf = sf;
      tmesa->state.alpha.rgb_df = df;
      tmesa->state.alpha.alpha_sf = sf;
      tmesa->state.alpha.alpha_df = df;

      LOCK( __grAlphaBlendFunctionExt( tmesa->state.alpha.rgb_sf,
				       tmesa->state.alpha.rgb_df,
				       tmesa->state.alpha.rgb_op,
				       tmesa->state.alpha.alpha_sf,
				       tmesa->state.alpha.alpha_df,
				       tmesa->state.alpha.alpha_op ); );
   }
}

static void tdfxBlendFuncSeparateV5( GLcontext *ctx,
				     GLenum sfactorRGB, GLenum dfactorRGB,
				     GLenum sfactorA, GLenum dfactorA )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GrAlphaBlendFnc_t rgb_sf, rgb_df, alpha_sf, alpha_df;
   GLboolean fallback = GL_FALSE;
   TDFX_API( "%s, %s, %s, %s",
	     _mesa_lookup_enum_by_nr( sfactorRGB ),
	     _mesa_lookup_enum_by_nr( dfactorRGB ),
	     _mesa_lookup_enum_by_nr( sfactorA ),
	     _mesa_lookup_enum_by_nr( dfactorA ) );

   switch ( sfactorRGB ) {
   case GL_ZERO:
      rgb_sf = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      rgb_sf = GR_BLEND_ONE;
      break;
   case GL_SRC_COLOR:
      rgb_sf = GR_BLEND_SAME_COLOR_EXT;
      break;
   case GL_ONE_MINUS_SRC_COLOR:
      rgb_sf = GR_BLEND_ONE_MINUS_SAME_COLOR_EXT;
      break;
   case GL_DST_COLOR:
      rgb_sf = GR_BLEND_DST_COLOR;
      break;
   case GL_ONE_MINUS_DST_COLOR:
      rgb_sf = GR_BLEND_ONE_MINUS_DST_COLOR;
      break;
   case GL_SRC_ALPHA:
      rgb_sf = GR_BLEND_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      rgb_sf  = GR_BLEND_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      rgb_sf = GR_BLEND_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      rgb_sf = GR_BLEND_ONE_MINUS_DST_ALPHA;
      break;
   case GL_SRC_ALPHA_SATURATE:
      rgb_sf = GR_BLEND_ALPHA_SATURATE;
      break;
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      rgb_sf = GR_BLEND_ONE;
      fallback = GL_TRUE;
      break;
   }

   switch ( sfactorA ) {
   case GL_ZERO:
      alpha_sf = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      alpha_sf = GR_BLEND_ONE;
      break;
   case GL_DST_COLOR:
      alpha_sf = GR_BLEND_DST_COLOR;
      break;
   case GL_ONE_MINUS_DST_COLOR:
      alpha_sf = GR_BLEND_ONE_MINUS_DST_COLOR;
      break;
   case GL_SRC_ALPHA:
      alpha_sf = GR_BLEND_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      alpha_sf = GR_BLEND_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      alpha_sf = GR_BLEND_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      alpha_sf = GR_BLEND_ONE_MINUS_DST_ALPHA;
      break;
   case GL_SRC_ALPHA_SATURATE:
      /* Can't do GL_SRC_ALPHA_SATURATE on source alpha factor.
       */
   case GL_SRC_COLOR:
   case GL_ONE_MINUS_SRC_COLOR:
      /* Can't do NV_blend_square on source alpha factor.
       */
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      alpha_sf = GR_BLEND_ONE;
      fallback = GL_TRUE;
      break;
   }

   switch ( dfactorRGB ) {
   case GL_ZERO:
      rgb_df = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      rgb_df = GR_BLEND_ONE;
      break;
   case GL_SRC_COLOR:
      rgb_df = GR_BLEND_SRC_COLOR;
      break;
   case GL_ONE_MINUS_SRC_COLOR:
      rgb_df = GR_BLEND_ONE_MINUS_SRC_COLOR;
      break;
   case GL_DST_COLOR:
      rgb_df = GR_BLEND_SAME_COLOR_EXT;
      break;
   case GL_ONE_MINUS_DST_COLOR:
      rgb_df = GR_BLEND_ONE_MINUS_SAME_COLOR_EXT;
      break;
   case GL_SRC_ALPHA:
      rgb_df = GR_BLEND_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      rgb_df = GR_BLEND_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      rgb_df = GR_BLEND_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      rgb_df = GR_BLEND_ONE_MINUS_DST_ALPHA;
      break;
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      rgb_df = GR_BLEND_ZERO;
      fallback = GL_TRUE;
      break;
   }

   switch ( dfactorA ) {
   case GL_ZERO:
      alpha_df = GR_BLEND_ZERO;
      break;
   case GL_ONE:
      alpha_df = GR_BLEND_ONE;
      break;
   case GL_SRC_COLOR:
      alpha_df = GR_BLEND_SRC_COLOR;
      break;
   case GL_ONE_MINUS_SRC_COLOR:
      alpha_df = GR_BLEND_ONE_MINUS_SRC_COLOR;
      break;
   case GL_SRC_ALPHA:
      alpha_df = GR_BLEND_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      alpha_df = GR_BLEND_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      alpha_df = GR_BLEND_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      alpha_df = GR_BLEND_ONE_MINUS_DST_ALPHA;
      break;
   case GL_DST_COLOR:
   case GL_ONE_MINUS_DST_COLOR:
      /* Can't do NV_blend_square on destination alpha factor.
       */
   case GL_CONSTANT_COLOR:
   case GL_ONE_MINUS_CONSTANT_COLOR:
   case GL_CONSTANT_ALPHA:
   case GL_ONE_MINUS_CONSTANT_ALPHA:
   default:
      alpha_df = GR_BLEND_ZERO;
      fallback = GL_TRUE;
      break;
   }

   FALLBACK( tmesa, TDFX_FALLBACK_BLEND_FUNC, fallback );
   if ( !fallback ) {
      tmesa->state.alpha.rgb_sf = rgb_sf;
      tmesa->state.alpha.rgb_df = rgb_df;
      tmesa->state.alpha.alpha_sf = alpha_sf;
      tmesa->state.alpha.alpha_df = alpha_df;

      LOCK( __grAlphaBlendFunctionExt( tmesa->state.alpha.rgb_sf,
				       tmesa->state.alpha.rgb_df,
				       tmesa->state.alpha.rgb_op,
				       tmesa->state.alpha.alpha_sf,
				       tmesa->state.alpha.alpha_df,
				       tmesa->state.alpha.alpha_op ); );
   }
}


/* =============================================================
 * Depth testing
 */

static void tdfxDepthFunc( GLcontext *ctx, GLenum func )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%s", _mesa_lookup_enum_by_nr( func ) );

   tmesa->state.depth.function = TDFX_CONVERT_CMP_FUNC( func );

   LOCK( grDepthBufferFunction( tmesa->state.depth.function ); );
}

static void tdfxDepthMask( GLcontext *ctx, GLboolean flag )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%s", flag ? "GL_TRUE" : "GL_FALSE" );

   tmesa->state.depth.mask = flag;

   LOCK( grDepthMask( tmesa->state.depth.mask ); );
}

static void tdfxClearDepth( GLcontext *ctx, GLclampd d )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   FxU32 maxDepth = ((1 << ctx->Visual.depthBits) - 1);
   TDFX_API( "%.02f", d );

   tmesa->state.depth.clear = (FxU32)(d * maxDepth);
}


/* =============================================================
 * Clipping
 */

static int intersect_rect( XF86DRIClipRectPtr out,
			   const XF86DRIClipRectPtr a,
			   const XF86DRIClipRectPtr b )
{
   *out = *a;
   if ( b->x1 > out->x1 ) out->x1 = b->x1;
   if ( b->y1 > out->y1 ) out->y1 = b->y1;
   if ( b->x2 < out->x2 ) out->x2 = b->x2;
   if ( b->y2 < out->y2 ) out->y2 = b->y2;
   if ( out->x1 >= out->x2 ) return 0;
   if ( out->y1 >= out->y2 ) return 0;
   return 1;
}


/*
 * Examine XF86 cliprect list and scissor state to recompute our
 * cliprect list.
 */
void tdfxUpdateClipping( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = fxMesa->dri.drawable;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s()\n", __FUNCTION__ );
   }

   assert( ctx );
   assert( fxMesa );
   assert( dPriv );

   if ( dPriv->x != fxMesa->x_offset || dPriv->y != fxMesa->y_offset ||
	dPriv->w != fxMesa->width || dPriv->h != fxMesa->height ) {
      fxMesa->x_offset = dPriv->x;
      fxMesa->y_offset = dPriv->y;
      fxMesa->width = dPriv->w;
      fxMesa->height = dPriv->h;
      fxMesa->y_delta =
	 fxMesa->state.color.height - fxMesa->y_offset - fxMesa->height;
      tdfxUpdateViewport( ctx );
   }

   if (fxMesa->scissoredClipRects && fxMesa->pClipRects) {
      free(fxMesa->pClipRects);
   }

   if (ctx->Scissor.Enabled) {
      /* intersect OpenGL scissor box with all cliprects to make a new
       * list of cliprects.
       */
      XF86DRIClipRectRec scissor;
      int x1 = ctx->Scissor.X + fxMesa->x_offset;
      int y1 = fxMesa->state.color.height - fxMesa->y_delta
             - ctx->Scissor.Y - ctx->Scissor.Height;
      int x2 = x1 + ctx->Scissor.Width;
      int y2 = y1 + ctx->Scissor.Height;
      scissor.x1 = MAX2(x1, 0);
      scissor.y1 = MAX2(y1, 0);
      scissor.x2 = MAX2(x2, 0);
      scissor.y2 = MAX2(y2, 0);

      assert(scissor.x2 >= scissor.x1);
      assert(scissor.y2 >= scissor.y1);

      fxMesa->pClipRects = malloc(dPriv->numClipRects
                                  * sizeof(XF86DRIClipRectRec));
      if (fxMesa->pClipRects) {
         int i;
         fxMesa->numClipRects = 0;
         for (i = 0; i < dPriv->numClipRects; i++) {
            if (intersect_rect(&fxMesa->pClipRects[fxMesa->numClipRects],
                               &scissor, &dPriv->pClipRects[i])) {
               fxMesa->numClipRects++;
            }
         }
         fxMesa->scissoredClipRects = GL_TRUE;
      }
      else {
         /* out of memory, forgo scissor */
         fxMesa->numClipRects = dPriv->numClipRects;
         fxMesa->pClipRects = dPriv->pClipRects;
         fxMesa->scissoredClipRects = GL_FALSE;
      }
   }
   else {
      fxMesa->numClipRects = dPriv->numClipRects;
      fxMesa->pClipRects = dPriv->pClipRects;
      fxMesa->scissoredClipRects = GL_FALSE;
   }

   fxMesa->dirty |= TDFX_UPLOAD_CLIP;
}


/* =============================================================
 * Culling
 */

void tdfxUpdateCull( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GrCullMode_t mode = GR_CULL_DISABLE;

   /* XXX it seems that raster_primitive is never set/changed */
   if ( ctx->Polygon.CullFlag
        /*&& fxMesa->raster_primitive == GL_TRIANGLES*/) {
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
	 /* FIXME: ??? */
      default:
	 mode = GR_CULL_DISABLE;
	 break;
      }

      if ( tmesa->state.polygon.cullMode != mode ) {
	 tmesa->state.polygon.cullMode = mode;
      } else {
	 mode = GR_CULL_DISABLE;
      }

      LOCK( grCullMode( tmesa->state.polygon.cullMode ); );
   }
}

static void tdfxCullFace( GLcontext *ctx, GLenum mode )
{
   TDFX_API( "%s", _mesa_lookup_enum_by_nr( mode ) );
   tdfxUpdateCull( ctx );
}

static void tdfxFrontFace( GLcontext *ctx, GLenum mode )
{
   TDFX_API( "%s", _mesa_lookup_enum_by_nr( mode ) );
   tdfxUpdateCull( ctx );
}


/* =============================================================
 * Fog - orthographic fog still not working
 */

void tdfxUpdateFogTable( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   LOCK_HARDWARE( tmesa );

   switch( ctx->Fog.Mode ) {
   case GL_EXP:
      guFogGenerateExp( tmesa->state.fog.table, tmesa->state.fog.density );
      break;
   case GL_EXP2:
      guFogGenerateExp2( tmesa->state.fog.table, tmesa->state.fog.density );
      break;
   case GL_LINEAR:
      guFogGenerateLinear( tmesa->state.fog.table,
			   tmesa->state.fog.near, tmesa->state.fog.far );
      break;
   }

   grFogTable( tmesa->state.fog.table );

   UNLOCK_HARDWARE( tmesa );
}

static void tdfxFogfv( GLcontext *ctx, GLenum pname, const GLfloat *params )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%s, 0x%x", _mesa_lookup_enum_by_nr( pname ), (GLuint)*params );

   switch ( pname ) {
   case GL_FOG_DENSITY:
      TDFX_STATECHANGE( tmesa, TDFX_UPLOAD_FOG_TABLE );
      tmesa->state.fog.density = *params;
      break;
   case GL_FOG_START:
      TDFX_STATECHANGE( tmesa, TDFX_UPLOAD_FOG_TABLE );
      tmesa->state.fog.near = *params;
      break;
   case GL_FOG_END:
      TDFX_STATECHANGE( tmesa, TDFX_UPLOAD_FOG_TABLE );
      tmesa->state.fog.far = *params;
      break;
   case GL_FOG_COLOR:
      tmesa->state.fog.color = PACK_COLOR_888( (GLubyte)(params[2] * 255.0F),
					       (GLubyte)(params[1] * 255.0F),
					       (GLubyte)(params[0] * 255.0F) );
      LOCK( grFogColorValue( tmesa->state.fog.color ); );
      break;
   }
}


/* =============================================================
 * Color Attributes
 */

static void tdfxColorMask16( GLcontext *ctx,
			     GLboolean r, GLboolean g,
			     GLboolean b, GLboolean a )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%d %d %d %d", r, g, b, a );

   tmesa->state.color.mask[RCOMP] = r;
   tmesa->state.color.mask[GCOMP] = g;
   tmesa->state.color.mask[BCOMP] = b;
   tmesa->state.color.mask[ACOMP] = a;

   /* Can't do RGB colormasking in 16bpp mode.  We can completely
    * ignore the alpha mask.
    */
   FALLBACK( tmesa, TDFX_FALLBACK_COLORMASK, ( r != g || g != b ) );

   LOCK( grColorMask( r, GL_FALSE ); );
}

static void tdfxColorMask32( GLcontext *ctx,
			     GLboolean r, GLboolean g,
			     GLboolean b, GLboolean a )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%d %d %d %d", r, g, b, a );

   tmesa->state.color.mask[RCOMP] = r;
   tmesa->state.color.mask[GCOMP] = g;
   tmesa->state.color.mask[BCOMP] = b;
   tmesa->state.color.mask[ACOMP] = a;

   LOCK( __grColorMaskExt( tmesa->state.color.mask[RCOMP],
			   tmesa->state.color.mask[GCOMP],
			   tmesa->state.color.mask[BCOMP],
			   tmesa->state.color.mask[ACOMP] ); );
}


static void tdfxClearColor( GLcontext *ctx, const GLchan color[4] )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%d %d %d %d", color[0], color[1], color[2], color[3] );

   tmesa->state.color.clearColor =
      PACK_COLOR_888( color[2], color[1], color[0] );
   tmesa->state.color.clearAlpha = color[3];
}


/* =============================================================
 * Lighting
 */

static void tdfxUpdateSpecular( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   FALLBACK( tmesa, TDFX_FALLBACK_SPECULAR, ctx->Light.Enabled &&
	     ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR );
}

static void tdfxLightModelfv( GLcontext *ctx, GLenum pname,
			      const GLfloat *param )
{
   if ( pname == GL_LIGHT_MODEL_COLOR_CONTROL ) {
      tdfxUpdateSpecular( ctx );
   }
}

static void tdfxShadeModel( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%s", _mesa_lookup_enum_by_nr( mode ) );

   /* FIXME: Can we implement native flat shading? */
   fxMesa->new_state |= TDFX_NEW_TEXTURE;
}


/* =============================================================
 * Scissor
 */

static void
tdfxScissor(GLcontext * ctx, GLint x, GLint y, GLsizei w, GLsizei h)
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%d,%d %d,%d", x, y, w, h );

   fxMesa->new_state |= TDFX_NEW_CLIP;
}








/* =============================================================
 * Stencil
 */

static void tdfxStencilFunc( GLcontext *ctx, GLenum func,
			     GLint ref, GLuint mask )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   tmesa->state.stencil.function = TDFX_CONVERT_CMP_FUNC( func );
   tmesa->state.stencil.ref = (GrStencil_t)ref;
   tmesa->state.stencil.mask = (GrStencil_t)mask;

   LOCK( __grStencilFunc( tmesa->state.stencil.function,
			  tmesa->state.stencil.ref,
			  tmesa->state.stencil.mask ); );
}

static void tdfxStencilMask( GLcontext *ctx, GLuint mask )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   tmesa->state.stencil.write_mask = (GrStencil_t)mask;

   LOCK( __grStencilMask( tmesa->state.stencil.write_mask ); );
}

static GrStencilOp_t tdfxConvertStencilOp( GLenum op )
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
   case GL_INCR_WRAP_EXT:
      return GR_STENCILOP_INCR_WRAP;
   case GL_DECR_WRAP_EXT:
      return GR_STENCILOP_DECR_WRAP;
   default:
      _mesa_problem( NULL, "bad stencil op in tdfxConvertStencilOp()" );
      return GR_STENCILOP_KEEP;
   }
}

static void tdfxStencilOp( GLcontext *ctx, GLenum fail,
			   GLenum zfail, GLenum zpass )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   tmesa->state.stencil.stencil_fail = tdfxConvertStencilOp( fail );
   tmesa->state.stencil.depth_fail = tdfxConvertStencilOp( zfail );
   tmesa->state.stencil.depth_pass = tdfxConvertStencilOp( zpass );

   LOCK( __grStencilOp( tmesa->state.stencil.stencil_fail,
			tmesa->state.stencil.depth_fail,
			tmesa->state.stencil.depth_pass ); );
}

static void tdfxClearStencil( GLcontext *ctx, GLint s )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   tmesa->state.stencil.clear = (GrStencil_t)s;
}




/* =============================================================
 * Polygon stipple
 */

static void tdfxPolygonStipple( GLcontext *ctx, const GLubyte *mask )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   const GLubyte *m = mask;
   GLubyte q[4];
   GLint i, j, k;

   tmesa->state.stipple.pattern = 0xffffffff;

   q[0] = mask[0];
   q[1] = mask[4];
   q[2] = mask[8];
   q[3] = mask[12];

   for ( k = 0 ; k < 8 ; k++ ) {
      for ( j = 0 ; j < 4 ; j++ ) {
	 for ( i = 0 ; i < 4 ; i++, m++ ) {
	    if ( *m != q[j] ) {
	       tmesa->state.stipple.hwStipple = GL_FALSE;
	       return;
	    }
         }
      }
   }

   tmesa->state.stipple.pattern = PACK_COLOR_8888( q[3], q[2], q[1], q[0] );
}



/* =============================================================
 * Render
 */

static void tdfxUpdateRenderAttrib( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   fxMesa->dirty |= TDFX_UPLOAD_RENDER_BUFFER;
}


/* =============================================================
 * Viewport
 */

void tdfxUpdateViewport( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   const GLfloat *v = ctx->Viewport._WindowMap.m;
   GLfloat *m = fxMesa->hw_viewport;

   m[MAT_SX] = v[MAT_SX];
   m[MAT_TX] = v[MAT_TX] + fxMesa->x_offset + TRI_X_OFFSET;
   m[MAT_SY] = v[MAT_SY];
   m[MAT_TY] = v[MAT_TY] + fxMesa->y_delta + TRI_Y_OFFSET;
   m[MAT_SZ] = v[MAT_SZ];
   m[MAT_TZ] = v[MAT_TZ];

   fxMesa->SetupNewInputs |= VERT_CLIP;
}


static void tdfxViewport( GLcontext *ctx, GLint x, GLint y,
			  GLsizei w, GLsizei h )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%d,%d %d,%d", x, y, w, h );

   fxMesa->new_state |= TDFX_NEW_VIEWPORT;
}


static void tdfxNearFar( GLcontext *ctx, GLclampd near, GLclampd far )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%.2f, %.2f", near, far );

   fxMesa->new_state |= TDFX_NEW_VIEWPORT;
}


/* =============================================================
 * State enable/disable
 */

static void tdfxEnable( GLcontext *ctx, GLenum cap, GLboolean state )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_API( "%s = %s",
	     _mesa_lookup_enum_by_nr( cap ),
	     state ? "GL_TRUE" : "GL_FALSE" );

   switch ( cap ) {
   case GL_ALPHA_TEST:
      if ( state ) {
	 grAlphaTestFunction( tmesa->state.alpha.function );
      } else {
	 grAlphaTestFunction( GR_CMP_ALWAYS );
      }
      break;

   case GL_BLEND:
      FALLBACK( tmesa, TDFX_FALLBACK_LOGICOP,
		( ctx->Color.ColorLogicOpEnabled &&
		  ctx->Color.LogicOp != GL_COPY ) );
      break;

   case GL_CULL_FACE:
      if ( state ) {
	 grCullMode( tmesa->state.polygon.cullMode );
      } else {
	 grCullMode( GR_CULL_DISABLE );
      }
      break;

   case GL_DEPTH_TEST:
      if ( state && ctx->Visual.depthBits > 0 ) {
	 tmesa->state.depth.mode = GR_DEPTHBUFFER_ZBUFFER;
      } else {
	 tmesa->state.depth.mode = GR_DEPTHBUFFER_DISABLE;
      }
      grDepthBufferMode( tmesa->state.depth.mode );
      break;

   case GL_DITHER:
      if ( state ) {
	 grDitherMode( GR_DITHER_2x2 );
      } else {
	 grDitherMode( GR_DITHER_DISABLE );
      }
      break;

   case GL_FOG:
      if ( state ) {
	 grFogMode( GR_FOG_WITH_TABLE_ON_Q );
      } else {
	 grFogMode( GR_FOG_DISABLE );
      }
      break;

   case GL_COLOR_LOGIC_OP:
      FALLBACK( tmesa, TDFX_FALLBACK_LOGICOP,
		( ctx->Color.ColorLogicOpEnabled &&
		  ctx->Color.LogicOp != GL_COPY ) );
      break;

   case GL_LIGHTING:
      tdfxUpdateSpecular( ctx );
      break;

   case GL_LINE_SMOOTH:
      tmesa->new_state |= TDFX_NEW_LINE;
      break;

   case GL_POLYGON_STIPPLE:
      if ( state ) {
	 grStippleMode( GR_STIPPLE_PATTERN );
      } else {
	 grStippleMode( GR_STIPPLE_DISABLE );
      }
      break;

   case GL_SCISSOR_TEST:
      tmesa->new_state |= TDFX_NEW_CLIP;
      break;

   case GL_STENCIL_TEST:
      FALLBACK( tmesa, TDFX_FALLBACK_STENCIL,
		state && !tmesa->state.stencil.hwBuffer );
      if ( state ) {

      } else {

      }
      break;

   case GL_TEXTURE_1D:
   case GL_TEXTURE_3D:
      FALLBACK( tmesa, TDFX_FALLBACK_TEXTURE, state ); /* wrong */
      tmesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_2D:
      tmesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   default:
      return;
   }
}



/* Set the buffer used for drawing */
/* XXX support for separate read/draw buffers hasn't been tested */
static GLboolean tdfxSetDrawBuffer( GLcontext *ctx, GLenum mode )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GLboolean ret = GL_TRUE;

   LOCK_HARDWARE( tmesa );

   switch ( mode ) {
   case GL_FRONT_LEFT:
      FALLBACK( tmesa, TDFX_FALLBACK_DRAW_BUFFER, GL_FALSE );
      tmesa->state.color.drawBuffer = GR_BUFFER_FRONTBUFFER;
      grRenderBuffer( tmesa->state.color.drawBuffer );
      break;

   case GL_BACK_LEFT:
      FALLBACK( tmesa, TDFX_FALLBACK_DRAW_BUFFER, GL_FALSE );
      tmesa->state.color.drawBuffer = GR_BUFFER_BACKBUFFER;
      grRenderBuffer( tmesa->state.color.drawBuffer );
      break;

   case GL_NONE:
      FALLBACK( tmesa, TDFX_FALLBACK_DRAW_BUFFER, GL_FALSE );
      tdfxGlideColorMask( ctx, GL_FALSE );
      break;

   default:
      FALLBACK( tmesa, TDFX_FALLBACK_DRAW_BUFFER, GL_TRUE );
      ret = GL_FALSE;
      break;
   }

   UNLOCK_HARDWARE( tmesa );

   return ret;
}



/* =============================================================
 * Polygon stipple
 */



static void tdfxDDPrintState( const char *msg, GLuint flags )
{
   fprintf( stderr,
	    "%s: (0x%x) %s%s%s%s%s%s%s%s%s%s%s%s%s\n",
	    msg,
	    flags,
	    (flags & TDFX_NEW_COLOR) ? "color, " : "",
	    (flags & TDFX_NEW_ALPHA) ? "alpha, " : "",
	    (flags & TDFX_NEW_DEPTH) ? "depth, " : "",
	    (flags & TDFX_NEW_RENDER) ? "render, " : "",
	    (flags & TDFX_NEW_FOG) ? "fog, " : "",
	    (flags & TDFX_NEW_STENCIL) ? "stencil, " : "",
	    (flags & TDFX_NEW_STIPPLE) ? "stipple, " : "",
	    (flags & TDFX_NEW_CLIP) ? "clip, " : "",
	    (flags & TDFX_NEW_VIEWPORT) ? "viewport, " : "",
	    (flags & TDFX_NEW_CULL) ? "cull, " : "",
	    (flags & TDFX_NEW_GLIDE) ? "glide, " : "",
	    (flags & TDFX_NEW_TEXTURE) ? "texture, " : "",
	    (flags & TDFX_NEW_CONTEXT) ? "context, " : "");
}



void tdfxUpdateHwState( GLcontext *ctx )
{
#if 0
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   int new_state = tmesa->new_state;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s()\n", __FUNCTION__ );
   }

   if ( new_state )
   {
      tmesa->new_state = 0;

      if ( 0 )
	 tdfxDDPrintState( "tdfxUpdateHwState", new_state );

      /* Update the various parts of the context's state.
       */
      if ( new_state & TDFX_NEW_ALPHA ) {
	 tdfxUpdateAlphaMode( ctx );
      }

      if ( new_state & TDFX_NEW_DEPTH )
	 tdfxUpdateZMode( ctx );

      if ( new_state & TDFX_NEW_FOG )
	 tdfxUpdateFogAttrib( ctx );

      if ( new_state & TDFX_NEW_CLIP )
	 tdfxUpdateClipping( ctx );

      if ( new_state & TDFX_NEW_STIPPLE )
	 tdfxUpdateStipple( ctx );

      if ( new_state & TDFX_NEW_CULL )
	 tdfxUpdateCull( ctx );

      if ( new_state & TDFX_NEW_LINE )
         tdfxUpdateLine( ctx );

      if ( new_state & TDFX_NEW_VIEWPORT )
	 tdfxUpdateViewport( ctx );

      if ( new_state & TDFX_NEW_RENDER )
	 tdfxUpdateRenderAttrib( ctx );

      if ( new_state & TDFX_NEW_STENCIL )
         tdfxUpdateStencil( ctx );

      if ( new_state & TDFX_NEW_TEXTURE ) {
	 tdfxUpdateTextureState( ctx );
      }
      else if ( new_state & TDFX_NEW_TEXTURE_BIND ) {
	 tdfxUpdateTextureBinding( ctx );
      }
   }

   if ( tmesa->dirty ) {
      LOCK_HARDWARE( tmesa );
      tdfxEmitHwStateLocked( tmesa );
      UNLOCK_HARDWARE( tmesa );
   }
#endif
}


static void tdfxInvalidateState( GLcontext *ctx, GLuint new_state )
{
   TDFX_API( "tmesa=%p, state=0x%x", TDFX_CONTEXT(ctx), new_state );

   _swrast_InvalidateState( ctx, new_state );
   _swsetup_InvalidateState( ctx, new_state );
   _ac_InvalidateState( ctx, new_state );
   _tnl_InvalidateState( ctx, new_state );

   TDFX_CONTEXT(ctx)->new_gl_state |= new_state;
}



/* Initialize the context's Glide state mirror.  These values will be
 * used as Glide function call parameters when the time comes.
 */
void tdfxInitState( tdfxContextPtr tmesa )
{
   GLcontext *ctx = tmesa->glCtx;
   GLint i;
   TDFX_DRI( "tmesa=%p", tmesa );

   tmesa->state.alpha.function = GR_CMP_ALWAYS;
   tmesa->state.alpha.value = 0x00;
   tmesa->state.alpha.rgb_sf = GR_BLEND_ONE;
   tmesa->state.alpha.rgb_df = GR_BLEND_ZERO;
   tmesa->state.alpha.rgb_op = GR_BLEND_OP_ADD;
   tmesa->state.alpha.alpha_sf = GR_BLEND_ONE;
   tmesa->state.alpha.alpha_df = GR_BLEND_ZERO;
   tmesa->state.alpha.alpha_op = GR_BLEND_OP_ADD;

   if ( ctx->Visual.doubleBufferMode ) {
      tmesa->state.color.drawBuffer = GR_BUFFER_BACKBUFFER;
   } else {
      tmesa->state.color.drawBuffer = GR_BUFFER_FRONTBUFFER;
   }
   tmesa->state.color.clearColor = 0x00000000;
   tmesa->state.color.clearAlpha = 0x00;
   tmesa->state.color.mask[RCOMP] = FXTRUE;
   tmesa->state.color.mask[GCOMP] = FXTRUE;
   tmesa->state.color.mask[BCOMP] = FXTRUE;
   tmesa->state.color.mask[ACOMP] = FXTRUE;
   tmesa->state.color.width = 0; /* FIXME */
   tmesa->state.color.height = 0;

   if ( ctx->Visual.depthBits > 0 ) {
      tmesa->state.depth.mode = GR_DEPTHBUFFER_ZBUFFER;
   } else {
      tmesa->state.depth.mode = GR_DEPTHBUFFER_DISABLE;
   }
   tmesa->state.depth.function = GR_CMP_LESS;
   tmesa->state.depth.mask = FXTRUE;
   tmesa->state.depth.clear = 0;

   tmesa->state.fog.mode = GR_FOG_DISABLE;
   tmesa->state.fog.color = 0x00000000;
   tmesa->state.fog.density = 1.0;
   tmesa->state.fog.near = 1.0;
   tmesa->state.fog.far = 1.0;

   tmesa->state.pixel.readBuffer = tmesa->state.color.drawBuffer;

   tmesa->state.polygon.cullMode = GR_CULL_DISABLE;

   tmesa->state.stencil.function = GR_CMP_ALWAYS;
   tmesa->state.stencil.ref = 0;
   tmesa->state.stencil.mask = 0xff;
   tmesa->state.stencil.write_mask = 0xff;
   tmesa->state.stencil.stencil_fail = 0;
   tmesa->state.stencil.depth_fail = 0;
   tmesa->state.stencil.depth_pass = 0;
   tmesa->state.stencil.clear = 0;
   tmesa->state.stencil.hwBuffer = 0; /* FIXME */

   tmesa->state.stipple.hwStipple = GL_FALSE;
   tmesa->state.stipple.pattern = 0xffffffff;

   tmesa->state.viewport.mode = GR_WINDOW_COORDS;
   tmesa->state.viewport.x = 0;
   tmesa->state.viewport.y = 0;
   tmesa->state.viewport.width = 0;
   tmesa->state.viewport.height = 0;
   tmesa->state.viewport.near = 0.0;
   tmesa->state.viewport.far = 0.0;

   tmesa->glide.colorFormat = GR_COLORFORMAT_ABGR;
   tmesa->glide.origin = GR_ORIGIN_LOWER_LEFT;





   tmesa->ColorCombine.Function = GR_COMBINE_FUNCTION_LOCAL;
   tmesa->ColorCombine.Factor = GR_COMBINE_FACTOR_NONE;
   tmesa->ColorCombine.Local = GR_COMBINE_LOCAL_ITERATED;
   tmesa->ColorCombine.Other = GR_COMBINE_OTHER_NONE;
   tmesa->ColorCombine.Invert = FXFALSE;
   tmesa->AlphaCombine.Function	= GR_COMBINE_FUNCTION_LOCAL;
   tmesa->AlphaCombine.Factor = GR_COMBINE_FACTOR_NONE;
   tmesa->AlphaCombine.Local = GR_COMBINE_LOCAL_ITERATED;
   tmesa->AlphaCombine.Other = GR_COMBINE_OTHER_NONE;
   tmesa->AlphaCombine.Invert = FXFALSE;

   tmesa->ColorCombineExt.SourceA = GR_CMBX_ITRGB;
   tmesa->ColorCombineExt.ModeA = GR_FUNC_MODE_X;
   tmesa->ColorCombineExt.SourceB = GR_CMBX_ZERO;
   tmesa->ColorCombineExt.ModeB = GR_FUNC_MODE_ZERO;
   tmesa->ColorCombineExt.SourceC = GR_CMBX_ZERO;
   tmesa->ColorCombineExt.InvertC = FXTRUE;
   tmesa->ColorCombineExt.SourceD = GR_CMBX_ZERO;
   tmesa->ColorCombineExt.InvertD = FXFALSE;
   tmesa->ColorCombineExt.Shift = 0;
   tmesa->ColorCombineExt.Invert = FXFALSE;
   tmesa->AlphaCombineExt.SourceA = GR_CMBX_ITALPHA;
   tmesa->AlphaCombineExt.ModeA = GR_FUNC_MODE_X;
   tmesa->AlphaCombineExt.SourceB = GR_CMBX_ZERO;
   tmesa->AlphaCombineExt.ModeB = GR_FUNC_MODE_ZERO;
   tmesa->AlphaCombineExt.SourceC = GR_CMBX_ZERO;
   tmesa->AlphaCombineExt.InvertC = FXTRUE;
   tmesa->AlphaCombineExt.SourceD = GR_CMBX_ZERO;
   tmesa->AlphaCombineExt.InvertD = FXFALSE;
   tmesa->AlphaCombineExt.Shift = 0;
   tmesa->AlphaCombineExt.Invert = FXFALSE;

   tmesa->sScale0 = tmesa->tScale0 = 1.0;
   tmesa->sScale1 = tmesa->tScale1 = 1.0;
   tmesa->inv_sScale0 = tmesa->inv_tScale0 = 1.0;
   tmesa->inv_sScale1 = tmesa->inv_tScale1 = 1.0;

   tmesa->TexPalette.Type = 0;
   tmesa->TexPalette.Data = NULL;

   for ( i = 0 ; i < TDFX_NUM_TMU ; i++ ) {
      tmesa->TexSource[i].StartAddress = 0;
      tmesa->TexSource[i].EvenOdd = GR_MIPMAPLEVELMASK_EVEN;
      tmesa->TexSource[i].Info = NULL;

      tmesa->TexCombine[i].FunctionRGB = 0;
      tmesa->TexCombine[i].FactorRGB = 0;
      tmesa->TexCombine[i].FunctionAlpha = 0;
      tmesa->TexCombine[i].FactorAlpha = 0;
      tmesa->TexCombine[i].InvertRGB = FXFALSE;
      tmesa->TexCombine[i].InvertAlpha = FXFALSE;

      tmesa->TexCombineExt[i].Alpha.SourceA = 0;
      /* XXX more state to init here */
      tmesa->TexCombineExt[i].Color.SourceA = 0;
      tmesa->TexCombineExt[i].EnvColor = 0x0;

      tmesa->TexParams[i].sClamp = GR_TEXTURECLAMP_WRAP;
      tmesa->TexParams[i].tClamp = GR_TEXTURECLAMP_WRAP;
      tmesa->TexParams[i].minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
      tmesa->TexParams[i].magFilt = GR_TEXTUREFILTER_BILINEAR;
      tmesa->TexParams[i].mmMode = GR_MIPMAP_DISABLE;
      tmesa->TexParams[i].LODblend = FXFALSE;
      tmesa->TexParams[i].LodBias = 0.0;

      tmesa->TexState.EnvMode[i] = ~0;
      tmesa->TexState.TexFormat[i] = ~0;
      tmesa->TexState.Enabled = 0;
   }

#if 0
   tmesa->Color.ClearColor = 0x00000000;
   tmesa->Color.ClearAlpha = 0x00;
   tmesa->Color.ColorMask[RCOMP] = FXTRUE;
   tmesa->Color.ColorMask[BCOMP] = FXTRUE;
   tmesa->Color.ColorMask[GCOMP] = FXTRUE;
   tmesa->Color.ColorMask[ACOMP] = FXTRUE;
   tmesa->Color.MonoColor = 0xffffffff;

   tmesa->Color.AlphaFunc = GR_CMP_ALWAYS;
   tmesa->Color.AlphaRef = 0x00;
   tmesa->Color.BlendSrcRGB = GR_BLEND_ONE;
   tmesa->Color.BlendDstRGB = GR_BLEND_ZERO;
   tmesa->Color.BlendSrcA = GR_BLEND_ONE;
   tmesa->Color.BlendSrcA = GR_BLEND_ZERO;

   tmesa->Color.Dither = GR_DITHER_2x2;

   if ( tmesa->glCtx->Visual.depthBits > 0 ) {
      tmesa->Depth.Mode = GR_DEPTHBUFFER_ZBUFFER;
   } else {
      tmesa->Depth.Mode = GR_DEPTHBUFFER_DISABLE;
   }
   tmesa->Depth.Bias = 0;
   tmesa->Depth.Func = GR_CMP_LESS;
   tmesa->Depth.Clear = 0; /* computed later */
   tmesa->Depth.Mask = FXTRUE;

   tmesa->Fog.Mode = GR_FOG_DISABLE;
   tmesa->Fog.Color = 0x00000000;
   tmesa->Fog.Table = NULL;
   tmesa->Fog.Density = 1.0;
   tmesa->Fog.Near = 1.0;
   tmesa->Fog.Far = 1.0;

   tmesa->Stencil.Function		= GR_CMP_ALWAYS;
   tmesa->Stencil.RefValue		= 0;
   tmesa->Stencil.ValueMask		= 0xff;
   tmesa->Stencil.WriteMask		= 0xff;
   tmesa->Stencil.FailFunc		= 0;
   tmesa->Stencil.ZFailFunc		= 0;
   tmesa->Stencil.ZPassFunc		= 0;
   tmesa->Stencil.Clear		= 0;

   tmesa->Stipple.Mode                 = GR_STIPPLE_DISABLE;
   tmesa->Stipple.Pattern              = 0xffffffff;

   tmesa->Scissor.minX			= 0;
   tmesa->Scissor.minY			= 0;
   tmesa->Scissor.maxX			= 0;
   tmesa->Scissor.maxY			= 0;

   tmesa->Viewport.Mode		= GR_WINDOW_COORDS;
   tmesa->Viewport.X			= 0;
   tmesa->Viewport.Y			= 0;
   tmesa->Viewport.Width		= 0;
   tmesa->Viewport.Height		= 0;
   tmesa->Viewport.Near		= 0.0;
   tmesa->Viewport.Far			= 0.0;

   tmesa->CullMode			= GR_CULL_DISABLE;

   tmesa->Glide.ColorFormat		= GR_COLORFORMAT_ABGR;
   tmesa->Glide.Origin			= GR_ORIGIN_LOWER_LEFT;
   tmesa->Glide.Initialized		= FXFALSE;
#endif
}



void tdfxInitStateFuncs( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   TDFX_DRI( "tmesa=%p", tmesa );

   ctx->Driver.UpdateState		= tdfxInvalidateState;

   /* State notification callbacks:
    */
   ctx->Driver.ClearIndex		= NULL;
   ctx->Driver.ClearColor		= tdfxClearColor;
   ctx->Driver.SetDrawBuffer		= tdfxSetDrawBuffer;

   ctx->Driver.IndexMask		= NULL;
   ctx->Driver.ColorMask		= tdfxColorMask32;

   ctx->Driver.DepthRange		= tdfxNearFar;

   ctx->Driver.AlphaFunc		= tdfxAlphaFunc;
   ctx->Driver.BlendEquation		= tdfxBlendEquationV5;
   ctx->Driver.BlendFunc		= tdfxBlendFuncV5;
   ctx->Driver.BlendFuncSeparate	= tdfxBlendFuncSeparateV5;
   ctx->Driver.ClearDepth		= tdfxClearDepth;
   ctx->Driver.ClearStencil		= tdfxClearStencil;
   ctx->Driver.CullFace			= tdfxCullFace;
   ctx->Driver.FrontFace		= tdfxFrontFace;
   ctx->Driver.DepthFunc		= tdfxDepthFunc;
   ctx->Driver.DepthMask		= tdfxDepthMask;
   ctx->Driver.DepthRange		= NULL;
   ctx->Driver.Enable			= tdfxEnable;
   ctx->Driver.Fogfv			= tdfxFogfv;
   ctx->Driver.Hint			= NULL;
   ctx->Driver.Lightfv			= NULL;
   ctx->Driver.LightModelfv		= tdfxLightModelfv;
   ctx->Driver.LineStipple		= NULL;
   ctx->Driver.LineWidth		= NULL;
   ctx->Driver.PolygonStipple		= tdfxPolygonStipple;
   ctx->Driver.Scissor			= tdfxScissor;
   ctx->Driver.ShadeModel		= tdfxShadeModel;

#if 0
   ctx->Driver.BindTexture		= tdfxDDBindTexture;
   ctx->Driver.DeleteTexture		= tdfxDDDeleteTexture;
   ctx->Driver.TexEnv			= tdfxDDTexEnv;
   ctx->Driver.TexParameter		= tdfxDDTexParameter;
   ctx->Driver.ChooseTextureFormat      = tdfxDDChooseTextureFormat;
   ctx->Driver.TexImage2D		= tdfxDDTexImage2D;
   ctx->Driver.TexSubImage2D		= tdfxDDTexSubImage2D;
   /*
   ctx->Driver.TexImage2D               = _mesa_store_teximage2d;
   ctx->Driver.TexSubImage2D            = _mesa_store_texsubimage2d;
   */

   ctx->Driver.TexImage1D               = _mesa_store_teximage1d;
   ctx->Driver.TexImage3D               = _mesa_store_teximage3d;
   ctx->Driver.TexSubImage1D            = _mesa_store_texsubimage1d;
   ctx->Driver.TexSubImage3D            = _mesa_store_texsubimage3d;
   ctx->Driver.CopyTexImage1D           = _swrast_copy_teximage1d;
   ctx->Driver.CopyTexImage2D           = _swrast_copy_teximage2d;
   ctx->Driver.CopyTexSubImage1D        = _swrast_copy_texsubimage1d;
   ctx->Driver.CopyTexSubImage2D        = _swrast_copy_texsubimage2d;
   ctx->Driver.CopyTexSubImage3D        = _swrast_copy_texsubimage3d;
   ctx->Driver.TestProxyTexImage        = _mesa_test_proxy_teximage;

   ctx->Driver.UpdateTexturePalette	= tdfxDDTexturePalette;
#endif

   if ( tmesa->state.stencil.hwBuffer ) {
      ctx->Driver.StencilFunc		= tdfxStencilFunc;
      ctx->Driver.StencilMask		= tdfxStencilMask;
      ctx->Driver.StencilOp		= tdfxStencilOp;
   } else {
      ctx->Driver.StencilFunc		= NULL;
      ctx->Driver.StencilMask		= NULL;
      ctx->Driver.StencilOp		= NULL;
   }

   ctx->Driver.Viewport			= tdfxViewport;


   /* Swrast hooks for imaging extensions:
    */
   ctx->Driver.CopyColorTable = _swrast_CopyColorTable;
   ctx->Driver.CopyColorSubTable = _swrast_CopyColorSubTable;
   ctx->Driver.CopyConvolutionFilter1D = _swrast_CopyConvolutionFilter1D;
   ctx->Driver.CopyConvolutionFilter2D = _swrast_CopyConvolutionFilter2D;
}
