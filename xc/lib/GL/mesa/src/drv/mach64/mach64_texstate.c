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
#include "mach64_vb.h"
#include "mach64_tris.h"
#include "mach64_tex.h"

#include "context.h"
#include "macros.h"
#include "mem.h"
#include "texformat.h"


static void mach64UpdateTextureUnit( GLcontext *ctx, int unit )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   int source = mmesa->tmu_source[unit];
   const struct gl_texture_unit *texUnit = &ctx->Texture.Unit[source];
   const struct gl_texture_object *tObj = ctx->Texture.Unit[source]._Current;
   mach64TextureObjectPtr t = tObj->DriverData;
   GLuint enabled;
   GLuint d = mmesa->setup.dp_pix_width;
   GLuint s = mmesa->setup.scale_3d_cntl;

   assert(unit == 0 || unit == 1);  /* only two tex units */

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, %d ) really=0x%x\n",
	       __FUNCTION__, ctx, unit, texUnit->_ReallyEnabled );
   }

   /* Disable all texturing until it is known to be good */
   mmesa->setup.scale_3d_cntl	|=  MACH64_TEXTURE_DISABLE;
   mmesa->setup.tex_cntl	&= ~MACH64_TEXTURE_COMPOSITE;

   enabled = (texUnit->_ReallyEnabled >> (source * 4)) & TEXTURE0_ANY;
   if ( enabled != TEXTURE0_2D && enabled != TEXTURE0_1D ) {
      if ( enabled )
	 mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
      return;
   }

   /* Only update the hardware texture state if the texture is current,
    * complete and enabled.
    */
   if ( !tObj || !tObj->Complete ) {
      mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
      return;
   }

   if ( !tObj->DriverData ) {
      /* If this is the first time the texture has been used, then create
       * a new texture object for it.
       */
      mach64CreateTexObj( mmesa, tObj );

      if ( !tObj->DriverData ) {
	 /* Can't create a texture object... */
	 fprintf( stderr, "%s: texture object creation failed!\n",
		  __FUNCTION__ );
	 mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
	 return;
      }
   }

   /* We definately have a valid texture now */
   t = tObj->DriverData;

   /* Force the texture unit state to be loaded into the hardware */
   mmesa->dirty |= (MACH64_UPLOAD_SCALE_3D_CNTL |
		    MACH64_UPLOAD_TEXTURE);

   /* Force any texture images to be loaded into the hardware */
   if ( t->dirty )
      mmesa->dirty |= (MACH64_UPLOAD_TEX0IMAGE << unit);

   /* Bind to the given texture unit */
   mmesa->CurrentTexObj[unit] = t;
   t->bound = unit + 1;

   if ( t->memBlock )
      mach64UpdateTexLRU( mmesa, t );

   if ( unit == 0 ) {
      d &= ~MACH64_SCALE_PIX_WIDTH_MASK;
      d |= (t->textureFormat << 28);

      s &= ~(MACH64_TEXTURE_DISABLE |
	     MACH64_TEX_CACHE_SPLIT |
	     MACH64_TEX_BLEND_FCN_MASK |
	     MACH64_TEX_MAP_AEN);

      if ( mmesa->multitex ) {
	 s |= MACH64_TEX_BLEND_FCN_TRILINEAR | MACH64_TEX_CACHE_SPLIT;
      } else if ( t->BilinearMin ) {
	 s |= MACH64_TEX_BLEND_FCN_LINEAR;
      } else {
	 s |= MACH64_TEX_BLEND_FCN_NEAREST;
      }
      if ( t->BilinearMag ) {
	 s |=  MACH64_BILINEAR_TEX_EN;
      } else {
	 s &= ~MACH64_BILINEAR_TEX_EN;
      }

      if ( t->hasAlpha ) {
	 s |= MACH64_TEX_MAP_AEN;
      }

      mmesa->setup.tex_cntl &= ~(MACH64_TEXTURE_CLAMP_S |
				 MACH64_TEXTURE_CLAMP_T |
				 MACH64_SECONDARY_STW);

      if ( t->ClampS ) {
	 mmesa->setup.tex_cntl |= MACH64_TEXTURE_CLAMP_S;
      }
      if ( t->ClampT ) {
	 mmesa->setup.tex_cntl |= MACH64_TEXTURE_CLAMP_T;
      }

      mmesa->setup.tex_size_pitch |= ((t->widthLog2  << 0) |
				      (t->maxLog2    << 4) |
				      (t->heightLog2 << 8));
   } else {
      
      /* Enable texture mapping mode */
      s &= ~MACH64_TEXTURE_DISABLE;

      d &= ~MACH64_COMPOSITE_PIX_WIDTH_MASK;
      d |= (t->textureFormat << 4);

      mmesa->setup.tex_cntl &= ~(MACH64_COMP_ALPHA |
				 MACH64_SEC_TEX_CLAMP_S |
				 MACH64_SEC_TEX_CLAMP_T);
      mmesa->setup.tex_cntl |= (MACH64_TEXTURE_COMPOSITE |
				MACH64_SECONDARY_STW);

      if ( t->BilinearMin ) {
	 s |= MACH64_COMP_BLEND_BILINEAR;
      } else {
	 s &= ~MACH64_COMP_BLEND_BILINEAR;
      }
      if ( t->BilinearMag ) {
	 s |=  MACH64_COMP_FILTER_BILINEAR;
      } else {
	 s &= ~MACH64_COMP_FILTER_BILINEAR;
      }
      
      if ( t->hasAlpha ) {
	 mmesa->setup.tex_cntl |= MACH64_COMP_ALPHA;
      }
      if ( t->ClampS ) {
	 mmesa->setup.tex_cntl |= MACH64_SEC_TEX_CLAMP_S;
      }
      if ( t->ClampT ) {
	 mmesa->setup.tex_cntl |= MACH64_SEC_TEX_CLAMP_T;
      }

      mmesa->setup.tex_size_pitch |= ((t->widthLog2  << 16) |
				      (t->maxLog2    << 20) |
				      (t->heightLog2 << 24));
   }

   if ( mmesa->setup.scale_3d_cntl != s ) {
      mmesa->setup.scale_3d_cntl = s;
      mmesa->dirty |= MACH64_UPLOAD_SCALE_3D_CNTL;
   }

   if ( mmesa->setup.dp_pix_width != d ) {
      mmesa->setup.dp_pix_width = d;
      mmesa->dirty |= MACH64_UPLOAD_DP_PIX_WIDTH;
   }
}


static void mach64UpdateTextureEnv( GLcontext *ctx, int unit )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   GLint source = mmesa->tmu_source[unit];
   const struct gl_texture_unit *texUnit = &ctx->Texture.Unit[source];
   const struct gl_texture_object *tObj = texUnit->_Current;
   GLuint enabled;
   GLuint s = mmesa->setup.scale_3d_cntl;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, %d )\n",
	       __FUNCTION__, ctx, unit );
   }

   enabled = (ctx->Texture._ReallyEnabled >> (source * 4)) & TEXTURE0_ANY;
   if ( enabled != TEXTURE0_2D && enabled != TEXTURE0_1D )
      return;

   if ( unit == 0 ) {
      s &= ~MACH64_TEX_LIGHT_FCN_MASK;

      /* Set the texture environment state 
       * Need to verify these are working correctly, but the
       * texenv Mesa demo seems to work.
       */
      switch ( ctx->Texture.Unit[source].EnvMode ) {
      case GL_REPLACE:
	 switch ( tObj->Image[0]->Format ) {
	 case GL_ALPHA:
	    s |= MACH64_TEX_LIGHT_FCN_MODULATE;
	    break;
	 default:
	    s |= MACH64_TEX_LIGHT_FCN_REPLACE;
	    break;
	 }
	 break;
      case GL_MODULATE:
	 s |= MACH64_TEX_LIGHT_FCN_MODULATE;
	 break;
      case GL_DECAL:
	 switch ( tObj->Image[0]->Format ) {
	 case GL_RGBA: 
	    s |= MACH64_TEX_LIGHT_FCN_ALPHA_DECAL;
	    break;
	 case GL_RGB:
	    s |= MACH64_TEX_LIGHT_FCN_REPLACE;
	    break;
	 default: /* undefined */
	    s |= MACH64_TEX_LIGHT_FCN_MODULATE;
	    break;
	 }
	 break;
      case GL_BLEND:
	 switch ( tObj->Image[0]->Format ) {
	 case GL_ALPHA:
	    s |= MACH64_TEX_LIGHT_FCN_MODULATE;
	    break;
	 default:
	    /* Most blending modes not supported by RagePRO, use software */
	    mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
	    mmesa->setup.scale_3d_cntl |= MACH64_TEX_LIGHT_FCN_MODULATE;
	    break;
	 }
      default:
	 s |= MACH64_TEX_LIGHT_FCN_MODULATE;
	 break;
      }

      if ( mmesa->setup.scale_3d_cntl != s ) {
	 mmesa->setup.scale_3d_cntl = s;
	 mmesa->dirty |= MACH64_UPLOAD_SCALE_3D_CNTL;
      }

   } else {
      /* blend = 0, modulate = 1 - initialize to blend */
      mmesa->setup.tex_cntl &= ~MACH64_COMP_COMBINE_MODULATE;
      /* Set the texture composite function for multitexturing*/
      switch ( ctx->Texture.Unit[source].EnvMode ) {
      case GL_BLEND:
	 switch ( tObj->Image[0]->Format ) {
	 case GL_ALPHA:
	    mmesa->setup.tex_cntl |= MACH64_COMP_COMBINE_MODULATE;
	    break;
	 default:
	    mmesa->setup.tex_cntl |= MACH64_COMP_COMBINE_BLEND;
	    break;
	 }
	 break;
      case GL_MODULATE:
	 mmesa->setup.tex_cntl |= MACH64_COMP_COMBINE_MODULATE;
	 break;
      case GL_REPLACE:
	 switch ( tObj->Image[0]->Format ) {
	 case GL_ALPHA:
	    mmesa->setup.tex_cntl |= MACH64_COMP_COMBINE_MODULATE;
	    break;
	 default: /* not supported by RagePRO */
	    mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
	    mmesa->setup.tex_cntl |= MACH64_COMP_COMBINE_MODULATE;
	    break;
	 }
	 break;
      case GL_DECAL:
      default: /* not supported by RagePRO */
	 mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
	 mmesa->setup.tex_cntl |= MACH64_COMP_COMBINE_MODULATE;
	 break;
      }
   }
}

/* Update the hardware texture state */
void mach64UpdateTextureState( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p ) en=0x%x\n",
	       __FUNCTION__, ctx, ctx->Texture._ReallyEnabled );
   }

   /* Clear any texturing fallbacks */
   FALLBACK( mmesa, MACH64_FALLBACK_TEXTURE, GL_FALSE );

   /* Unbind any currently bound textures */
   if ( mmesa->CurrentTexObj[0] ) mmesa->CurrentTexObj[0]->bound = 0;
   if ( mmesa->CurrentTexObj[1] ) mmesa->CurrentTexObj[1]->bound = 0;
   mmesa->CurrentTexObj[0] = NULL;
   mmesa->CurrentTexObj[1] = NULL;

   mmesa->setup.tex_size_pitch = 0x00000000;

   mach64UpdateTextureUnit( ctx, 0 );
   mach64UpdateTextureEnv( ctx, 0 );

   if ( mmesa->multitex ) {
      mach64UpdateTextureUnit( ctx, 1 );
      mach64UpdateTextureEnv( ctx, 1 );
   }

   mmesa->dirty |= (MACH64_UPLOAD_SCALE_3D_CNTL |
		    MACH64_UPLOAD_TEXTURE);
}

