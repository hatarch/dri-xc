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
#include "mmath.h"
#include "simple_list.h"
#include "enums.h"
#include "texstore.h"
#include "texformat.h"
#include "mem.h"


static void mach64SetTexWrap( mach64TextureObjectPtr t,
			      GLenum swrap, GLenum twrap )
{
   switch ( swrap ) {
   case GL_CLAMP:
      t->ClampS = GL_TRUE;
      break;
   case GL_REPEAT:
      t->ClampS = GL_FALSE;
      break;
   }

   switch ( twrap ) {
   case GL_CLAMP:
      t->ClampT = GL_TRUE;
      break;
   case GL_REPEAT:
      t->ClampT = GL_FALSE;
      break;
   }
}

static void mach64SetTexFilter( mach64TextureObjectPtr t,
				GLenum minf, GLenum magf )
{
   switch ( minf ) {
   case GL_NEAREST:
   case GL_NEAREST_MIPMAP_NEAREST:
   case GL_NEAREST_MIPMAP_LINEAR:
      t->BilinearMin = GL_FALSE;
      break;
   case GL_LINEAR:
   case GL_LINEAR_MIPMAP_NEAREST:
   case GL_LINEAR_MIPMAP_LINEAR:
      t->BilinearMin = GL_TRUE;
      break;
   }

   switch ( magf ) {
   case GL_NEAREST:
      t->BilinearMag = GL_FALSE;
      break;
   case GL_LINEAR:
      t->BilinearMag = GL_TRUE;
      break;
   }
}

static void mach64SetTexBorderColor( mach64TextureObjectPtr t, GLubyte c[4] )
{
#if 0
   GLuint border = mach64PackColor( 4, c[0], c[1], c[2], c[3] );
#endif
}


static mach64TextureObjectPtr
mach64CreateTexObj( mach64ContextPtr mmesa, struct gl_texture_object *tObj )
{
   mach64TextureObjectPtr t;
   struct gl_texture_image *image;
   GLint size;
   GLint i;

   image = tObj->Image[0];
   if ( !image )
      return NULL;

   t = (mach64TextureObjectPtr)CALLOC( sizeof(*t) );
   if ( !t )
      return NULL;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API )
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, tObj );

   switch ( image->Format ) {
   case GL_RGBA:
   case GL_ALPHA:
   case GL_LUMINANCE_ALPHA:
   case GL_INTENSITY:
      if ( mmesa->mach64Screen->cpp == 4 ) {
	 t->texelBytes = 4;
	 t->textureFormat = MACH64_DATATYPE_ARGB8888;
      } else {
	 t->texelBytes = 2;
	 t->textureFormat = MACH64_DATATYPE_ARGB4444;
      }
      break;

   case GL_RGB:
      if ( mmesa->mach64Screen->cpp == 4 ) {
	 t->texelBytes = 4;
	 t->textureFormat = MACH64_DATATYPE_ARGB8888;
      } else {
	 t->texelBytes = 2;
	 t->textureFormat = MACH64_DATATYPE_RGB565;
      }
      break;

   case GL_LUMINANCE:
      if ( mmesa->mach64Screen->cpp == 4 ) {
	 t->texelBytes = 4;
	 t->textureFormat = MACH64_DATATYPE_ARGB8888;
      } else {
	 t->texelBytes = 2;
	 /* Use this to get true greys */
	 t->textureFormat = MACH64_DATATYPE_ARGB1555;
      }
      break;

   case GL_COLOR_INDEX:
      t->texelBytes = 1;
      t->textureFormat = MACH64_DATATYPE_CI8;
      break;

   default:
      fprintf( stderr, "%s: bad image->Format\n", __FUNCTION__ );
      FREE( t );
      return NULL;
   }

   t->tObj = tObj;

   t->memBlock = NULL;
   t->offset = 0;

   size = image->Width * image->Height * t->texelBytes;
   size = (size + 31) & ~31;
   t->size = size;

   t->dirty = 1;
   t->age = 0;

   t->bound = 0;
   t->heap = 0;

   /* Calculate dimensions in log domain
    */
   for ( i = 1, t->widthLog2 = 0 ; i < image->Width ; i *= 2 ) {
      t->widthLog2++;
   }
   for ( i = 1, t->heightLog2 = 0 ; i < image->Height ; i *= 2 ) {
      t->heightLog2++;
   }
   if ( t->widthLog2 >= t->heightLog2 ) {
      t->maxLog2 = t->widthLog2;
   } else {
      t->maxLog2 = t->heightLog2;
   }

   if ( ( image->Format == GL_RGBA ) ||
	( image->Format == GL_ALPHA ) ||
	( image->Format == GL_LUMINANCE_ALPHA ) ) {
      t->hasAlpha = 1;
   } else {
      t->hasAlpha = 0;
   }

#if 0
   t->size = totalSize;
   t->internFormat = image->IntFormat;
#endif

   mach64SetTexWrap( t, tObj->WrapS, tObj->WrapT );
   mach64SetTexFilter( t, tObj->MinFilter, tObj->MagFilter );

   tObj->DriverData = t;

   make_empty_list( t );

   return t;
}


/* Convert a block of Mesa-formatted texture to an 8bpp hardware format */
static void mach64ConvertTexture8bpp( CARD32 *dst,
				      struct gl_texture_image *image,
				      int x, int y, int width, int height,
				      int pitch )
{
   CARD8 *src;
   int i, j;

   switch ( image->Format ) {
   case GL_RGB:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 3;
	 for ( j = width >> 2 ; j ; j-- ) {
	    *dst++= ((MACH64PACKCOLOR332( src[0], src[1], src[2] )) |
		     (MACH64PACKCOLOR332( src[3], src[4], src[5] ) << 8) |
		     (MACH64PACKCOLOR332( src[6], src[7], src[8] ) << 16) |
		     (MACH64PACKCOLOR332( src[9], src[10], src[11] ) << 24));
	    src += 12;
	 }
      }
      break;

   case GL_ALPHA:
   case GL_LUMINANCE:
   case GL_INTENSITY:
   case GL_COLOR_INDEX:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width >> 2 ; j ; j-- ) {
	    *dst++ = src[0] | (src[1] << 8) | (src[2] << 16) | (src[3] << 24);
	    src += 4;
	 }
      }
      break;

   default:
      fprintf( stderr, "%s: unsupported format 0x%x\n",
	       __FUNCTION__, image->Format );
      break;
   }
}

/* Convert a block of Mesa-formatted texture to a 16bpp hardware format */
static void mach64ConvertTexture16bpp( CARD32 *dst,
				       struct gl_texture_image *image,
				       int x, int y, int width, int height,
				       int pitch )
{
   CARD8 *src;
   int i, j;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s: %d,%d at %d,%d\n",
	       __FUNCTION__, width, height, x, y );
   }


   switch ( image->Format ) {
   case GL_RGB:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 3;
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((MACH64PACKCOLOR565( src[0], src[1], src[2] )) |
		      (MACH64PACKCOLOR565( src[3], src[4], src[5] ) << 16));
	    src += 6;
	 }
      }
      break;

   case GL_RGBA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 4;
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((MACH64PACKCOLOR4444( src[0], src[1], src[2], src[3] )) |
		      (MACH64PACKCOLOR4444( src[4], src[5], src[6], src[7] ) << 16));
	    src += 8;
	 }
      }
      break;

   case GL_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((MACH64PACKCOLOR4444( 0xff, 0xff, 0xff, src[0] )) |
		      (MACH64PACKCOLOR4444( 0xff, 0xff, 0xff, src[1] ) << 16));
	    src += 2;
	 }
      }
      break;

   case GL_LUMINANCE:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((MACH64PACKCOLOR1555( src[0], src[0], src[0], 0xff )) |
		      (MACH64PACKCOLOR1555( src[1], src[1], src[1], 0xff ) << 16));
	    src += 2;
	 }
      }
      break;

   case GL_LUMINANCE_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 2;
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((MACH64PACKCOLOR4444( src[0], src[0], src[0], src[1] )) |
		      (MACH64PACKCOLOR4444( src[2], src[2], src[2], src[3] ) << 16));
	    src += 4;
	 }
      }
      break;

   case GL_INTENSITY:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((MACH64PACKCOLOR4444( src[0], src[0], src[0], src[0] )) |
		      (MACH64PACKCOLOR4444( src[1], src[1], src[1], src[1] ) << 16));
	    src += 2;
	 }
      }
      break;

   default:
      fprintf( stderr, "%s: unsupported format 0x%x\n",
	       __FUNCTION__, image->Format );
      break;
   }
}

/* Convert a block of Mesa-formatted texture to a 32bpp hardware format */
static void mach64ConvertTexture32bpp( CARD32 *dst,
				       struct gl_texture_image *image,
				       int x, int y, int width, int height,
				       int pitch )
{
   CARD8 *src;
   int i, j;

   switch ( image->Format ) {
   case GL_RGB:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 3;
	 for ( j = width ; j ; j-- ) {
	    *dst++ = MACH64PACKCOLOR8888( src[0], src[1], src[2], 0xff );
	    src += 3;
	 }
      }
      break;

   case GL_RGBA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 4;
	 for ( j = width ; j ; j-- ) {
	    *dst++ = MACH64PACKCOLOR8888( src[0], src[1], src[2], src[3] );
	    src += 4;
	 }
      }
      break;

   case GL_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width ; j ; j-- ) {
	    *dst++ = MACH64PACKCOLOR8888( 0xff, 0xff, 0xff, src[0] );
	    src += 1;
	 }
      }
      break;

   case GL_LUMINANCE:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width ; j ; j-- ) {
	    *dst++ = MACH64PACKCOLOR8888( src[0], src[0], src[0], 0xff );
	    src += 1;
	 }
      }
      break;

   case GL_LUMINANCE_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 2;
	 for ( j = width ; j ; j-- ) {
	    *dst++ = MACH64PACKCOLOR8888( src[0], src[0], src[0], src[1] );
	    src += 2;
	 }
      }
      break;

   case GL_INTENSITY:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width ; j ; j-- ) {
	    *dst++ = MACH64PACKCOLOR8888( src[0], src[0], src[0], src[0] );
	    src += 1;
	 }
      }
      break;

   default:
      fprintf( stderr, "%s: unsupported format 0x%x\n",
	       __FUNCTION__, image->Format );
      break;
   }
}



/* ================================================================
 * Texture unit state
 */



/* Due to the way we must program texture state into the Rage Pro,
 * we must leave these calculations to the absolute last minute.
 */
void mach64EmitTexStateLocked( mach64ContextPtr mmesa,
			       mach64TextureObjectPtr t0,
			       mach64TextureObjectPtr t1 )
{
   ATISAREAPrivPtr sarea = mmesa->sarea;
   mach64_context_regs_t *regs = &(mmesa->setup);

   if ( t0 ) {
      mmesa->setup.tex_offset = t0->offset;
   }

   if ( t1 ) {
      mmesa->setup.secondary_tex_off = t1->offset;
   }

   memcpy( &sarea->ContextState.tex_size_pitch, &regs->tex_size_pitch,
	   MACH64_NR_TEXTURE_REGS * sizeof(GLuint) );
}


/* ================================================================
 * Device Driver API texture functions
 */

static void mach64DDTexEnv( GLcontext *ctx, GLenum target,
			    GLenum pname, const GLfloat *param )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
#if 0
   struct gl_texture_unit *texUnit;
   GLubyte c[4];
#endif

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %s )\n",
	       __FUNCTION__, gl_lookup_enum_by_nr( pname ) );
   }

   switch ( pname ) {
   case GL_TEXTURE_ENV_MODE:
      FLUSH_BATCH( mmesa );
      mmesa->new_state |= MACH64_NEW_TEXTURE | MACH64_NEW_ALPHA;
      break;

#if 0
   case GL_TEXTURE_ENV_COLOR:
      texUnit = &ctx->Texture.Unit[ctx->Texture.CurrentUnit];
      FLOAT_RGBA_TO_UBYTE_RGBA( c, texUnit->EnvColor );
      mmesa->env_color = mach64PackColor( 32, c[0], c[1], c[2], c[3] );
      if ( mmesa->setup.constant_color_c != mmesa->env_color ) {
	 FLUSH_BATCH( mmesa );
	 mmesa->setup.constant_color_c = mmesa->env_color;

	 mmesa->new_state |= MACH64_NEW_TEXTURE;

	 /* More complex multitexture/multipass fallbacks for GL_BLEND
	  * can be done later, but this allows a single pass GL_BLEND
	  * in some cases (ie. Performer town demo).
	  */
	 mmesa->blend_flags &= ~MACH64_BLEND_ENV_COLOR;
	 if ( mmesa->env_color != 0x00000000 &&
	      mmesa->env_color != 0xff000000 ) {
	    mmesa->blend_flags |= MACH64_BLEND_ENV_COLOR;
	 }
      }
      break;
#endif

   default:
      return;
   }
}

static void mach64DDTexImage( GLcontext *ctx, GLenum target,
			      struct gl_texture_object *tObj, GLint level,
			      GLint internalFormat,
			      const struct gl_texture_image *image )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   mach64TextureObjectPtr t;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API )
      fprintf( stderr, "%s( %p, level %d )\n", __FUNCTION__, tObj, level );

   if ( ( target != GL_TEXTURE_2D ) && ( target != GL_TEXTURE_1D ) ) return;
   if ( level >= MACH64_TEX_MAXLEVELS ) return;

   t = (mach64TextureObjectPtr)tObj->DriverData;
   if ( t ) {
      if ( t->bound ) FLUSH_BATCH( mmesa );

      /* Destroy the old texture, and upload a new one.  The actual
       * uploading of the texture image occurs in the UploadSubImage
       * function.
       */
      mach64DestroyTexObj( mmesa, t );
      mmesa->new_state |= MACH64_NEW_TEXTURE;
   }
}

static void mach64DDTexSubImage( GLcontext *ctx, GLenum target,
				 struct gl_texture_object *tObj, GLint level,
				 GLint xoffset, GLint yoffset,
				 GLsizei width, GLsizei height,
				 GLint internalFormat,
				 const struct gl_texture_image *image )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   mach64TextureObjectPtr t;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, level %d ) size: %d,%d of %d,%d\n",
	       __FUNCTION__, tObj, level, width, height,
	       image->Width, image->Height );
   }

   if ( level >= MACH64_TEX_MAXLEVELS ) {
      return;
   }
   if ( ( target != GL_TEXTURE_2D ) &&
	( target != GL_TEXTURE_1D ) ) {
      return;
   }

   t = (mach64TextureObjectPtr)tObj->DriverData;
   if ( t ) {
      if ( t->bound ) FLUSH_BATCH( mmesa );

      LOCK_HARDWARE( mmesa );
      mach64UploadSubImage( mmesa, t, level,
			    xoffset, yoffset, width, height );
      UNLOCK_HARDWARE( mmesa );

      mmesa->setup.tex_cntl |= MACH64_TEX_CACHE_FLUSH;

      mmesa->new_state |= MACH64_NEW_TEXTURE;
   }
}

static void mach64DDTexParameter( GLcontext *ctx, GLenum target,
				  struct gl_texture_object *tObj,
				  GLenum pname, const GLfloat *params )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   mach64TextureObjectPtr t = (mach64TextureObjectPtr)tObj->DriverData;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %s )\n",
	       __FUNCTION__, gl_lookup_enum_by_nr( pname ) );
   }

   if ( !t || !t->bound ) {
      return;
   }
   if ( ( target != GL_TEXTURE_2D ) &&
	( target != GL_TEXTURE_1D ) ) {
      return;
   }

   switch ( pname ) {
   case GL_TEXTURE_MIN_FILTER:
   case GL_TEXTURE_MAG_FILTER:
      if ( t->bound ) FLUSH_BATCH( mmesa );
      mach64SetTexFilter( t, tObj->MinFilter, tObj->MagFilter );
      break;

   case GL_TEXTURE_WRAP_S:
   case GL_TEXTURE_WRAP_T:
      if ( t->bound ) FLUSH_BATCH( mmesa );
      mach64SetTexWrap( t, tObj->WrapS, tObj->WrapT );
      break;

   case GL_TEXTURE_BORDER_COLOR:
      if ( t->bound ) FLUSH_BATCH( mmesa );
      mach64SetTexBorderColor( t, tObj->BorderColor );
      break;

   default:
      return;
   }

   mmesa->new_state |= MACH64_NEW_TEXTURE;
}

static void mach64DDBindTexture( GLcontext *ctx, GLenum target,
				 struct gl_texture_object *tObj )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   GLint unit = ctx->Texture.CurrentUnit;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p ) unit=%d\n",
	       __FUNCTION__, tObj, unit );
   }

   FLUSH_BATCH( mmesa );

   if ( mmesa->CurrentTexObj[unit] ) {
      mmesa->CurrentTexObj[unit]->bound &= ~(unit+1);
      mmesa->CurrentTexObj[unit] = NULL;
   }

   mmesa->new_state |= MACH64_NEW_TEXTURE;
}

static void mach64DDDeleteTexture( GLcontext *ctx,
				   struct gl_texture_object *tObj )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   mach64TextureObjectPtr t = (mach64TextureObjectPtr)tObj->DriverData;

   if ( t ) {
      if ( t->bound ) {
	 FLUSH_BATCH( mmesa );

	 mmesa->CurrentTexObj[t->bound-1] = 0;
	 mmesa->new_state |= MACH64_NEW_TEXTURE;
      }

      mach64DestroyTexObj( mmesa, t );
      tObj->DriverData = NULL;

      mmesa->new_state |= MACH64_NEW_TEXTURE;
   }
}

static GLboolean mach64DDIsTextureResident( GLcontext *ctx,
					    struct gl_texture_object *tObj )
{
   mach64TextureObjectPtr t = (mach64TextureObjectPtr)tObj->DriverData;

   return ( t && t->memBlock );
}


void mach64DDInitTextureFuncs( GLcontext *ctx )
{
   ctx->Driver.TexEnv			= mach64DDTexEnv;
   ctx->Driver.ChooseTextureFormat	= mach64ChooseTextureFormat;
   ctx->Driver.TexImage1D		= mach64TexImage1D;
   ctx->Driver.TexSubImage1D		= mach64TexSubImage1D;
   ctx->Driver.TexImage2D		= mach64TexImage2D;
   ctx->Driver.TexSubImage2D		= mach64TexSubImage2D;
   ctx->Driver.TexImage3D               = _mesa_store_teximage3d;
   ctx->Driver.TexSubImage3D            = _mesa_store_texsubimage3d;
   ctx->Driver.CopyTexImage1D           = _swrast_copy_teximage1d;
   ctx->Driver.CopyTexImage2D           = _swrast_copy_teximage2d;
   ctx->Driver.CopyTexSubImage1D        = _swrast_copy_texsubimage1d;
   ctx->Driver.CopyTexSubImage2D        = _swrast_copy_texsubimage2d;
   ctx->Driver.CopyTexSubImage3D        = _swrast_copy_texsubimage3d;
   ctx->Driver.TestProxyTexImage        = _mesa_test_proxy_teximage;
   ctx->Driver.TexParameter		= mach64DDTexParameter;
   ctx->Driver.BindTexture		= mach64DDBindTexture;
   ctx->Driver.DeleteTexture		= mach64DDDeleteTexture;
   ctx->Driver.UpdateTexturePalette	= NULL;
   ctx->Driver.ActiveTexture		= NULL;
   ctx->Driver.IsTextureResident	= mach64DDIsTextureResident;
   ctx->Driver.PrioritizeTexture	= NULL;
}
