/* $XFree86$ */
/**************************************************************************

Copyright 2000, 2001 ATI Technologies Inc., Ontario, Canada, and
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
#include "enums.h"
#include "colormac.h"

#include "swrast/swrast.h"
#include "array_cache/acache.h"
#include "tnl/tnl.h"
#include "tnl/t_pipeline.h"
#include "swrast_setup/swrast_setup.h"

/* =============================================================
 * Alpha blending
 */
static void radeonAlphaFunc( GLcontext *ctx, GLenum func, GLclampf ref )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   RADEON_STATECHANGE( rmesa, RADEON_UPLOAD_CONTEXT );

   rmesa->s_context.pp_misc &= ~(RADEON_ALPHA_TEST_OP_MASK | 
				 RADEON_REF_ALPHA_MASK);

   switch ( ctx->Color.AlphaFunc ) {
   case GL_NEVER:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_FAIL;
      break;
   case GL_LESS:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_LESS;
      break;
   case GL_LEQUAL:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_LEQUAL;
      break;
   case GL_EQUAL:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_EQUAL;
      break;
   case GL_GEQUAL:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_GEQUAL;
      break;
   case GL_GREATER:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_GREATER;
      break;
   case GL_NOTEQUAL:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_NEQUAL;
      break;
   case GL_ALWAYS:
      rmesa->s_context.pp_misc |= RADEON_ALPHA_TEST_PASS;
      break;
   }

   rmesa->s_context.pp_misc |= 
      (ctx->Color.AlphaRef & RADEON_REF_ALPHA_MASK);
}

static void radeonBlendEquation( GLcontext *ctx, GLenum mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   
   /* BlendEquation sets ColorLogicOpEnabled in an unexpected 
    * manner.  
    */
   FALLBACK( rmesa, RADEON_FALLBACK_LOGICOP,
	     (ctx->Color.ColorLogicOpEnabled && 
	      ctx->Color.LogicOp != GL_COPY));

}

static void radeonBlendFunc( GLcontext *ctx, GLenum sfactor, GLenum dfactor )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint s = rmesa->s_context.rb3d_blendcntl & ~(RADEON_SRC_BLEND_MASK | 
						  RADEON_DST_BLEND_MASK);


   RADEON_STATECHANGE( rmesa, RADEON_UPLOAD_CONTEXT );

   switch ( ctx->Color.BlendSrcRGB ) {
   case GL_ZERO:
      s |= RADEON_SRC_BLEND_GL_ZERO;
      break;
   case GL_ONE:
      s |= RADEON_SRC_BLEND_GL_ONE;
      break;
   case GL_DST_COLOR:
      s |= RADEON_SRC_BLEND_GL_DST_COLOR;
      break;
   case GL_ONE_MINUS_DST_COLOR:
      s |= RADEON_SRC_BLEND_GL_ONE_MINUS_DST_COLOR;
      break;
   case GL_SRC_ALPHA:
      s |= RADEON_SRC_BLEND_GL_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      s |= RADEON_SRC_BLEND_GL_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      s |= RADEON_SRC_BLEND_GL_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      s |= RADEON_SRC_BLEND_GL_ONE_MINUS_DST_ALPHA;
      break;
   case GL_SRC_ALPHA_SATURATE:
      s |= RADEON_SRC_BLEND_GL_SRC_ALPHA_SATURATE;
      break;
   }

   switch ( ctx->Color.BlendDstRGB ) {
   case GL_ZERO:
      s |= RADEON_DST_BLEND_GL_ZERO;
      break;
   case GL_ONE:
      s |= RADEON_DST_BLEND_GL_ONE;
      break;
   case GL_SRC_COLOR:
      s |= RADEON_DST_BLEND_GL_SRC_COLOR;
      break;
   case GL_ONE_MINUS_SRC_COLOR:
      s |= RADEON_DST_BLEND_GL_ONE_MINUS_SRC_COLOR;
      break;
   case GL_SRC_ALPHA:
      s |= RADEON_DST_BLEND_GL_SRC_ALPHA;
      break;
   case GL_ONE_MINUS_SRC_ALPHA:
      s |= RADEON_DST_BLEND_GL_ONE_MINUS_SRC_ALPHA;
      break;
   case GL_DST_ALPHA:
      s |= RADEON_DST_BLEND_GL_DST_ALPHA;
      break;
   case GL_ONE_MINUS_DST_ALPHA:
      s |= RADEON_DST_BLEND_GL_ONE_MINUS_DST_ALPHA;
      break;
   }

   rmesa->s_context.rb3d_blendcntl = s;
}

static void radeonBlendFuncSeparate( GLcontext *ctx,
				     GLenum sfactorRGB, GLenum dfactorRGB,
				     GLenum sfactorA, GLenum dfactorA )
{
   radeonBlendFunc( ctx, sfactorRGB, dfactorRGB );
}


/* =============================================================
 * Depth testing
 */

static void radeonDepthFunc( GLcontext *ctx, GLenum func )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
   rmesa->s_context.rb3d_zstencilcntl &= ~RADEON_Z_TEST_MASK;

/*        rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_ALWAYS; */
/*        return; */

   switch ( ctx->Depth.Func ) {
   case GL_NEVER:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_NEVER;
      break;
   case GL_ALWAYS:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_ALWAYS;
      break;
   case GL_LESS:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_LESS;
      break;
   case GL_LEQUAL:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_LEQUAL;
      break;
   case GL_EQUAL:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_EQUAL;
      break;
   case GL_GEQUAL:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_GEQUAL;
      break;
   case GL_GREATER:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_GREATER;
      break;
   case GL_NOTEQUAL:
      rmesa->s_context.rb3d_zstencilcntl |= RADEON_Z_TEST_NEQUAL;
      break;
   }
}


static void radeonDepthMask( GLcontext *ctx, GLboolean flag )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);

   if ( ctx->Depth.Mask ) {
      rmesa->s_context.rb3d_zstencilcntl |=  RADEON_Z_WRITE_ENABLE;
   } else {
      rmesa->s_context.rb3d_zstencilcntl &= ~RADEON_Z_WRITE_ENABLE;
   }
}

static void radeonClearDepth( GLcontext *ctx, GLclampd d )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   switch ( rmesa->s_context.rb3d_zstencilcntl & RADEON_DEPTH_FORMAT_MASK ) {
   case RADEON_DEPTH_FORMAT_16BIT_INT_Z:
      rmesa->ClearDepth = d * 0x0000ffff;
      break;
   case RADEON_DEPTH_FORMAT_24BIT_INT_Z:
      rmesa->ClearDepth = d * 0x00ffffff;
      break;
   }
}


/* =============================================================
 * Fog
 */

static void radeonFogfv( GLcontext *ctx, GLenum pname, const GLfloat *param )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLchan c[4];

   RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
   UNCLAMPED_FLOAT_TO_RGB_CHAN( c, ctx->Fog.Color );
   rmesa->s_context.pp_fog_color = radeonPackColor( 4, c[0], c[1], c[2], 0 );
}


/* =============================================================
 * Clipping
 */

static void radeonUpdateScissor( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   if ( rmesa->driDrawable ) {
      __DRIdrawablePrivate *drawable = rmesa->driDrawable;

      int x = ctx->Scissor.X;
      int y = drawable->h - ctx->Scissor.Y - ctx->Scissor.Height;
      int w = ctx->Scissor.X + ctx->Scissor.Width - 1;
      int h = drawable->h - ctx->Scissor.Y - 1;

      rmesa->scissor_rect.x1 = x + rmesa->driDrawable->x;
      rmesa->scissor_rect.y1 = y + rmesa->driDrawable->y;
      rmesa->scissor_rect.x2 = w + rmesa->driDrawable->x + 1;
      rmesa->scissor_rect.y2 = h + rmesa->driDrawable->y + 1;

      if (ctx->Scissor.Enabled)
	 rmesa->upload_cliprects = 1; 
   }
}


static void radeonScissor( GLcontext *ctx,
			     GLint x, GLint y, GLsizei w, GLsizei h )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   if (ctx->Scissor.Enabled) 
      RADEON_FIREVERTICES(rmesa);	/* don't pipeline cliprect changes */

   radeonUpdateScissor( ctx );
}


/* =============================================================
 * Culling
 */

static void radeonCullFace( GLcontext *ctx, GLenum unused )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   CARD32 s = rmesa->s_setup.se_cntl;

   s |= RADEON_FFACE_SOLID | RADEON_BFACE_SOLID;

   if ( ctx->Polygon.CullFlag ) {
      switch ( ctx->Polygon.CullFaceMode ) {
      case GL_FRONT:
	 s &= ~RADEON_FFACE_SOLID;
	 break;
      case GL_BACK:
	 s &= ~RADEON_BFACE_SOLID;
	 break;
      case GL_FRONT_AND_BACK:
	 s &= ~(RADEON_FFACE_SOLID | RADEON_BFACE_SOLID);
	 break;
      }
   }

   if ( rmesa->s_setup.se_cntl != s ) {
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_SETUP);
      rmesa->s_setup.se_cntl = s;
   }
}

static void radeonFrontFace( GLcontext *ctx, GLenum mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_SETUP);
   rmesa->s_setup.se_cntl &= ~RADEON_FFACE_CULL_DIR_MASK;

   switch ( mode ) {
   case GL_CW:
      rmesa->s_setup.se_cntl |= RADEON_FFACE_CULL_CW;
      break;
   case GL_CCW:
      rmesa->s_setup.se_cntl |= RADEON_FFACE_CULL_CCW;
      break;
   }

}



/* =============================================================
 * Line state
 */
static void radeonLineWidth( GLcontext *ctx, GLfloat widthf )
{
}

static void radeonLineStipple( GLcontext *ctx, GLint factor, GLushort pattern )
{
}

static void radeonResetLineStipple( GLcontext *ctx )
{
   _swrast_ResetLineStipple( ctx );
}


/* =============================================================
 * Masks
 */
static void radeonColorMask( GLcontext *ctx,
			     GLboolean r, GLboolean g,
			     GLboolean b, GLboolean a )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint mask = radeonPackColor( rmesa->radeonScreen->cpp,
				  ctx->Color.ColorMask[RCOMP],
				  ctx->Color.ColorMask[GCOMP],
				  ctx->Color.ColorMask[BCOMP],
				  ctx->Color.ColorMask[ACOMP] );

   if ( rmesa->s_mask.rb3d_planemask != mask ) {
      RADEON_STATECHANGE(rmesa,  RADEON_UPLOAD_MASKS);
      rmesa->s_mask.rb3d_planemask = mask;
   }
}


/* =============================================================
 * Rendering attributes
 *
 * We really don't want to recalculate all this every time we bind a
 * texture.  These things shouldn't change all that often, so it makes
 * sense to break them out of the core texture state update routines.
 */

static void radeonLightModelfv( GLcontext *ctx, GLenum pname,
				  const GLfloat *param )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   if ( pname == GL_LIGHT_MODEL_COLOR_CONTROL ) {
      CARD32 p = rmesa->s_context.pp_cntl;

      if ( ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR ) {
	 p |=  RADEON_SPECULAR_ENABLE;
      } else {
	 p &= ~RADEON_SPECULAR_ENABLE;
      }

      if ( rmesa->s_context.pp_cntl != p ) {
	 RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
	 rmesa->s_context.pp_cntl = p;
      }
   }
}

static void radeonShadeModel( GLcontext *ctx, GLenum mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   CARD32 s = rmesa->s_setup.se_cntl;

   s &= ~(RADEON_DIFFUSE_SHADE_MASK |
	  RADEON_ALPHA_SHADE_MASK |
	  RADEON_SPECULAR_SHADE_MASK |
	  RADEON_FOG_SHADE_MASK);

   switch ( mode ) {
   case GL_FLAT:
      s |= (RADEON_DIFFUSE_SHADE_FLAT |
	    RADEON_ALPHA_SHADE_FLAT |
	    RADEON_SPECULAR_SHADE_FLAT |
	    RADEON_FOG_SHADE_FLAT);
      break;
   case GL_SMOOTH:
      s |= (RADEON_DIFFUSE_SHADE_GOURAUD |
	    RADEON_ALPHA_SHADE_GOURAUD |
	    RADEON_SPECULAR_SHADE_GOURAUD |
	    RADEON_FOG_SHADE_GOURAUD);
      break;
   default:
      return;
   }

   if ( rmesa->s_setup.se_cntl != s ) {
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_SETUP);
      rmesa->s_setup.se_cntl = s;
   }
}


/* =============================================================
 * Window position and viewport transformation
 */


void radeonUpdateWindow( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = rmesa->driDrawable;
   GLfloat xoffset = (GLfloat)dPriv->x;
   GLfloat yoffset = (GLfloat)dPriv->y + dPriv->h;
   const GLfloat *v = ctx->Viewport._WindowMap.m;

   GLfloat sx = v[MAT_SX];
   GLfloat tx = v[MAT_TX] + xoffset;
   GLfloat sy = - v[MAT_SY];
   GLfloat ty = (- v[MAT_TY]) + yoffset;
   GLfloat sz = v[MAT_SZ] * rmesa->depth_scale;
   GLfloat tz = v[MAT_TZ] * rmesa->depth_scale;


/*     fprintf(stderr, "radeonUpdateWindow %d,%d %dx%d\n", */
/*  	   dPriv->x, dPriv->y, dPriv->w, dPriv->h); */

   RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_VIEWPORT);
   rmesa->s_viewport.se_vport_xscale  = *(GLuint *)&sx;
   rmesa->s_viewport.se_vport_xoffset = *(GLuint *)&tx;
   rmesa->s_viewport.se_vport_yscale  = *(GLuint *)&sy;
   rmesa->s_viewport.se_vport_yoffset = *(GLuint *)&ty;
   rmesa->s_viewport.se_vport_zscale  = *(GLuint *)&sz;
   rmesa->s_viewport.se_vport_zoffset = *(GLuint *)&tz;
}



static void radeonViewport( GLcontext *ctx, GLint x, GLint y, 
			    GLsizei width, GLsizei height )
{
   /* Don't pipeline viewport changes, conflict with window offset 
    * setting below.  Could apply deltas to rescue pipelined viewport
    * values, or keep the originals hanging around.
    */
   RADEON_FIREVERTICES( RADEON_CONTEXT(ctx) );	
   radeonUpdateWindow( ctx );
}

static void radeonDepthRange( GLcontext *ctx, GLclampd nearval,
			      GLclampd farval )
{
   radeonUpdateWindow( ctx );
}

void radeonUpdateViewportOffset( GLcontext *ctx ) 
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   __DRIdrawablePrivate *dPriv = rmesa->driDrawable;
   GLfloat xoffset = (GLfloat)dPriv->x;
   GLfloat yoffset = (GLfloat)dPriv->y + dPriv->h;
   const GLfloat *v = ctx->Viewport._WindowMap.m;

   GLfloat tx = v[MAT_TX] + xoffset;
   GLfloat ty = (- v[MAT_TY]) + yoffset;

   if (rmesa->s_viewport.se_vport_xoffset != tx ||
       rmesa->s_viewport.se_vport_yoffset != ty) 
   {
      rmesa->s_viewport.se_vport_xoffset = *(GLuint *)&tx;
      rmesa->s_viewport.se_vport_yoffset = *(GLuint *)&ty;

      if (rmesa->statenr) {
	 int i;
	 rmesa->state[0].dirty |= RADEON_UPLOAD_VIEWPORT;
	 /* Note: assume vport x/yoffset are constant over the buffer:
	  */
	 for (i = 0 ; i < rmesa->statenr ; i++) {
	    rmesa->state[i].viewport.se_vport_xoffset = *(GLuint *)&tx;
	    rmesa->state[i].viewport.se_vport_yoffset = *(GLuint *)&ty;
	 }
      } else {
	 rmesa->dirty |= RADEON_UPLOAD_VIEWPORT;
      }

      /* update polygon stipple x/y screen offset */
      {
         GLuint stx, sty;
         GLuint m = rmesa->s_misc.re_misc;

         m &= ~(RADEON_STIPPLE_X_OFFSET_MASK |
                RADEON_STIPPLE_Y_OFFSET_MASK);

         /* add magic offsets, then invert */
         stx = 31 - ((rmesa->driDrawable->x - 1) & RADEON_STIPPLE_COORD_MASK);
         sty = 31 - ((rmesa->driDrawable->y + rmesa->driDrawable->h - 1)
                     & RADEON_STIPPLE_COORD_MASK);

         m |= ((stx << RADEON_STIPPLE_X_OFFSET_SHIFT) |
               (sty << RADEON_STIPPLE_Y_OFFSET_SHIFT));

         if ( rmesa->s_misc.re_misc != m ) {
            rmesa->s_misc.re_misc = m;
            RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_MISC);
         }
      }
   }

   radeonUpdateScissor( ctx );
}




/* =============================================================
 * Miscellaneous
 */

static void radeonClearColor( GLcontext *ctx, const GLchan c[4] )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   rmesa->ClearColor = radeonPackColor( rmesa->radeonScreen->cpp,
					c[0], c[1], c[2], c[3] );
}


static void radeonRenderMode( GLcontext *ctx, GLenum mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   FALLBACK( rmesa, RADEON_FALLBACK_RENDER_MODE, (mode != GL_RENDER) );
}


static void radeonLogicOpCode( GLcontext *ctx, GLenum opcode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

/*     fprintf(stderr, "%s opcode %s enabled %d\n", */
/*  	   __FUNCTION__, gl_lookup_enum_by_nr( opcode ),  */
/*  	   ctx->Color.ColorLogicOpEnabled ); */

   if ( ctx->Color.ColorLogicOpEnabled ) {
      /* FIXME: We can do color logic ops.
       */
      FALLBACK( rmesa, RADEON_FALLBACK_LOGICOP, (opcode != GL_COPY) );
   }
   else
      FALLBACK( rmesa, RADEON_FALLBACK_LOGICOP, GL_FALSE );
}


void radeonSetCliprects( radeonContextPtr rmesa, GLenum mode ) 
{
   __DRIdrawablePrivate *dPriv = rmesa->driDrawable;

   switch (mode) {
   case GL_FRONT_LEFT:
      rmesa->numClipRects = dPriv->numClipRects;
      rmesa->pClipRects = dPriv->pClipRects;
      break;
   case GL_BACK_LEFT:
      if (dPriv->numBackClipRects == 0) {
	 rmesa->numClipRects = dPriv->numClipRects;
	 rmesa->pClipRects = dPriv->pClipRects;
      } 
      else {
	 rmesa->numClipRects = dPriv->numBackClipRects;
	 rmesa->pClipRects = dPriv->pBackClipRects;
      }
      break;
   default:
      return;
   }

   rmesa->upload_cliprects = 1;
}


static GLboolean radeonSetDrawBuffer( GLcontext *ctx, GLenum mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   RADEON_FIREVERTICES(rmesa);	/* don't pipeline cliprect changes */

   switch ( mode ) {
   case GL_FRONT_LEFT:
      FALLBACK( rmesa, RADEON_FALLBACK_DRAW_BUFFER, GL_FALSE );
      rmesa->drawOffset = rmesa->radeonScreen->frontOffset;
      rmesa->drawPitch  = rmesa->radeonScreen->frontPitch;
      radeonSetCliprects( rmesa, GL_FRONT_LEFT );
      break;
   case GL_BACK_LEFT:
      FALLBACK( rmesa, RADEON_FALLBACK_DRAW_BUFFER, GL_FALSE );
      rmesa->drawOffset = rmesa->radeonScreen->backOffset;
      rmesa->drawPitch  = rmesa->radeonScreen->backPitch;
      radeonSetCliprects( rmesa, GL_BACK_LEFT );
      break;
   default:
      FALLBACK( rmesa, RADEON_FALLBACK_DRAW_BUFFER, GL_TRUE );
      return GL_FALSE;
   }

   RADEON_STATECHANGE( rmesa, RADEON_UPLOAD_CONTEXT );
   rmesa->DrawBuffer = mode;
   rmesa->s_context.rb3d_coloroffset = (rmesa->drawOffset & 
					RADEON_COLOROFFSET_MASK);
   rmesa->s_context.rb3d_colorpitch = rmesa->drawPitch;

   return GL_TRUE;
}


static void radeonSetReadBuffer( GLcontext *ctx,
				   GLframebuffer *colorBuffer,
				   GLenum mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLboolean found = GL_TRUE;

   switch ( mode ) {
   case GL_FRONT_LEFT:
      rmesa->readOffset = rmesa->radeonScreen->frontOffset;
      rmesa->readPitch  = rmesa->radeonScreen->frontPitch;
      break;
   case GL_BACK_LEFT:
      rmesa->readOffset = rmesa->radeonScreen->backOffset;
      rmesa->readPitch  = rmesa->radeonScreen->backPitch;
      break;
   default:
      found = GL_FALSE;
      break;
   }

   FALLBACK( rmesa, RADEON_FALLBACK_READ_BUFFER, !found );
}


/* =============================================================
 * Polygon stipple
 */

static void radeonPolygonStipple( GLcontext *ctx, const GLubyte *mask )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint i, stipple[32];

   /* must flip pattern upside down */
   for (i = 0; i < 32; i++) {
      stipple[31 - i] = ((GLuint *) mask)[i];
   }

   RADEON_FIREVERTICES( rmesa ); 
   LOCK_HARDWARE( rmesa );

   /* FIXME: Use window x,y offsets into stipple RAM.
    */
   drmRadeonPolygonStipple( rmesa->driFd, stipple );
   UNLOCK_HARDWARE( rmesa );
}


/* =============================================================
 * State enable/disable
 */

static void radeonEnable( GLcontext *ctx, GLenum cap, GLboolean state )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   switch ( cap ) {
      
      /* Fix me:
       */
   case GL_STENCIL_TEST:
      FALLBACK( rmesa, RADEON_FALLBACK_STENCIL, state );
      break;
      

   case GL_ALPHA_TEST:
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
      if (state) {
	 rmesa->s_context.pp_cntl |= RADEON_ALPHA_TEST_ENABLE;
      } else {
	 rmesa->s_context.pp_cntl &= ~RADEON_ALPHA_TEST_ENABLE;
      }
      break;

   case GL_BLEND:
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
      if (state) {
	 rmesa->s_context.rb3d_cntl |=  RADEON_ALPHA_BLEND_ENABLE;
      } else {
	 rmesa->s_context.rb3d_cntl &= ~RADEON_ALPHA_BLEND_ENABLE;
      }

      /* For some reason enable(GL_BLEND) affects ColorLogicOpEnabled.
       */
      FALLBACK( rmesa, RADEON_FALLBACK_LOGICOP,
		(ctx->Color.ColorLogicOpEnabled && 
		 ctx->Color.LogicOp != GL_COPY));
      break;

   case GL_CULL_FACE:
      radeonCullFace( ctx, 0 );
      break;

   case GL_DEPTH_TEST: 
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
      if ( state ) {
	 rmesa->s_context.rb3d_cntl |=  RADEON_Z_ENABLE;
      } else {
	 rmesa->s_context.rb3d_cntl &= ~RADEON_Z_ENABLE;
      }
      break;

   case GL_DITHER:
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
      if ( state ) {
	 rmesa->s_context.rb3d_cntl |=  RADEON_DITHER_ENABLE;
      } else {
	 rmesa->s_context.rb3d_cntl &= ~RADEON_DITHER_ENABLE;
      }
      break;

   case GL_FOG:
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
      if ( state ) {
	 rmesa->s_context.pp_cntl |=  RADEON_FOG_ENABLE;
      } else {
	 rmesa->s_context.pp_cntl &= ~RADEON_FOG_ENABLE;
      }
      break;

   case GL_LINE_STIPPLE:
      /* TODO
       */
      break;

   case GL_INDEX_LOGIC_OP:
      /* Need another bit if this is a fallback as well.
       */
      break;

   case GL_COLOR_LOGIC_OP:
      FALLBACK( rmesa, RADEON_FALLBACK_LOGICOP,
		(state && ctx->Color.LogicOp != GL_COPY));
      break;

   case GL_SCISSOR_TEST:
      RADEON_FIREVERTICES( rmesa );
      rmesa->scissor = state;
      rmesa->upload_cliprects = 1;
      break;

   case GL_TEXTURE_1D:
   case GL_TEXTURE_2D:
   case GL_TEXTURE_3D:
      break;

   case GL_POLYGON_STIPPLE:
      RADEON_STATECHANGE(rmesa, RADEON_UPLOAD_CONTEXT);
      if ( state ) {
	 rmesa->s_context.pp_cntl |=  RADEON_STIPPLE_ENABLE;
      } else {
	 rmesa->s_context.pp_cntl &= ~RADEON_STIPPLE_ENABLE;
      }
      break;

   default:
      return;
   }
}


/* =============================================================
 * State initialization, management
 */

void radeonPrintDirty( const char *msg, GLuint state )
{
   fprintf( stderr,
	    "%s: (0x%x) %s%s%s%s%s%s%s%s%s%s%s\n",
	    msg,
	    state,
	    (state & RADEON_UPLOAD_CONTEXT)     ? "context, " : "",
	    (state & RADEON_UPLOAD_LINE)        ? "line, " : "",
	    (state & RADEON_UPLOAD_BUMPMAP)     ? "bumpmap, " : "",
	    (state & RADEON_UPLOAD_MASKS)       ? "masks, " : "",
	    (state & RADEON_UPLOAD_VIEWPORT)    ? "viewport, " : "",
	    (state & RADEON_UPLOAD_SETUP)       ? "setup, " : "",
	    (state & RADEON_UPLOAD_TCL)         ? "tcl, " : "",
	    (state & RADEON_UPLOAD_MISC)        ? "misc, " : "",
	    (state & RADEON_UPLOAD_TEX0)        ? "tex0, " : "",
	    (state & RADEON_UPLOAD_TEX1)        ? "tex1, " : "",
	    (state & RADEON_UPLOAD_TEX2)        ? "tex2, " : "");
}




static GLuint hw_prim[GL_POLYGON+1] = {
   RADEON_CP_VC_CNTL_PRIM_TYPE_POINT,
   RADEON_CP_VC_CNTL_PRIM_TYPE_LINE,
   RADEON_CP_VC_CNTL_PRIM_TYPE_LINE,
   RADEON_CP_VC_CNTL_PRIM_TYPE_LINE,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST
};

void radeonRasterPrimitive( GLcontext *ctx, GLuint hwprim )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   if (rmesa->hw_primitive != hwprim || 1) {
      RADEON_STATECHANGE( rmesa, 0 );
      rmesa->hw_primitive = hwprim;
   }
}

void radeonRenderPrimitive( GLcontext *ctx, GLenum prim )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint hw = hw_prim[prim];
   rmesa->render_primitive = prim;
   if (prim >= GL_TRIANGLES && (ctx->_TriangleCaps & DD_TRI_UNFILLED))
      return;   
#if defined(RADEON_USE_INDEXED_VERTS)
   if (rmesa->RenderIndex == 0)
      hw |= RADEON_PRIM_WALK_IND;
#endif
   radeonRasterPrimitive( ctx, hw );
}


static void radeonInvalidateState( GLcontext *ctx, GLuint new_state )
{
   _swrast_InvalidateState( ctx, new_state );
   _swsetup_InvalidateState( ctx, new_state );
   _ac_InvalidateState( ctx, new_state );
   _tnl_InvalidateState( ctx, new_state );
   RADEON_CONTEXT(ctx)->NewGLState |= new_state;
}

static void radeonRenderStart( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint new_gl_state = rmesa->NewGLState;

   if (new_gl_state) {
      if (new_gl_state & _NEW_TEXTURE) {
	 radeonUpdateTextureState( ctx );
	 if (rmesa->Fallback) {
	    _swsetup_RenderStart( ctx );
	    return;
	 }
      }

      if (new_gl_state & _RADEON_NEW_VERTEX_STATE)
	 ctx->Driver.BuildProjectedVertices = radeonValidateBuildProjVerts;
      
      if (new_gl_state & _RADEON_NEW_RENDER_STATE)
	 radeonChooseRenderState( ctx );

      rmesa->NewGLState = 0;
   }
}

static void radeonRenderFinish( GLcontext *ctx )
{
   _swrast_flush( ctx );
}

/* Perform actions on transition to/from rasterization fallback modes.
 */
void radeonFallback( GLcontext *ctx, GLuint bit, GLboolean mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint oldfallback = rmesa->Fallback;

/*     fprintf(stderr, "radeonFallback %x %s oldmask %x\n", */
/*  	   bit, mode ? "on" : "off", oldfallback); */

   if (mode) {
      rmesa->Fallback |= bit;
      if (oldfallback == 0) {
	 RADEON_FIREVERTICES( rmesa );
	 ctx->Driver.PointsFunc = _swsetup_Points;
	 ctx->Driver.LineFunc = _swsetup_Line;
	 ctx->Driver.TriangleFunc = _swsetup_Triangle;
	 ctx->Driver.QuadFunc = _swsetup_Quad;
	 ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
	 ctx->Driver.BuildProjectedVertices = _swsetup_BuildProjectedVertices;
	 ctx->Driver.RenderStart = _swsetup_RenderStart;
	 ctx->Driver.RenderFinish = _swsetup_RenderFinish;
	 ctx->Driver.RenderPrimitive = _swsetup_RenderPrimitive;
	 ctx->Driver.RenderInterp = _swsetup_RenderInterp;
	 ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
	 ctx->Driver.RenderClippedPolygon = _swsetup_RenderClippedPolygon;
	 ctx->Driver.RenderClippedLine = _swsetup_RenderClippedLine;
	 rmesa->RenderIndex = ~0;
      }
   }
   else {
      rmesa->Fallback &= ~bit;
      if (oldfallback == bit) {
	 _swrast_flush( ctx );
	 ctx->Driver.RenderStart = radeonRenderStart;
	 ctx->Driver.RenderPrimitive = radeonRenderPrimitive;
	 ctx->Driver.RenderFinish = radeonRenderFinish;
	 ctx->Driver.BuildProjectedVertices = radeonValidateBuildProjVerts; 
	 radeonChooseRenderState( ctx );
      }
   }
}




/* Initialize the context's hardware state.
 */
void radeonInitState( radeonContextPtr rmesa )
{
   GLuint color_fmt, depth_fmt;

   switch ( rmesa->radeonScreen->cpp ) {
   case 2:
      color_fmt = RADEON_COLOR_FORMAT_RGB565;
      break;
   case 4:
      color_fmt = RADEON_COLOR_FORMAT_ARGB8888;
      break;
   default:
      fprintf( stderr, "Error: Unsupported pixel depth... exiting\n" );
      exit( -1 );
   }

   rmesa->ClearColor = 0x00000000;

   switch ( rmesa->glCtx->Visual.depthBits ) {
   case 16:
      rmesa->ClearDepth = 0x0000ffff;
      depth_fmt = RADEON_DEPTH_FORMAT_16BIT_INT_Z;
      rmesa->depth_scale = 1.0 / (GLfloat)0xffff;
      break;
   case 24:
      rmesa->ClearDepth = 0x00ffffff;
      depth_fmt = RADEON_DEPTH_FORMAT_24BIT_INT_Z;
      rmesa->depth_scale = 1.0 / (GLfloat)0xffffff;
      break;
   default:
      fprintf( stderr, "Error: Unsupported depth %d... exiting\n",
	       rmesa->glCtx->Visual.depthBits );
      exit( -1 );
   }

   rmesa->RenderIndex = ~0;
   rmesa->Fallback = 0;
   rmesa->render_primitive = GL_TRIANGLES;
   rmesa->hw_primitive = RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST;

   if ( rmesa->glCtx->Visual.doubleBufferMode ) {
      rmesa->DrawBuffer = GL_BACK_LEFT;
      rmesa->drawOffset = rmesa->readOffset = rmesa->radeonScreen->backOffset;
      rmesa->drawPitch  = rmesa->readPitch  = rmesa->radeonScreen->backPitch;
   } else {
      rmesa->DrawBuffer = GL_FRONT_LEFT;
      rmesa->drawOffset = rmesa->readOffset = rmesa->radeonScreen->frontOffset;
      rmesa->drawPitch  = rmesa->readPitch  = rmesa->radeonScreen->frontPitch;
   }

   /* Harware state:
    */
   rmesa->s_context.pp_misc = (RADEON_ALPHA_TEST_PASS |
			       RADEON_CHROMA_FUNC_FAIL |
			       RADEON_CHROMA_KEY_NEAREST |
			       RADEON_SHADOW_FUNC_EQUAL |
			       RADEON_SHADOW_PASS_1 |
			       RADEON_RIGHT_HAND_CUBE_OGL);

   rmesa->s_context.pp_fog_color = ((0x00000000 & RADEON_FOG_COLOR_MASK) |
				    RADEON_FOG_VERTEX |
				    RADEON_FOG_USE_DEPTH);

   rmesa->s_context.re_solid_color = 0x00000000;

   rmesa->s_context.rb3d_blendcntl = (RADEON_SRC_BLEND_GL_ONE |
				      RADEON_DST_BLEND_GL_ZERO );

   rmesa->s_context.rb3d_depthoffset = rmesa->radeonScreen->depthOffset;

   rmesa->s_context.rb3d_depthpitch = ((rmesa->radeonScreen->depthPitch &
					RADEON_DEPTHPITCH_MASK) |
				       RADEON_DEPTH_ENDIAN_NO_SWAP);

   rmesa->s_context.rb3d_zstencilcntl = (depth_fmt |
					 RADEON_Z_TEST_LESS |
					 RADEON_STENCIL_TEST_ALWAYS |
					 RADEON_STENCIL_S_FAIL_KEEP |
					 RADEON_STENCIL_ZPASS_KEEP |
					 RADEON_STENCIL_ZFAIL_KEEP |
					 RADEON_Z_WRITE_ENABLE);

   rmesa->s_context.pp_cntl = (RADEON_SCISSOR_ENABLE |
			       RADEON_ANTI_ALIAS_NONE);

   rmesa->s_context.rb3d_cntl = (RADEON_PLANE_MASK_ENABLE |
				 color_fmt |
				 RADEON_ZBLOCK16);

   rmesa->s_context.rb3d_coloroffset = (rmesa->drawOffset &
					RADEON_COLOROFFSET_MASK);

   rmesa->s_context.re_width_height = ((0x7ff << RADEON_RE_WIDTH_SHIFT) |
				       (0x7ff << RADEON_RE_HEIGHT_SHIFT));

   rmesa->s_context.rb3d_colorpitch = ((rmesa->drawPitch &
					RADEON_COLORPITCH_MASK) |
				       RADEON_COLOR_ENDIAN_NO_SWAP);

   rmesa->s_setup.se_cntl = (RADEON_FFACE_CULL_CCW |
			     RADEON_BFACE_SOLID |
			     RADEON_FFACE_SOLID |
			     RADEON_FLAT_SHADE_VTX_LAST |
			     RADEON_DIFFUSE_SHADE_GOURAUD |
			     RADEON_ALPHA_SHADE_GOURAUD |
			     RADEON_SPECULAR_SHADE_GOURAUD |
			     RADEON_FOG_SHADE_GOURAUD |
			     RADEON_VPORT_XY_XFORM_ENABLE |
			     RADEON_VPORT_Z_XFORM_ENABLE |
			     RADEON_VTX_PIX_CENTER_OGL |
			     RADEON_ROUND_MODE_TRUNC |
			     RADEON_ROUND_PREC_8TH_PIX);

   rmesa->s_setup.se_coord_fmt = (
#if 1
      RADEON_VTX_XY_PRE_MULT_1_OVER_W0 |
      RADEON_VTX_Z_PRE_MULT_1_OVER_W0 |
#else
      RADEON_VTX_W0_IS_NOT_1_OVER_W0 |
#endif
      RADEON_TEX1_W_ROUTING_USE_Q1);

   rmesa->s_setup.se_cntl_status = (RADEON_VC_NO_SWAP |
				    RADEON_TCL_BYPASS);
   

   rmesa->s_line.re_line_pattern = ((0x0000 & RADEON_LINE_PATTERN_MASK) |
				    (0 << RADEON_LINE_REPEAT_COUNT_SHIFT) |
				    (0 << RADEON_LINE_PATTERN_START_SHIFT) |
				    RADEON_LINE_PATTERN_LITTLE_BIT_ORDER);

   rmesa->s_line.re_line_state = ((0 << RADEON_LINE_CURRENT_PTR_SHIFT) |
				  (0 << RADEON_LINE_CURRENT_COUNT_SHIFT));

   rmesa->s_line.se_line_width = 0x1;

   rmesa->s_bumpmap.pp_lum_matrix = 0x00000000;
   rmesa->s_bumpmap.pp_rot_matrix_0 = 0x00000000;
   rmesa->s_bumpmap.pp_rot_matrix_1 = 0x00000000;

   rmesa->s_mask.rb3d_stencilrefmask = ((0x00 << RADEON_STENCIL_REF_SHIFT) |
					(0xff << RADEON_STENCIL_MASK_SHIFT) |
					(0xff << RADEON_STENCIL_WRITEMASK_SHIFT));

   rmesa->s_mask.rb3d_ropcntl   = 0x00000000;
   rmesa->s_mask.rb3d_planemask = 0xffffffff;

   rmesa->s_viewport.se_vport_xscale  = 0x00000000;
   rmesa->s_viewport.se_vport_xoffset = 0x00000000;
   rmesa->s_viewport.se_vport_yscale  = 0x00000000;
   rmesa->s_viewport.se_vport_yoffset = 0x00000000;
   rmesa->s_viewport.se_vport_zscale  = 0x00000000;
   rmesa->s_viewport.se_vport_zoffset = 0x00000000;

#ifdef TCL_ENABLE
   /* FIXME: Obviously these need to be properly initialized */
   rmesa->s_tcl.se_tcl_material_emmissive.red	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_emmissive.green	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_emmissive.blue	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_emmissive.alpha	= 0x00000000;

   rmesa->s_tcl.se_tcl_material_ambient.red	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_ambient.green	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_ambient.blue	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_ambient.alpha	= 0x00000000;

   rmesa->s_tcl.se_tcl_material_diffuse.red	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_diffuse.green	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_diffuse.blue	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_diffuse.alpha	= 0x00000000;

   rmesa->s_tcl.se_tcl_material_specular.red	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_specular.green	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_specular.blue	= 0x00000000;
   rmesa->s_tcl.se_tcl_material_specular.alpha	= 0x00000000;

   rmesa->s_tcl.se_tcl_shininess		= 0x00000000;
   rmesa->s_tcl.se_tcl_output_vtx_fmt		= 0x00000000;
   rmesa->s_tcl.se_tcl_output_vtx_sel		= 0x00000000;
   rmesa->s_tcl.se_tcl_matrix_select_0		= 0x00000000;
   rmesa->s_tcl.se_tcl_matrix_select_1		= 0x00000000;
   rmesa->s_tcl.se_tcl_ucp_vert_blend_ctl	= 0x00000000;
   rmesa->s_tcl.se_tcl_texture_proc_ctl		= 0x00000000;
   rmesa->s_tcl.se_tcl_light_model_ctl		= 0x00000000;
   for ( i = 0 ; i < 4 ; i++ ) {
      rmesa->s_tcl.se_tcl_per_light_ctl[i]	= 0x00000000;
   }
#endif


   rmesa->s_misc.re_misc = ((0 << RADEON_STIPPLE_X_OFFSET_SHIFT) |
			    (0 << RADEON_STIPPLE_Y_OFFSET_SHIFT) |
			    RADEON_STIPPLE_BIG_BIT_ORDER);

   rmesa->dirty = RADEON_UPLOAD_CONTEXT_ALL;
}

/* Initialize the driver's state functions.
 */
void radeonInitStateFuncs( GLcontext *ctx )
{
   ctx->Driver.UpdateState		= radeonInvalidateState;

   ctx->Driver.SetDrawBuffer		= radeonSetDrawBuffer;
   ctx->Driver.SetReadBuffer		= radeonSetReadBuffer;

   ctx->Driver.AlphaFunc		= radeonAlphaFunc;
   ctx->Driver.BlendEquation		= radeonBlendEquation;
   ctx->Driver.BlendFunc		= radeonBlendFunc;
   ctx->Driver.BlendFuncSeparate	= radeonBlendFuncSeparate;
   ctx->Driver.ClearColor		= radeonClearColor;
   ctx->Driver.ClearDepth		= radeonClearDepth;
   ctx->Driver.ClearIndex		= NULL;
   ctx->Driver.ClearStencil		= NULL;
   ctx->Driver.ColorMask		= radeonColorMask;
   ctx->Driver.CullFace			= radeonCullFace;
   ctx->Driver.DepthFunc		= radeonDepthFunc;
   ctx->Driver.DepthMask		= radeonDepthMask;
   ctx->Driver.DepthRange		= radeonDepthRange;
   ctx->Driver.Enable			= radeonEnable;
   ctx->Driver.Fogfv			= radeonFogfv;
   ctx->Driver.FrontFace		= radeonFrontFace;
   ctx->Driver.Hint			= NULL;
   ctx->Driver.IndexMask		= NULL;
   ctx->Driver.LightModelfv		= radeonLightModelfv;
   ctx->Driver.Lightfv			= NULL;
   ctx->Driver.LineStipple              = radeonLineStipple;
   ctx->Driver.LineWidth                = radeonLineWidth;
   ctx->Driver.LogicOpcode		= radeonLogicOpCode;
   ctx->Driver.PolygonMode		= NULL;
   ctx->Driver.PolygonStipple		= radeonPolygonStipple;
   ctx->Driver.RenderMode		= radeonRenderMode;
   ctx->Driver.Scissor			= radeonScissor;
   ctx->Driver.ShadeModel		= radeonShadeModel;
   ctx->Driver.StencilFunc		= NULL;
   ctx->Driver.StencilMask		= NULL;
   ctx->Driver.StencilOp		= NULL;
   ctx->Driver.Viewport			= radeonViewport;

   /* Pixel path fallbacks
    */
   ctx->Driver.Accum                    = _swrast_Accum;
   ctx->Driver.Bitmap                   = _swrast_Bitmap;
   ctx->Driver.CopyPixels               = _swrast_CopyPixels;
   ctx->Driver.DrawPixels               = _swrast_DrawPixels;
   ctx->Driver.ReadPixels               = _swrast_ReadPixels;
   ctx->Driver.ResizeBuffersMESA        = _swrast_alloc_buffers;

   /* Driver functions for t_vb_render.c
    */
   ctx->Driver.RenderStart		= radeonRenderStart;
   ctx->Driver.RenderPrimitive	        = radeonRenderPrimitive;
   ctx->Driver.RenderFinish		= radeonRenderFinish;
   ctx->Driver.BuildProjectedVertices	= radeonValidateBuildProjVerts;
   ctx->Driver.MultipassFunc		= NULL;
   ctx->Driver.RenderInterp             = _swsetup_RenderInterp;
   ctx->Driver.RenderCopyPV             = _swsetup_RenderCopyPV;
   ctx->Driver.ResetLineStipple         = radeonResetLineStipple;
}
