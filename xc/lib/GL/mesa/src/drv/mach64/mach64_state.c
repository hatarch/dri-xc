/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 Gareth Hughes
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
 * GARETH HUGHES BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */
/* $XFree86$ */

/*
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *
 */

#include "mach64_context.h"
#include "mach64_ioctl.h"
#include "mach64_state.h"

#include "mmath.h"
#include "pb.h"
#include "enums.h"


/* =============================================================
 * Alpha blending
 */

static void mach64UpdateAlphaMode( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

#if 0
   if ( ctx->Color.AlphaEnabled ) {
      GLubyte ref = ctx->Color.AlphaRef;

      a &= ~(MACH64_ALPHA_TEST_MASK | MACH64_REF_ALPHA_MASK);

      switch ( ctx->Color.AlphaFunc ) {
      case GL_NEVER:
	 a |= MACH64_ALPHA_TEST_NEVER;
	 ref = 0;
	 break;
      case GL_LESS:
	 a |= MACH64_ALPHA_TEST_LESS;
         break;
      case GL_LEQUAL:
	 a |= MACH64_ALPHA_TEST_LEQUAL;
	 break;
      case GL_EQUAL:
	 a |= MACH64_ALPHA_TEST_EQUAL;
	 break;
      case GL_GEQUAL:
	 a |= MACH64_ALPHA_TEST_GEQUAL;
	 break;
      case GL_GREATER:
	 a |= MACH64_ALPHA_TEST_GREATER;
	 break;
      case GL_NOTEQUAL:
	 a |= MACH64_ALPHA_TEST_NEQUAL;
	 break;
      case GL_ALWAYS:
	 a |= MACH64_ALPHA_TEST_ALWAYS;
	 break;
      }

      a |= ref & MACH64_REF_ALPHA_MASK;
      t |= MACH64_ALPHA_TEST_ENABLE;
   } else {
      t &= ~MACH64_ALPHA_TEST_ENABLE;
   }

   if ( ctx->Color.BlendEnabled ) {
      a &= ~(MACH64_ALPHA_BLEND_SRC_MASK | MACH64_ALPHA_BLEND_DST_MASK);

      switch ( ctx->Color.BlendSrcRGB ) {
      case GL_ZERO:
	 a |= MACH64_ALPHA_BLEND_SRC_ZERO;
	 break;
      case GL_ONE:
	 a |= MACH64_ALPHA_BLEND_SRC_ONE;
	 break;
      case GL_DST_COLOR:
	 a |= MACH64_ALPHA_BLEND_SRC_DESTCOLOR;
	 break;
      case GL_ONE_MINUS_DST_COLOR:
	 a |= MACH64_ALPHA_BLEND_SRC_INVDESTCOLOR;
	 break;
      case GL_SRC_ALPHA:
	 a |= MACH64_ALPHA_BLEND_SRC_SRCALPHA;
	 break;
      case GL_ONE_MINUS_SRC_ALPHA:
	 a |= MACH64_ALPHA_BLEND_SRC_INVSRCALPHA;
	 break;
      case GL_DST_ALPHA:
	 a |= MACH64_ALPHA_BLEND_SRC_DESTALPHA;
	 break;
      case GL_ONE_MINUS_DST_ALPHA:
	 a |= MACH64_ALPHA_BLEND_SRC_INVDESTALPHA;
	 break;
      case GL_SRC_ALPHA_SATURATE:
	 a |= MACH64_ALPHA_BLEND_SRC_SRCALPHASAT;
	 break;
      }

      switch ( ctx->Color.BlendDstRGB ) {
      case GL_ZERO:
	 a |= MACH64_ALPHA_BLEND_DST_ZERO;
	 break;
      case GL_ONE:
	 a |= MACH64_ALPHA_BLEND_DST_ONE;
	 break;
      case GL_SRC_COLOR:
	 a |= MACH64_ALPHA_BLEND_DST_SRCCOLOR;
	 break;
      case GL_ONE_MINUS_SRC_COLOR:
	 a |= MACH64_ALPHA_BLEND_DST_INVSRCCOLOR;
	 break;
      case GL_SRC_ALPHA:
	 a |= MACH64_ALPHA_BLEND_DST_SRCALPHA;
	 break;
      case GL_ONE_MINUS_SRC_ALPHA:
	 a |= MACH64_ALPHA_BLEND_DST_INVSRCALPHA;
	 break;
      case GL_DST_ALPHA:
	 a |= MACH64_ALPHA_BLEND_DST_DESTALPHA;
	 break;
      case GL_ONE_MINUS_DST_ALPHA:
	 a |= MACH64_ALPHA_BLEND_DST_INVDESTALPHA;
	 break;
      }

      t |=  MACH64_ALPHA_ENABLE;
   } else {
      t &= ~MACH64_ALPHA_ENABLE;
   }

   if ( mmesa->setup.misc_3d_state_cntl_reg != a ) {
      mmesa->setup.misc_3d_state_cntl_reg = a;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT | MACH64_UPLOAD_MASKS;
   }
   if ( mmesa->setup.tex_cntl_c != t ) {
      mmesa->setup.tex_cntl_c = t;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT | MACH64_UPLOAD_MASKS;
   }
#endif
}

static void mach64DDAlphaFunc( GLcontext *ctx, GLenum func, GLclampf ref )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_ALPHA;
}

static void mach64DDBlendEquation( GLcontext *ctx, GLenum mode )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_ALPHA;
}

static void mach64DDBlendFunc( GLcontext *ctx, GLenum sfactor, GLenum dfactor )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_ALPHA;
}

static void mach64DDBlendFuncSeparate( GLcontext *ctx,
				     GLenum sfactorRGB, GLenum dfactorRGB,
				     GLenum sfactorA, GLenum dfactorA )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_ALPHA;
}


/* =============================================================
 * Depth testing
 */

static void mach64UpdateZMode( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

#if 0
   CARD32 z = mmesa->setup.z_sten_cntl_c;
   CARD32 t = mmesa->setup.tex_cntl_c;

   if ( ctx->Depth.Test ) {
      z &= ~MACH64_Z_TEST_MASK;

      switch ( ctx->Depth.Func ) {
      case GL_NEVER:
	 z |= MACH64_Z_TEST_NEVER;
	 break;
      case GL_ALWAYS:
	 z |= MACH64_Z_TEST_ALWAYS;
	 break;
      case GL_LESS:
	 z |= MACH64_Z_TEST_LESS;
	 break;
      case GL_LEQUAL:
	 z |= MACH64_Z_TEST_LESSEQUAL;
	 break;
      case GL_EQUAL:
	 z |= MACH64_Z_TEST_EQUAL;
	 break;
      case GL_GEQUAL:
	 z |= MACH64_Z_TEST_GREATEREQUAL;
	 break;
      case GL_GREATER:
	 z |= MACH64_Z_TEST_GREATER;
	 break;
      case GL_NOTEQUAL:
	 z |= MACH64_Z_TEST_NEQUAL;
	 break;
      }

      t |=  MACH64_Z_ENABLE;
   } else {
      t &= ~MACH64_Z_ENABLE;
   }

   if ( ctx->Depth.Mask ) {
      t |=  MACH64_Z_WRITE_ENABLE;
   } else {
      t &= ~MACH64_Z_WRITE_ENABLE;
   }

   if ( mmesa->setup.z_sten_cntl_c != z ) {
      mmesa->setup.z_sten_cntl_c = z;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT;
   }
   if ( mmesa->setup.tex_cntl_c != t ) {
      mmesa->setup.tex_cntl_c = t;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT;
   }
#endif
}

static void mach64DDDepthFunc( GLcontext *ctx, GLenum func )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_DEPTH;
}

static void mach64DDDepthMask( GLcontext *ctx, GLboolean flag )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_DEPTH;
}

static void mach64DDClearDepth( GLcontext *ctx, GLclampd d )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   switch ( mmesa->glCtx->Visual->DepthBits ) {
   case 16:
      mmesa->ClearDepth = d * 0x0000ffff;
      break;
   case 24:
      mmesa->ClearDepth = d * 0x00ffffff;
      break;
   case 32:
      mmesa->ClearDepth = d * 0xffffffff;
      break;
   }
}


/* =============================================================
 * Fog
 */

static void mach64UpdateFogAttrib( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
#if 0
   CARD32 t = mmesa->setup.tex_cntl_c;
   GLubyte c[4];
   CARD32 col;

   if ( ctx->FogMode == FOG_FRAGMENT ) {
      t |=  MACH64_FOG_ENABLE;
   } else {
      t &= ~MACH64_FOG_ENABLE;
   }

   FLOAT_RGBA_TO_UBYTE_RGBA( c, ctx->Fog.Color );
   col = mach64PackColor( 32, c[0], c[1], c[2], c[3] );

   if ( mmesa->setup.fog_color_c != col ) {
      mmesa->setup.fog_color_c = col;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT;
   }
   if ( mmesa->setup.tex_cntl_c != t ) {
      mmesa->setup.tex_cntl_c = t;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT;
   }
#endif
}

static void mach64DDFogfv( GLcontext *ctx, GLenum pname, const GLfloat *param )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_FOG;
}


/* =============================================================
 * Clipping
 */

static void mach64UpdateClipping( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

#if 0
   if ( mmesa->driDrawable ) {
      __DRIdrawablePrivate *drawable = mmesa->driDrawable;
      int x1 = 0;
      int y1 = 0;
      int x2 = mmesa->driDrawable->w - 1;
      int y2 = mmesa->driDrawable->h - 1;

      if ( ctx->Scissor.Enabled ) {
	 if ( ctx->Scissor.X > x1 ) {
	    x1 = ctx->Scissor.X;
	 }
	 if ( drawable->h - ctx->Scissor.Y - ctx->Scissor.Height > y1 ) {
	    y1 = drawable->h - ctx->Scissor.Y - ctx->Scissor.Height;
	 }
	 if ( ctx->Scissor.X + ctx->Scissor.Width - 1 < x2 ) {
	    x2 = ctx->Scissor.X + ctx->Scissor.Width - 1;
	 }
	 if ( drawable->h - ctx->Scissor.Y - 1 < y2 ) {
	    y2 = drawable->h - ctx->Scissor.Y - 1;
	 }
      }

      x1 += mmesa->driDrawable->x;
      y1 += mmesa->driDrawable->y;
      x2 += mmesa->driDrawable->x;
      y2 += mmesa->driDrawable->y;

      if ( 0 ) {
	 fprintf( stderr, "%s: drawable %3d %3d %3d %3d\n",
		  __FUNCTION__,
		  mmesa->driDrawable->x,
		  mmesa->driDrawable->y,
		  mmesa->driDrawable->w,
		  mmesa->driDrawable->h );
	 fprintf( stderr, "%s: draw buf %3d %3d %3d %3d\n",
		  __FUNCTION__,
		  ctx->DrawBuffer->Xmin,
		  ctx->DrawBuffer->Ymin,
		  ctx->DrawBuffer->Xmax,
		  ctx->DrawBuffer->Ymax );
	 fprintf( stderr, "%s:  scissor %3d %3d %3d %3d\n",
		  __FUNCTION__,
		  ctx->Scissor.X,
		  ctx->Scissor.Y,
		  ctx->Scissor.Width,
		  ctx->Scissor.Height );
	 fprintf( stderr, "%s:    final %3d %3d %3d %3d\n",
		  __FUNCTION__, x1, y1, x2, y2 );
	 fprintf( stderr, "\n" );
      }

      mmesa->setup.sc_top_left_c = ((x1 << 0) |
				      (y1 << 16));
      mmesa->setup.sc_bottom_right_c = ((x2 << 0) |
					  (y2 << 16));

      mmesa->dirty |= MACH64_UPLOAD_CONTEXT;
   }
#endif
}

static void mach64DDScissor( GLcontext *ctx,
			   GLint x, GLint y, GLsizei w, GLsizei h )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_CLIP;
}


/* =============================================================
 * Culling
 */

static void mach64UpdateCull( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
#if 0
   CARD32 f = mmesa->setup.pm4_vc_fpu_setup;

   f &= ~MACH64_FRONT_DIR_MASK;

   switch ( ctx->Polygon.FrontFace ) {
   case GL_CW:
      f |= MACH64_FRONT_DIR_CW;
      break;
   case GL_CCW:
      f |= MACH64_FRONT_DIR_CCW;
      break;
   }

   f |= MACH64_BACKFACE_SOLID | MACH64_FRONTFACE_SOLID;

   if ( ctx->Polygon.CullFlag && ctx->PB->primitive == GL_POLYGON ) {
      switch ( ctx->Polygon.CullFaceMode ) {
      case GL_FRONT:
	 f &= ~MACH64_FRONTFACE_SOLID;
	 break;
      case GL_BACK:
	 f &= ~MACH64_BACKFACE_SOLID;
	 break;
      case GL_FRONT_AND_BACK:
	 f &= ~(MACH64_BACKFACE_SOLID |
		MACH64_FRONTFACE_SOLID);
	 break;
      }
   }

   if ( mmesa->setup.pm4_vc_fpu_setup != f ) {
      mmesa->setup.pm4_vc_fpu_setup = f;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT | MACH64_UPLOAD_SETUP;
   }
#endif
}

static void mach64DDCullFace( GLcontext *ctx, GLenum mode )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_CULL;
}

static void mach64DDFrontFace( GLcontext *ctx, GLenum mode )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_CULL;
}


/* =============================================================
 * Masks
 */

static void mach64UpdateMasks( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

#if 0
   GLuint mask = mach64PackColor( mmesa->BufferSize,
				ctx->Color.ColorMask[RCOMP],
				ctx->Color.ColorMask[GCOMP],
				ctx->Color.ColorMask[BCOMP],
				ctx->Color.ColorMask[ACOMP] );

   if ( mmesa->setup.plane_3d_mask_c != mask ) {
      mmesa->setup.plane_3d_mask_c = mask;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT | MACH64_UPLOAD_MASKS;
   }
#endif
}

static GLboolean mach64DDColorMask( GLcontext *ctx,
				  GLboolean r, GLboolean g,
				  GLboolean b, GLboolean a )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mmesa->new_state |= MACH64_NEW_MASKS;

   return GL_TRUE;
}


/* =============================================================
 * Rendering attributes
 *
 * We really don't want to recalculate all this every time we bind a
 * texture.  These things shouldn't change all that often, so it makes
 * sense to break them out of the core texture state update routines.
 */

static void mach64UpdateRenderAttrib( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
#if 0
   CARD32 t = mmesa->setup.tex_cntl_c;
   CARD32 bias = mmesa->lod_bias & 0xff;;

   t &= ~MACH64_LOD_BIAS_MASK;
   t |= (bias << MACH64_LOD_BIAS_SHIFT);

   if ( ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR ) {
      t |=  MACH64_SPEC_LIGHT_ENABLE;
   } else {
      t &= ~MACH64_SPEC_LIGHT_ENABLE;
   }

   if ( ctx->Color.DitherFlag ) {
      t |=  MACH64_DITHER_ENABLE;
   } else {
      t &= ~MACH64_DITHER_ENABLE;
   }

   if ( mmesa->setup.tex_cntl_c != t ) {
      mmesa->setup.tex_cntl_c = t;
      mmesa->dirty |= MACH64_UPLOAD_CONTEXT;
   }
#endif
}

static void mach64DDLightModelfv( GLcontext *ctx, GLenum pname,
				const GLfloat *param )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   if ( pname == GL_LIGHT_MODEL_COLOR_CONTROL ) {
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_RENDER;
   }
}

static void mach64DDShadeModel( GLcontext *ctx, GLenum mode )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
#if 0
   CARD32 s = mmesa->setup.pm4_vc_fpu_setup;

   s &= ~MACH64_FPU_COLOR_MASK;

   switch ( mode ) {
   case GL_FLAT:
      s |= MACH64_FPU_COLOR_FLAT;
      break;
   case GL_SMOOTH:
      s |= MACH64_FPU_COLOR_GOURAUD;
      break;
   default:
      return;
   }

   if ( mmesa->setup.pm4_vc_fpu_setup != s ) {
      FLUSH_BATCH( mmesa );
      mmesa->setup.pm4_vc_fpu_setup = s;

      mmesa->new_state |= MACH64_NEW_CONTEXT;
      mmesa->dirty |= MACH64_UPLOAD_SETUP;
   }
#endif
}


/* =============================================================
 * Window position
 */

void mach64UpdateWindow( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
#if 0
   int x = mmesa->driDrawable->x;
   int y = mmesa->driDrawable->y;

   mmesa->setup.window_xy_offset = ((y << MACH64_WINDOW_Y_SHIFT) |
				      (x << MACH64_WINDOW_X_SHIFT));

   mmesa->dirty |= MACH64_UPLOAD_CONTEXT | MACH64_UPLOAD_WINDOW;
#endif
}


/* =============================================================
 * Miscellaneous
 */

static void mach64DDClearColor( GLcontext *ctx,
			      GLubyte r, GLubyte g, GLubyte b, GLubyte a )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

#if 0
   mmesa->ClearColor = mach64PackColor( mmesa->mach64Screen->depth,
					r, g, b, a );
#endif
}

static void mach64DDColor( GLcontext *ctx,
			 GLubyte r, GLubyte g, GLubyte b, GLubyte a )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

#if 0
   mmesa->Color = mach64PackColor( mmesa->mach64Screen->depth,
				   r, g, b, a );
#endif
}

static void mach64DDLogicOpCode( GLcontext *ctx, GLenum opcode )
{
#if 0
   if ( ctx->Color.ColorLogicOpEnabled ) {
      mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

      FLUSH_BATCH( mmesa );

      if ( opcode == GL_COPY ) {
         mmesa->Fallback &= ~MACH64_FALLBACK_LOGICOP;
      } else {
         mmesa->Fallback |= MACH64_FALLBACK_LOGICOP;
      }
   }
#endif
}

static GLboolean mach64DDSetDrawBuffer( GLcontext *ctx, GLenum mode )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   int found = GL_TRUE;

   if ( 0 ) {
      fprintf( stderr, "%s: mode=%s\n",
	       __FUNCTION__, gl_lookup_enum_by_nr( mode ) );
   }

   FLUSH_BATCH( mmesa );

   if ( mmesa->DrawBuffer != mode ) {
      mmesa->DrawBuffer = mode;
      /* mmesa->Fallback &= ~MACH64_FALLBACK_DRAW_BUFFER; */

      switch ( mode ) {
      case GL_FRONT_LEFT:
	 mmesa->drawOffset = mmesa->mach64Screen->frontOffset;
	 mmesa->drawPitch  = mmesa->mach64Screen->frontPitch;
	 break;
      case GL_BACK_LEFT:
	 mmesa->drawOffset = mmesa->mach64Screen->backOffset;
	 mmesa->drawPitch  = mmesa->mach64Screen->backPitch;
	 break;
      default:
	 /* mmesa->Fallback |= MACH64_FALLBACK_DRAW_BUFFER; */
	 found = GL_FALSE;
	 break;
      }

#if 0
      mmesa->setup.dst_pitch_offset_c = (((mmesa->drawPitch/8) << 21) |
					   (mmesa->drawOffset >> 5));
      mmesa->new_state |= MACH64_NEW_WINDOW;
#endif
   }

   return found;
}

static void mach64DDSetReadBuffer( GLcontext *ctx,
				 GLframebuffer *colorBuffer,
				 GLenum mode )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   /* mmesa->Fallback &= ~MACH64_FALLBACK_READ_BUFFER; */

   switch ( mode ) {
   case GL_FRONT_LEFT:
      mmesa->readOffset = mmesa->mach64Screen->frontOffset;
      mmesa->readPitch  = mmesa->mach64Screen->frontPitch;
      break;
   case GL_BACK_LEFT:
      mmesa->readOffset = mmesa->mach64Screen->backOffset;
      mmesa->readPitch  = mmesa->mach64Screen->backPitch;
      break;
   default:
      /* mmesa->Fallback |= MACH64_FALLBACK_READ_BUFFER; */
      break;
   }
}


/* =============================================================
 * State enable/disable
 */

static void mach64DDEnable( GLcontext *ctx, GLenum cap, GLboolean state )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

#if 0
   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %s = %s )\n",
	       __FUNCTION__, gl_lookup_enum_by_nr( cap ),
	       state ? "GL_TRUE" : "GL_FALSE" );
   }

   switch ( cap ) {
   case GL_ALPHA_TEST:
   case GL_BLEND:
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_ALPHA;
      break;

   case GL_CULL_FACE:
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_CULL;
      break;

   case GL_DEPTH_TEST:
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_DEPTH;
      break;

   case GL_DITHER:
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_RENDER;
      break;

   case GL_FOG:
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_FOG;
      break;

   case GL_INDEX_LOGIC_OP:
   case GL_COLOR_LOGIC_OP:
      FLUSH_BATCH( mmesa );
      if ( state && ctx->Color.LogicOp != GL_COPY ) {
         mmesa->Fallback |= MACH64_FALLBACK_LOGICOP;
      } else {
         mmesa->Fallback &= ~MACH64_FALLBACK_LOGICOP;
      }
      break;

   case GL_SCISSOR_TEST:
      FLUSH_BATCH( mmesa );
      mmesa->scissor = state;
      mmesa->new_state |= MACH64_NEW_CLIP;
      break;

   case GL_TEXTURE_1D:
   case GL_TEXTURE_2D:
   case GL_TEXTURE_3D:
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_TEXTURE;
      break;

   case GL_POLYGON_STIPPLE:
      if ( (ctx->Driver.TriangleCaps & DD_TRI_STIPPLE) &&
	   ctx->PB->primitive == GL_POLYGON )
      {
	 FLUSH_BATCH( mmesa );
	 mmesa->setup.dp_gui_master_cntl_c &= ~MACH64_GMC_BRUSH_NONE;
	 if ( state ) {
	    mmesa->setup.dp_gui_master_cntl_c |=
	       MACH64_GMC_BRUSH_32x32_MONO_FG_LA;
	 } else {
	    mmesa->setup.dp_gui_master_cntl_c |=
	       MACH64_GMC_BRUSH_SOLID_COLOR;
	 }
	 mmesa->new_state |= MACH64_NEW_CONTEXT;
	 mmesa->dirty |= MACH64_UPLOAD_CONTEXT;
      }
      break;

   default:
      return;
   }
#endif
}


/* =============================================================
 * State initialization, management
 */

static void mach64DDPrintDirty( const char *msg, GLuint state )
{
   fprintf( stderr,
	    "%s: (0x%x) %s%s%s%s%s%s%s%s%s%s%s\n",
	    msg,
	    state,
	    (state & MACH64_UPLOAD_CORE)	? "core, " : "",
	    (state & MACH64_UPLOAD_CONTEXT)	? "context, " : "",
	    (state & MACH64_UPLOAD_SETUP)	? "setup, " : "",
	    (state & MACH64_UPLOAD_TEX0)	? "tex0, " : "",
	    (state & MACH64_UPLOAD_TEX1)	? "tex1, " : "",
	    (state & MACH64_UPLOAD_TEX0IMAGES)	? "tex0 images, " : "",
	    (state & MACH64_UPLOAD_TEX1IMAGES)	? "tex1 images, " : "",
	    (state & MACH64_UPLOAD_MASKS)	? "masks, " : "",
	    (state & MACH64_UPLOAD_WINDOW)	? "window, " : "",
	    (state & MACH64_UPLOAD_CLIPRECTS)	? "cliprects, " : "",
	    (state & MACH64_REQUIRE_QUIESCENCE)	? "quiescence, " : "" );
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
void mach64EmitHwStateLocked( mach64ContextPtr mmesa )
{
#if 0
   MACH64SAREAPrivPtr sarea = mmesa->sarea;
   mach64_context_regs_t *regs = &(mmesa->setup);
   mach64TexObjPtr t0 = mmesa->CurrentTexObj[0];
   mach64TexObjPtr t1 = mmesa->CurrentTexObj[1];

   if ( MACH64_DEBUG & DEBUG_VERBOSE_MSG ) {
      mach64DDPrintDirty( "mach64EmitHwStateLocked", mmesa->dirty );
   }

   if ( mmesa->dirty & MACH64_UPLOAD_TEX0IMAGES ) {
      if ( t0 ) mach64UploadTexImages( mmesa, t0 );
      mmesa->dirty &= ~MACH64_UPLOAD_TEX0IMAGES;
   }
   if ( mmesa->dirty & MACH64_UPLOAD_TEX1IMAGES ) {
      if ( t1 ) mach64UploadTexImages( mmesa, t1 );
      mmesa->dirty &= ~MACH64_UPLOAD_TEX1IMAGES;
   }

   if ( mmesa->dirty & (MACH64_UPLOAD_CONTEXT |
			  MACH64_UPLOAD_SETUP |
			  MACH64_UPLOAD_MASKS |
			  MACH64_UPLOAD_WINDOW |
			  MACH64_UPLOAD_CORE |
			  MACH64_UPLOAD_TEX0) ) {
      memcpy( &sarea->ContextState, regs, sizeof(sarea->ContextState) );
   }

   if ( (mmesa->dirty & MACH64_UPLOAD_TEX0) && t0 ) {
      memcpy( &sarea->TexState[0], &t0->setup, sizeof(sarea->TexState[0]) );
   }

   if ( (mmesa->dirty & MACH64_UPLOAD_TEX1) && t1 ) {
      memcpy( &sarea->TexState[1], &t1->setup, sizeof(sarea->TexState[1]) );
   }

   sarea->vertsize = mmesa->vertsize;
   sarea->vc_format = mmesa->vc_format;

   /* Turn off the texture cache flushing */
   mmesa->setup.tex_cntl_c &= ~MACH64_TEX_CACHE_FLUSH;

   sarea->dirty |= mmesa->dirty;
   mmesa->dirty &= MACH64_UPLOAD_CLIPRECTS;
#endif
}

static void mach64DDPrintState( const char *msg, GLuint flags )
{
   fprintf( stderr,
	    "%s: (0x%x) %s%s%s%s%s%s%s%s%s\n",
	    msg,
	    flags,
	    (flags & MACH64_NEW_CONTEXT)	? "context, " : "",
	    (flags & MACH64_NEW_ALPHA)		? "alpha, " : "",
	    (flags & MACH64_NEW_DEPTH)		? "depth, " : "",
	    (flags & MACH64_NEW_FOG)		? "fog, " : "",
	    (flags & MACH64_NEW_CLIP)		? "clip, " : "",
	    (flags & MACH64_NEW_TEXTURE)	? "texture, " : "",
	    (flags & MACH64_NEW_CULL)		? "cull, " : "",
	    (flags & MACH64_NEW_MASKS)		? "masks, " : "",
	    (flags & MACH64_NEW_WINDOW)		? "window, " : "" );
}

/* Update the hardware state */
void mach64DDUpdateHWState( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   int new_state = mmesa->new_state;

   if ( new_state )
   {
#if 0
      FLUSH_BATCH( mmesa );

      mmesa->new_state = 0;

      if ( MACH64_DEBUG & DEBUG_VERBOSE_MSG )
	 mach64DDPrintState( "mach64UpdateHwState", new_state );

      /* Update the various parts of the context's state.
       */
      if ( new_state & MACH64_NEW_ALPHA )
	 mach64UpdateAlphaMode( ctx );

      if ( new_state & MACH64_NEW_DEPTH )
	 mach64UpdateZMode( ctx );

      if ( new_state & MACH64_NEW_FOG )
	 mach64UpdateFogAttrib( ctx );

      if ( new_state & MACH64_NEW_CLIP )
	 mach64UpdateClipping( ctx );

      if ( new_state & MACH64_NEW_CULL )
	 mach64UpdateCull( ctx );

      if ( new_state & MACH64_NEW_MASKS )
	 mach64UpdateMasks( ctx );

      if ( new_state & MACH64_NEW_RENDER )
	 mach64UpdateRenderAttrib( ctx );

      if ( new_state & MACH64_NEW_WINDOW )
	 mach64UpdateWindow( ctx );

      if ( new_state & MACH64_NEW_TEXTURE )
	 mach64UpdateTextureState( ctx );
#endif
   }
}

/* This is called when Mesa switches between rendering triangle
 * primitives (such as GL_POLYGON, GL_QUADS, GL_TRIANGLE_STRIP, etc),
 * and lines, points and bitmaps.
 *
 * As the mach64 uses triangles to render lines and points, it is
 * necessary to turn off hardware culling when rendering these
 * primitives.
 */
static void mach64DDReducedPrimitiveChange( GLcontext *ctx, GLenum prim )
{
#if 0
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   CARD32 f = mmesa->setup.pm4_vc_fpu_setup;

   f |= MACH64_BACKFACE_SOLID | MACH64_FRONTFACE_SOLID;

   if ( ctx->Polygon.CullFlag && ctx->PB->primitive == GL_POLYGON ) {
      switch ( ctx->Polygon.CullFaceMode ) {
      case GL_FRONT:
	 f &= ~MACH64_FRONTFACE_SOLID;
	 break;
      case GL_BACK:
	 f &= ~MACH64_BACKFACE_SOLID;
	 break;
      case GL_FRONT_AND_BACK:
	 f &= ~(MACH64_BACKFACE_SOLID |
		MACH64_FRONTFACE_SOLID);
	 break;
      }
   }

   if ( mmesa->setup.pm4_vc_fpu_setup != f ) {
      FLUSH_BATCH( mmesa );
      mmesa->setup.pm4_vc_fpu_setup = f;

      /* NOTE: Only upload the setup state, everything else has been
       * uploaded by the usual means already.
       */
      mmesa->dirty |= MACH64_UPLOAD_SETUP;
   }
#endif
}


#define INTERESTED (~(NEW_MODELVIEW |		\
		      NEW_PROJECTION |		\
		      NEW_TEXTURE_MATRIX |	\
		      NEW_USER_CLIP |		\
		      NEW_CLIENT_STATE))

void mach64DDUpdateState( GLcontext *ctx )
{
#if 0
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   if ( ctx->NewState & INTERESTED ) {
      mach64DDChooseRenderState( ctx );
      mach64DDChooseRasterSetupFunc( ctx );
   }

   /* Need to do this here to detect texture fallbacks before
    * setting triangle functions.
    */
   if ( mmesa->new_state & MACH64_NEW_TEXTURE ) {
      mach64DDUpdateHWState( ctx );
   }

   if ( !mmesa->Fallback ) {
      ctx->IndirectTriangles &= ~DD_SW_RASTERIZE;
      ctx->IndirectTriangles |= mmesa->IndirectTriangles;

      ctx->Driver.PointsFunc     = mmesa->PointsFunc;
      ctx->Driver.LineFunc       = mmesa->LineFunc;
      ctx->Driver.TriangleFunc   = mmesa->TriangleFunc;
      ctx->Driver.QuadFunc       = mmesa->QuadFunc;
   }
#endif

   ctx->IndirectTriangles |= DD_SW_RASTERIZE;
}


/* Initialize the context's hardware state */
void mach64DDInitState( mach64ContextPtr mmesa )
{
#if 0
   int dst_bpp, depth_bpp;
   CARD32 bias;

   switch ( mmesa->BufferSize ) {
   case  8: dst_bpp = MACH64_GMC_DST_8BPP_CI; break;
   case 15: dst_bpp = MACH64_GMC_DST_15BPP;   break;
   case 16: dst_bpp = MACH64_GMC_DST_16BPP;   break;
   case 24: dst_bpp = MACH64_GMC_DST_24BPP;   break;
   case 32: dst_bpp = MACH64_GMC_DST_32BPP;   break;
   default:
      fprintf( stderr, "Error: Unsupported pixel depth %d... exiting\n",
	       mmesa->BufferSize );
      exit( -1 );
   }

   switch ( mmesa->DepthSize ) {
   case 16:
      mmesa->ClearDepth = 0x0000ffff;
      depth_bpp = MACH64_Z_PIX_WIDTH_16;
      mmesa->depth_scale = 1.0 / 65536.0;
      break;
   case 24:
      mmesa->ClearDepth = 0x00ffffff;
      depth_bpp = MACH64_Z_PIX_WIDTH_24;
      mmesa->depth_scale = 1.0 / 16777216.0;
      break;
   case 32:
      mmesa->ClearDepth = 0xffffffff;
      depth_bpp = MACH64_Z_PIX_WIDTH_32;
      mmesa->depth_scale = 1.0 / 4294967296.0;
      break;
   default:
      fprintf( stderr, "Error: Unsupported depth %d... exiting\n",
	       mmesa->DepthSize );
      exit( -1 );
   }

   mmesa->ClearColor = 0x00000000;

   mmesa->RenderIndex  = MACH64_FALLBACK_BIT;
   mmesa->PointsFunc   = NULL;
   mmesa->LineFunc     = NULL;
   mmesa->TriangleFunc = NULL;
   mmesa->QuadFunc     = NULL;

   mmesa->IndirectTriangles = 0;
   mmesa->Fallback = 0;
#endif

   if ( mmesa->glCtx->Visual->DBflag ) {
      mmesa->DrawBuffer = GL_BACK_LEFT;
      mmesa->drawOffset = mmesa->readOffset =
	 mmesa->mach64Screen->backOffset;
      mmesa->drawPitch = mmesa->readPitch =
	 mmesa->mach64Screen->backPitch;
   } else {
      mmesa->DrawBuffer = GL_FRONT_LEFT;
      mmesa->drawOffset = mmesa->readOffset =
	 mmesa->mach64Screen->frontOffset;
      mmesa->drawPitch = mmesa->readPitch =
	 mmesa->mach64Screen->frontPitch;
   }

#if 0
   /* Harware state:
    */
   mmesa->setup.dst_pitch_offset_c = (((mmesa->drawPitch/8) << 21) |
					(mmesa->drawOffset >> 5));

   mmesa->setup.dp_gui_master_cntl_c = (MACH64_GMC_DST_PITCH_OFFSET_CNTL |
					  MACH64_GMC_DST_CLIPPING |
					  MACH64_GMC_BRUSH_SOLID_COLOR |
					  dst_bpp |
					  MACH64_GMC_SRC_DATATYPE_COLOR |
					  MACH64_GMC_BYTE_MSB_TO_LSB |
					  MACH64_GMC_CONVERSION_TEMP_6500 |
					  MACH64_ROP3_S |
					  MACH64_DP_SRC_SOURCE_MEMORY |
					  MACH64_GMC_3D_FCN_EN |
					  MACH64_GMC_CLR_CMP_CNTL_DIS |
					  MACH64_GMC_AUX_CLIP_DIS |
					  MACH64_GMC_WR_MSK_DIS);

   mmesa->setup.sc_top_left_c     = 0x00000000;
   mmesa->setup.sc_bottom_right_c = 0x1fff1fff;

   mmesa->setup.z_offset_c = mmesa->mach64Screen->depthOffset;
   mmesa->setup.z_pitch_c = ((mmesa->mach64Screen->depthPitch >> 3) |
			       MACH64_Z_TILE);

   mmesa->setup.z_sten_cntl_c = (depth_bpp |
				   MACH64_Z_TEST_LESS |
				   MACH64_STENCIL_TEST_ALWAYS |
				   MACH64_STENCIL_S_FAIL_KEEP |
				   MACH64_STENCIL_ZPASS_KEEP |
				   MACH64_STENCIL_ZFAIL_KEEP);

   bias = mmesa->lod_bias & 0xff;
   mmesa->setup.tex_cntl_c = (MACH64_Z_WRITE_ENABLE |
				MACH64_SHADE_ENABLE |
				MACH64_DITHER_ENABLE |
				MACH64_ALPHA_IN_TEX_COMPLETE_A |
				MACH64_LIGHT_DIS |
				MACH64_ALPHA_LIGHT_DIS |
				MACH64_TEX_CACHE_FLUSH |
				(bias << MACH64_LOD_BIAS_SHIFT));

   mmesa->setup.misc_3d_state_cntl_reg = (MACH64_MISC_SCALE_3D_TEXMAP_SHADE |
					    MACH64_MISC_SCALE_PIX_REPLICATE |
					    MACH64_ALPHA_COMB_ADD_CLAMP |
					    MACH64_FOG_VERTEX |
					    MACH64_ALPHA_BLEND_SRC_ONE |
					    MACH64_ALPHA_BLEND_DST_ZERO |
					    MACH64_ALPHA_TEST_ALWAYS);

   mmesa->setup.texture_clr_cmp_clr_c = 0x00000000;
   mmesa->setup.texture_clr_cmp_msk_c = 0xffffffff;

   mmesa->setup.fog_color_c = 0x00000000;

   mmesa->setup.pm4_vc_fpu_setup = (MACH64_FRONT_DIR_CCW |
				      MACH64_BACKFACE_SOLID |
				      MACH64_FRONTFACE_SOLID |
				      MACH64_FPU_COLOR_GOURAUD |
				      MACH64_FPU_SUB_PIX_2BITS |
				      MACH64_FPU_MODE_3D |
				      MACH64_TRAP_BITS_DISABLE |
				      MACH64_XFACTOR_2 |
				      MACH64_YFACTOR_2 |
				      MACH64_FLAT_SHADE_VERTEX_OGL |
				      MACH64_FPU_ROUND_TRUNCATE |
				      MACH64_WM_SEL_8DW);

   mmesa->setup.setup_cntl = (MACH64_COLOR_GOURAUD |
				MACH64_PRIM_TYPE_TRI |
				MACH64_TEXTURE_ST_MULT_W |
				MACH64_STARTING_VERTEX_1 |
				MACH64_ENDING_VERTEX_3 |
				MACH64_SU_POLY_LINE_NOT_LAST |
				MACH64_SUB_PIX_2BITS);

   mmesa->setup.tex_size_pitch_c = 0x00000000;
   mmesa->setup.constant_color_c = 0x00ffffff;

   mmesa->setup.dp_write_mask   = 0xffffffff;
   mmesa->setup.sten_ref_mask_c = 0xffff0000;
   mmesa->setup.plane_3d_mask_c = 0xffffffff;

   mmesa->setup.window_xy_offset = 0x00000000;

   mmesa->setup.scale_3d_cntl = (MACH64_SCALE_DITHER_TABLE |
				   MACH64_TEX_CACHE_SIZE_FULL |
				   MACH64_DITHER_INIT_RESET |
				   MACH64_SCALE_3D_TEXMAP_SHADE |
				   MACH64_SCALE_PIX_REPLICATE |
				   MACH64_ALPHA_COMB_ADD_CLAMP |
				   MACH64_FOG_VERTEX |
				   MACH64_ALPHA_BLEND_SRC_ONE |
				   MACH64_ALPHA_BLEND_DST_ZERO |
				   MACH64_ALPHA_TEST_ALWAYS |
				   MACH64_COMPOSITE_SHADOW_CMP_EQUAL |
				   MACH64_TEX_MAP_ALPHA_IN_TEXTURE |
				   MACH64_TEX_CACHE_LINE_SIZE_4QW);
#endif

   mmesa->new_state = MACH64_NEW_ALL;
}

/* Initialize the driver's state functions */
void mach64DDInitStateFuncs( GLcontext *ctx )
{
   ctx->Driver.UpdateState		= mach64DDUpdateState;

   ctx->Driver.ClearIndex		= NULL;
   ctx->Driver.ClearColor		= mach64DDClearColor;
   ctx->Driver.Index			= NULL;
   ctx->Driver.Color			= mach64DDColor;
   ctx->Driver.SetDrawBuffer		= mach64DDSetDrawBuffer;
   ctx->Driver.SetReadBuffer		= mach64DDSetReadBuffer;

   ctx->Driver.IndexMask		= NULL;
   ctx->Driver.ColorMask		= mach64DDColorMask;
   ctx->Driver.LogicOp			= NULL;
   ctx->Driver.Dither			= NULL;

   ctx->Driver.NearFar			= NULL;

   ctx->Driver.RenderStart		= mach64DDUpdateHWState;
   ctx->Driver.RenderFinish		= NULL;
   ctx->Driver.RasterSetup		= NULL;

   ctx->Driver.RenderVBClippedTab	= NULL;
   ctx->Driver.RenderVBCulledTab	= NULL;
   ctx->Driver.RenderVBRawTab		= NULL;

   ctx->Driver.ReducedPrimitiveChange	= mach64DDReducedPrimitiveChange;
   ctx->Driver.MultipassFunc		= NULL;

   ctx->Driver.AlphaFunc		= mach64DDAlphaFunc;
   ctx->Driver.BlendEquation		= mach64DDBlendEquation;
   ctx->Driver.BlendFunc		= mach64DDBlendFunc;
   ctx->Driver.BlendFuncSeparate	= mach64DDBlendFuncSeparate;
   ctx->Driver.ClearDepth		= mach64DDClearDepth;
   ctx->Driver.CullFace			= mach64DDCullFace;
   ctx->Driver.FrontFace		= mach64DDFrontFace;
   ctx->Driver.DepthFunc		= mach64DDDepthFunc;
   ctx->Driver.DepthMask		= mach64DDDepthMask;
   ctx->Driver.DepthRange		= NULL;
   ctx->Driver.Enable			= mach64DDEnable;
   ctx->Driver.Fogfv			= mach64DDFogfv;
   ctx->Driver.Hint			= NULL;
   ctx->Driver.Lightfv			= NULL;
   ctx->Driver.LightModelfv		= mach64DDLightModelfv;
   ctx->Driver.LogicOpcode		= mach64DDLogicOpCode;
   ctx->Driver.PolygonMode		= NULL;
   ctx->Driver.PolygonStipple		= NULL;
   ctx->Driver.Scissor			= mach64DDScissor;
   ctx->Driver.ShadeModel		= mach64DDShadeModel;
   ctx->Driver.ClearStencil		= NULL;
   ctx->Driver.StencilFunc		= NULL;
   ctx->Driver.StencilMask		= NULL;
   ctx->Driver.StencilOp		= NULL;
   ctx->Driver.Viewport			= NULL;
}
