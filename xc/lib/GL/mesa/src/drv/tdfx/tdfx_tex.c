/* -*- mode: c; c-basic-offset: 3 -*-
 *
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
 */
/* $XFree86$ */

/*
 * Original rewrite:
 *	Gareth Hughes <gareth@valinux.com>, 29 Sep - 1 Oct 2000
 *
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *	Brian Paul <brianp@valinux.com>
 *
 */

#include "tdfx_context.h"
#include "tdfx_tex.h"
#include "tdfx_texman.h"

#include "enums.h"
#include "image.h"
#include "texutil.h"

#define ENABLE_COMPRESSED_TEXTURES	0

#define tdfxDDIsCompressedFormatMacro(internalFormat) \
    (((internalFormat) == GL_COMPRESSED_RGB_FXT1_3DFX) || \
     ((internalFormat) == GL_COMPRESSED_RGBA_FXT1_3DFX))
#define tdfxDDIsCompressedGlideFormatMacro(internalFormat) \
    ((internalFormat) == GR_TEXFMT_ARGB_CMP_FXT1)


static FxBool TexusFatalError = FXFALSE;
static FxBool TexusError = FXFALSE;

#define TX_DITHER_NONE                                  0x00000000



static int logbase2( int n )
{
   GLint i = 1;
   GLint log2 = 0;

   if ( n < 0 )
      return -1;

   while ( n > i ) {
      i *= 2;
      log2++;
   }
   if ( i != n ) {
      return -1;
   } else {
      return log2;
   }
}

/* Compute various texture image parameters.
 * Input:  w, h - source texture width and height
 * Output:  lodlevel - Glide lod level token for the larger texture dimension
 *          aspectratio - Glide aspect ratio token
 *          sscale - S scale factor used during triangle setup
 *          tscale - T scale factor used during triangle setup
 *          wscale - OpenGL -> Glide image width scale factor
 *          hscale - OpenGL -> Glide image height scale factor
 *
 * Sample results:
 *      w    h       lodlevel               aspectRatio
 *     128  128  GR_LOD_LOG2_128 (=7)  GR_ASPECT_LOG2_1x1 (=0)
 *      64   64  GR_LOD_LOG2_64 (=6)   GR_ASPECT_LOG2_1x1 (=0)
 *      64   32  GR_LOD_LOG2_64 (=6)   GR_ASPECT_LOG2_2x1 (=1)
 *      32   64  GR_LOD_LOG2_64 (=6)   GR_ASPECT_LOG2_1x2 (=-1)
 *      32   32  GR_LOD_LOG2_32 (=5)   GR_ASPECT_LOG2_1x1 (=0)
 */
static void tdfxTexGetInfo( const GLcontext *ctx, int w, int h,
			    GrLOD_t *lodlevel, GrAspectRatio_t *aspectratio,
			    float *sscale, float *tscale,
			    int *wscale, int *hscale )
{
   int logw, logh, ar, lod, ws, hs;
   float s, t;

   ASSERT( w >= 1 );
   ASSERT( h >= 1 );

   logw = logbase2( w );
   logh = logbase2( h );
   ar = logw - logh;  /* aspect ratio = difference in log dimensions */

   /* Hardware only allows a maximum aspect ratio of 8x1, so handle
    * |ar| > 3 by scaling the image and using an 8x1 aspect ratio.
    */
   if ( ar >= 0 ) {
      ASSERT( width >= height );
      lod = logw;
      s = 256.0;
      ws = 1;
      if ( ar <= GR_ASPECT_LOG2_8x1 ) {
	 t = 256 >> ar;
	 hs = 1;
      } else {
	 /* have to stretch image height */
	 t = 32.0;
	 hs = 1 << (ar - 3);
      }
   } else {
      ASSERT( width < height );
      lod = logh;
      t = 256.0;
      hs = 1;
      if ( ar >= GR_ASPECT_LOG2_1x8 ) {
	 s = 256 >> -ar;
	 ws = 1;
      } else {
	 /* have to stretch image width */
	 s = 32.0;
	 ws = 1 << (-ar - 3);
      }
   }

   if ( ar < GR_ASPECT_LOG2_1x8 ) {
      ar = GR_ASPECT_LOG2_1x8;
   } else if ( ar > GR_ASPECT_LOG2_8x1 ) {
      ar = GR_ASPECT_LOG2_8x1;
   }

   if ( lodlevel )
      *lodlevel = (GrLOD_t)lod;
   if ( aspectratio )
      *aspectratio = (GrAspectRatio_t)ar;
   if ( sscale )
      *sscale = s;
   if ( tscale )
      *tscale = t;
   if ( wscale )
      *wscale = ws;
   if ( hscale )
      *hscale = hs;
}


/* We need to call this when a texture object's minification filter
 * or texture image sizes change.
 */
static void tdfxRevalidateTexture( GLcontext *ctx,
				   struct gl_texture_object *tObj )
{
   tdfxTexObjPtr t = TDFX_TEXTURE_DATA(tObj);
   GLint minl, maxl;

   if ( !t )
      return;

   minl = maxl = tObj->BaseLevel;

   if ( tObj->Image[minl] ) {
      maxl = MIN2( tObj->MaxLevel, tObj->Image[minl]->MaxLog2 );

      /* Compute largeLodLog2, aspect ratio and texcoord scale factors.
       */
      tdfxTexGetInfo( ctx,
		      tObj->Image[minl]->Width, tObj->Image[minl]->Height,
		      &t->info.largeLodLog2, &t->info.aspectRatioLog2,
		      &t->sScale, &t->tScale, NULL, NULL );
   }

   if ( tObj->Image[maxl] &&
	tObj->MinFilter != GL_NEAREST  &&
	tObj->MinFilter != GL_LINEAR ) {
      /* Mipmapping: need to compute smallLodLog2 */
      tdfxTexGetInfo( ctx,
		      tObj->Image[maxl]->Width, tObj->Image[maxl]->Height,
		      &t->info.smallLodLog2,
		      NULL, NULL, NULL, NULL, NULL );
   } else {
      /* Not mipmapping: smallLodLog2 = largeLodLog2 */
      t->info.smallLodLog2 = t->info.largeLodLog2;
   }

   t->minLevel = minl;
   t->maxLevel = maxl;
   t->info.data = NULL;
}


static tdfxTexObjPtr tdfxAllocTexObj( tdfxContextPtr fxMesa )
{
   tdfxTexObjPtr t;
   int i;

   t = CALLOC( sizeof(tdfxTexObj) );
   if ( !t ) {
      gl_problem( NULL, "tdfx driver: out of memory" );
      return NULL;
   }

   t->isInTM = GL_FALSE;

   t->whichTMU = TDFX_TMU_NONE;

   t->tm[TDFX_TMU0] = NULL;
   t->tm[TDFX_TMU1] = NULL;

   t->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
   t->magFilt = GR_TEXTUREFILTER_BILINEAR;

   t->sClamp = GR_TEXTURECLAMP_WRAP;
   t->tClamp = GR_TEXTURECLAMP_WRAP;

   t->mmMode = GR_MIPMAP_NEAREST;
   t->LODblend = FXFALSE;

   for ( i = 0 ; i < MAX_TEXTURE_LEVELS ; i++ ) {
      t->image[i].original.data = NULL;
      t->image[i].rescaled.data = NULL;
      t->image[i].compressed.data = NULL;
   }

   return t;
}


/* Given an OpenGL internal texture format, return the corresponding
 * Glide internal texture format and MesaIntTexFormat.
 * If allow32bpp is true, we'll return 32-bit texel formats when
 * appropriate.
 */
static GrTextureFormat_t
tdfxTexGetFormat( tdfxContextPtr fxMesa, struct gl_texture_image *texImage,
		  GLenum format, GLenum type )
{
   const GLboolean allow32bpp = TDFX_IS_NAPALM(fxMesa);
   const GLboolean is32bpp = ( fxMesa->fxScreen->cpp == 4 );
   const struct gl_texture_format *texFormat;
   GrTextureFormat_t ret;

   if ( 0 )
      fprintf( stderr, "internal=%s format=%s type=%s\n",
	       texImage->IntFormat == 3 ? "GL_RGB (3)" :
	       texImage->IntFormat == 4 ? "GL_RGBA (4)" :
	       gl_lookup_enum_by_nr( texImage->IntFormat ),
	       gl_lookup_enum_by_nr( format ),
	       gl_lookup_enum_by_nr( type ) );

#define SET_FORMAT( gr, gl )						\
   do {									\
      ret = (gr);							\
      texFormat = &(gl);						\
   } while (0)

#define SET_FORMAT_32BPP( gr32, gl32, gr16, gl16 )			\
   do {									\
      if ( allow32bpp ) {						\
	 ret = (gr32);							\
	 texFormat = &(gl32);						\
      } else {								\
	 ret = (gr16);							\
	 texFormat = &(gl16);						\
      }									\
   } while (0)

   switch ( texImage->IntFormat ) {
      /* GH: Bias towards GL_RGB, GL_RGBA texture formats.  This has
       * got to be better than sticking them way down the end of this
       * huge list.
       */
   case GL_RGBA:
   case 4:
      if ( format == GL_BGRA ) {
	 if ( type == GL_UNSIGNED_INT_8_8_8_8_REV && allow32bpp ) {
	    SET_FORMAT( GR_TEXFMT_ARGB_8888, _mesa_texformat_argb8888 );
	    break;
	 } else if ( type == GL_UNSIGNED_SHORT_4_4_4_4_REV ) {
	    SET_FORMAT( GR_TEXFMT_ARGB_4444, _mesa_texformat_argb4444 );
	    break;
	 } else if ( type == GL_UNSIGNED_SHORT_1_5_5_5_REV ) {
	    SET_FORMAT( GR_TEXFMT_ARGB_1555, _mesa_texformat_argb1555 );
	    break;
	 }
      }
      if ( allow32bpp && is32bpp ) {
	 SET_FORMAT( GR_TEXFMT_ARGB_8888, _mesa_texformat_rgba8888 );
      } else {
	 SET_FORMAT( GR_TEXFMT_ARGB_4444, _mesa_texformat_argb4444 );
      }
      break;

   case GL_RGB:
   case 3:
      if ( format == GL_RGB && type == GL_UNSIGNED_SHORT_5_6_5 ) {
	 SET_FORMAT( GR_TEXFMT_RGB_565, _mesa_texformat_rgb565 );
	 break;
      }
      if ( allow32bpp && is32bpp ) {
	 SET_FORMAT( GR_TEXFMT_ARGB_8888, _mesa_texformat_rgba8888 );
      } else {
	 SET_FORMAT( GR_TEXFMT_RGB_565, _mesa_texformat_rgb565 );
      }
      break;

      /* GH: Okay, keep checking as normal.  Still test for GL_RGB,
       * GL_RGBA formats first.
       */
   case GL_RGBA8:
   case GL_RGB10_A2:
   case GL_RGBA12:
   case GL_RGBA16:
      SET_FORMAT_32BPP( GR_TEXFMT_ARGB_8888, _mesa_texformat_argb8888,
			GR_TEXFMT_ARGB_4444, _mesa_texformat_argb4444 );
      break;

   case GL_RGBA4:
   case GL_RGBA2:
      SET_FORMAT( GR_TEXFMT_ARGB_4444, _mesa_texformat_argb4444 );
      break;

   case GL_RGB5_A1:
      SET_FORMAT( GR_TEXFMT_ARGB_1555, _mesa_texformat_argb1555 );
      break;

   case GL_RGB8:
   case GL_RGB10:
   case GL_RGB12:
   case GL_RGB16:
      SET_FORMAT_32BPP( GR_TEXFMT_ARGB_8888, _mesa_texformat_argb8888,
			GR_TEXFMT_RGB_565,   _mesa_texformat_rgb565 );
      break;

   case GL_RGB5:
   case GL_RGB4:
   case GL_R3_G3_B2:
      SET_FORMAT( GR_TEXFMT_RGB_565, _mesa_texformat_rgb565 );
      break;

   case GL_ALPHA:
   case GL_ALPHA4:
   case GL_ALPHA8:
   case GL_ALPHA12:
   case GL_ALPHA16:
      SET_FORMAT( GR_TEXFMT_ALPHA_8, _mesa_texformat_a8 );
      break;

   case 1:
   case GL_LUMINANCE:
   case GL_LUMINANCE4:
   case GL_LUMINANCE8:
   case GL_LUMINANCE12:
   case GL_LUMINANCE16:
      SET_FORMAT( GR_TEXFMT_INTENSITY_8, _mesa_texformat_l8 );
      break;

   case 2:
   case GL_LUMINANCE_ALPHA:
   case GL_LUMINANCE4_ALPHA4:
   case GL_LUMINANCE6_ALPHA2:
   case GL_LUMINANCE8_ALPHA8:
   case GL_LUMINANCE12_ALPHA4:
   case GL_LUMINANCE12_ALPHA12:
   case GL_LUMINANCE16_ALPHA16:
      SET_FORMAT( GR_TEXFMT_ALPHA_INTENSITY_88, _mesa_texformat_al88 );
      break;

   case GL_INTENSITY:
   case GL_INTENSITY4:
   case GL_INTENSITY8:
   case GL_INTENSITY12:
   case GL_INTENSITY16:
      SET_FORMAT( GR_TEXFMT_ALPHA_8, _mesa_texformat_i8 );
      break;

   case GL_COLOR_INDEX:
   case GL_COLOR_INDEX1_EXT:
   case GL_COLOR_INDEX2_EXT:
   case GL_COLOR_INDEX4_EXT:
   case GL_COLOR_INDEX8_EXT:
   case GL_COLOR_INDEX12_EXT:
   case GL_COLOR_INDEX16_EXT:
      SET_FORMAT( GR_TEXFMT_P_8, _mesa_texformat_ci8 );
      break;

   case GL_COMPRESSED_RGB_FXT1_3DFX:
   case GL_COMPRESSED_RGBA_FXT1_3DFX:
      SET_FORMAT( GR_TEXFMT_ARGB_CMP_FXT1, _mesa_texformat_argb8888 );
      break;

   default:
      fprintf( stderr, "bad texture format in fxTexGetFormat() %d",
	       texImage->IntFormat );
      return -1;
   }

   texImage->TexFormat = texFormat;

   return ret;
}


/* Calculate a specific texture format given a generic texture format.
 */
static GLint
tdfxDDSpecificCompressedTexFormat( GLcontext *ctx,
				   GLint internalFormat, GLint numDimensions )
{
   if ( numDimensions != 2 ) {
      return internalFormat;
   }

   /* If we don't have pointers to the functions, then we drop back to
    * uncompressed format.  The logic in Mesa proper handles this for
    * us.
    *
    * This is just to ease the transition to a Glide with the texus2
    * library.
    */
   if ( !txImgQuantizeProc || !txImgDequantizeFXT1Proc ) {
      return internalFormat;
   }

   switch ( internalFormat ) {
   case GL_COMPRESSED_RGB_ARB:
      return GL_COMPRESSED_RGB_FXT1_3DFX;
   case GL_COMPRESSED_RGBA_ARB:
      return GL_COMPRESSED_RGBA_FXT1_3DFX;
   default:
      return internalFormat;
   }
}

/* Calculate a specific texture format given a generic texture format.
 */
static GLint
tdfxDDBaseCompressedTexFormat( GLcontext *ctx, GLint internalFormat )
{
   switch ( internalFormat ) {
   case GL_COMPRESSED_RGB_FXT1_3DFX:
      return GL_RGB;
   case GL_COMPRESSED_RGBA_FXT1_3DFX:
      return GL_RGBA;
   default:
      return -1;
   }
}

/* Tell us if an image is compressed.  The real work is done in a macro,
 * but we need to have a function to create a function pointer.
 */
static GLboolean
tdfxDDIsCompressedFormat( GLcontext *ctx, GLint internalFormat )
{
   return tdfxDDIsCompressedFormatMacro( internalFormat );
}

/* Calculate the image size of a compressed texture.
 *
 * The current compressed format, the FXT1 family, all map 8x32 texel
 * blocks into 128 bits.
 *
 * We return 0 if we can't calculate the size.
 *
 * Glide would report this out to us, but we don't have exactly the
 * right parameters.
 */
static GLsizei
tdfxDDCompressedImageSize( GLcontext *ctx,
			   GLenum internalFormat, GLuint numDimensions,
			   GLuint width, GLuint height, GLuint depth )
{
   if ( numDimensions != 2 ) {
      return 0;
   }

   switch ( internalFormat ) {
   case GL_COMPRESSED_RGB_FXT1_3DFX:
   case GL_COMPRESSED_RGBA_FXT1_3DFX:
      /* Round height and width to multiples of 4 and 8, divide the
       * resulting product by 32 to get the number of blocks, and
       * multiply by 32 = 128/8 to get the. number of bytes required.
       * That is to say, just return the product.  Remember that we are
       * returning bytes, not texels, so we have shrunk the texture by a
       * factor of the texel size.
       */
      width = (width   + 0x7) &~ 0x7;
      height = (height + 0x3) &~ 0x3;
      return width * height;
   default:
      return 0;
   }
}


static void tdfxTexusError( const char *string, FxBool fatal )
{
   gl_problem( NULL, string );

   /* Just propagate the fatal value up.
    */
   TexusError = FXTRUE;
   TexusFatalError = fatal;
}


static GLboolean
tdfxDDTexImage2D( GLcontext *ctx, GLenum target, GLint level,
		  GLenum format, GLenum type, const GLvoid *pixels,
		  const struct gl_pixelstore_attrib * packing,
		  struct gl_texture_object *texObj,
		  struct gl_texture_image *texImage,
		  GLboolean *retainInternalCopy )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   const struct gl_texture_format *texFormat;
   GrTextureFormat_t glideFormat;
   tdfxTexObjPtr t;
   tdfxTexImagePtr image;
   GLint dstWidth, dstHeight, wScale, hScale;
   GLboolean isCompressedFormat;
   GLint texSize;
   void *uncompressedImage;

   if ( 0 ) {
      printf("TexImage id=%d int 0x%x  format 0x%x  type 0x%x  %dx%d\n",
	     texObj->Name, texImage->IntFormat, format, type,
	     texImage->Width, texImage->Height);
   }

   isCompressedFormat = texImage->IsCompressed;
   if ( target != GL_TEXTURE_2D || texImage->Border > 0 )
      return GL_FALSE;

   if ( !texObj->DriverData )
      texObj->DriverData = tdfxAllocTexObj( fxMesa );

   t = TDFX_TEXTURE_DATA(texObj);
   image = &t->image[level];

   /* Determine the appropriate GL internal texel format, Mesa internal
    * texel format, and texelSize (bytes) given the user's internal
    * texture format hint.
    */
   glideFormat = tdfxTexGetFormat( fxMesa, texImage, format, type );

   /* Get the destination internal format.
    */
   texFormat = texImage->TexFormat;

   /* Determine width and height scale factors for texture.  Remember,
    * Glide is limited to 8:1 aspect ratios.
    */
   tdfxTexGetInfo( ctx,
		   texImage->Width, texImage->Height,
		   NULL,       /* lod level          */
		   NULL,       /* aspect ratio       */
		   NULL, NULL, /* sscale, tscale     */
		   &wScale, &hScale );
   dstWidth = texImage->Width * wScale;
   dstHeight = texImage->Height * hScale;
   if ( isCompressedFormat ) {
      texSize = tdfxDDCompressedImageSize( ctx,
					   texImage->IntFormat, 2,
					   texImage->Width, texImage->Height,
					   1 );
   } else {
      texSize = dstWidth * dstHeight * texFormat->TexelBytes;
   }

   /* If the image is not compressed, this doesn't matter, but it
    * might as well have a sensible value, and it might save a failure
    * later on.
    */
   texImage->CompressedSize = texSize;

   /* Allocate new storage for texture image, if needed.  This
    * conditional wants to set uncompressedImage to point to the
    * uncompressed image, and mml->data to the texture data.  If the
    * image is uncompressed, these are identical.  If the image is not
    * compressed, these are different.
    */
   if ( !image->original.data || image->glideFormat != glideFormat ||
	image->original.width != texImage->Width ||
	image->original.height != texImage->Height )
   {
      if ( image->original.data ) {
	 FREE( image->original.data );
	 image->original.data = NULL;
      }
      if ( image->rescaled.data ) {
	 FREE( image->rescaled.data );
	 image->rescaled.data = NULL;
      }
      if ( image->compressed.data ) {
	 FREE( image->compressed.data );
	 image->compressed.data = NULL;
      }

      image->original.data = (void *)
	 MALLOC( texImage->Width * texImage->Height * texFormat->TexelBytes );
      if ( !image->original.data )
	 return GL_FALSE;

      image->original.width = texImage->Width;
      image->original.height = texImage->Height;

      image->glideFormat = glideFormat;
      image->wScale = wScale;
      image->hScale = hScale;

      image->dataSize = texSize;

      t->info.format = glideFormat;
      tdfxTMMoveOutTM( fxMesa, texObj );
      /*tdfxTexInvalidate( ctx, texObj );*/
   }

   /* Store the texture image into uncompressedImage.
    */
   if ( !_mesa_convert_texsubimage2d( texFormat->IntFormat,
				      0, 0, texImage->Width,
				      texImage->Height, texImage->Width,
				      format, type, packing, pixels,
				      image->original.data ) ) {
      return GL_FALSE;
   }

   uncompressedImage = image->original.data;

   /* GH: Sigh...
    */
   if ( wScale > 1 || hScale > 1 ) {
      if ( image->rescaled.data ) {
	 FREE( image->rescaled.data );
	 image->rescaled.data = NULL;
      }

      image->rescaled.data = (void *) MALLOC( dstWidth * dstHeight *
					      texFormat->TexelBytes );
      if ( !image->rescaled.data )
	 return GL_FALSE;

      image->rescaled.width = dstWidth;
      image->rescaled.height = dstHeight;

      _mesa_rescale_teximage2d( texFormat,
				texImage->Width, texImage->Height,
				dstWidth, dstHeight,
				image->original.data, image->rescaled.data );

      uncompressedImage = image->rescaled.data;
   }

   image->data = uncompressedImage;

#if ENABLE_COMPRESSED_TEXURES
   /* Now compress it if necessary.
    */
   if ( isCompressedFormat ) {
      TxErrorCallbackFnc_t oldErrorCallback;

      /* GH: This will segfault...
       */
      txErrorSetCallbackProc( fxTexusError, &oldErrorCallback );
      txImgQuantizeProc( (char *)image->compressed.data,
			 (char *)uncompressedImage,
			 texImage->Width, texImage->Height,
			 glideFormat, TX_DITHER_NONE );
      txErrorSetCallbackProc( oldErrorCallback, NULL );

      TexusError = FXFALSE;

      if ( TexusFatalError ) {
	 FREE( image->data );
	 image->data = NULL;
	 TexusFatalError = FXFALSE;
	 return GL_FALSE;
      }
   }
#endif

   tdfxRevalidateTexture( ctx, texObj );

   t->reloadImages = GL_TRUE;
   fxMesa->new_state |= TDFX_NEW_TEXTURE;

   *retainInternalCopy = GL_FALSE;
   return GL_TRUE;
}


static GLboolean
tdfxDDTexSubImage2D( GLcontext *ctx, GLenum target, GLint level,
		     GLint xoffset, GLint yoffset,
		     GLsizei width, GLsizei height,
		     GLenum format, GLenum type, const GLvoid *pixels,
		     const struct gl_pixelstore_attrib *packing,
		     struct gl_texture_object *texObj,
		     struct gl_texture_image *texImage )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   tdfxTexObjPtr t = TDFX_TEXTURE_DATA(texObj);
   tdfxTexImagePtr image;
   GLint wscale, hscale;
   GLboolean result;
#if 0
   GLint dstStride = 0;
   void *uncompressedImage = NULL;
   FxU32 uncompressedSize;
   TxErrorCallbackFnc_t oldErrorCallback;
#endif

   return GL_TRUE;

   if ( target != GL_TEXTURE_2D )
      return GL_FALSE;

   if ( !t )
      return GL_FALSE;

   if ( 0 ) {
      fprintf( stderr, "TexSubImage id=%d lvl=%d int=0x%x format=0x%x type=0x%x  x=%d y=%d w=%d h=%d fullW=%d fullH=%d\n",
	       texObj->Name, level, texImage->IntFormat, format, type,
	       xoffset, yoffset, width, height,
	       texImage->Width, texImage->Height );
   }

   image= &t->image[level];

   tdfxTexGetInfo( ctx, texImage->Width, texImage->Height,
		   NULL, NULL, NULL, NULL, &wscale, &hscale );

   /* Must have an existing texture image!
    */
   assert( image->data );

#if ENABLE_COMPRESSED_TEXTURES
   if ( image->glideFormat == GR_TEXFMT_ARGB_CMP_FXT1 ) {
      /*
       * There are some special legality constraints for compressed
       * textures.
       */
      if ((xoffset != texImage->Border)
	  || (yoffset != texImage->Border)) {
	 gl_error( ctx,
		   GL_INVALID_OPERATION,
		   "glTexSubImage2D(offset)" );
	 return GL_FALSE;
      }
      if ((width != texImage->Width)
	  || (height != texImage->Height)) {
	 gl_error( ctx,
		   GL_INVALID_VALUE,
		   "glTexSubImage2D(image size)" );
	 return GL_FALSE;
      }
      /*
       * The width and height have to be multiples of
       * 8 and 4 respectively.
       */
      width  = (image->width  + 0x7) &~ 0x7;
      height = (image->height + 0x3) &~ 0x3;
      /*
       * A texel is 8888 for this format.
       */
      uncompressedSize = image->width * image->height * 4;
      uncompressedImage = (void *)MALLOC(uncompressedSize);
      /*
       * Convert the data.
       */
      result = _mesa_convert_texsubimage2d( MESA_FORMAT_ARGB8888,
					    xoffset, yoffset, width, height,
					    texImage->Width, format, type,
					    packing, pixels, image->data );
      if (!result) {
	 FREE(uncompressedImage);
	 printf("TexSubImage convert failed\n");
	 return GL_FALSE;
      }
      /*
       * Now that we have converted the data, then compress it.
       */
      (*txErrorSetCallbackProc)(fxTexusError, &oldErrorCallback);
      (*txImgQuantizeProc)((char *)image->data,
			   (char *)uncompressedImage,
			   image->width,
			   image->height,
			   image->glideFormat,
			   TX_DITHER_NONE);
      (*txErrorSetCallbackProc)(oldErrorCallback, NULL);
      result = TexusFatalError;
      TexusFatalError = TexusError = FXFALSE;
      /*
       * We don't need this any more.
       */
      FREE(uncompressedImage);
   } else
#endif
   {
      if ( !_mesa_convert_texsubimage2d( texImage->TexFormat->IntFormat,
					 xoffset, yoffset, width, height,
					 texImage->Width,
					 format, type, packing,
					 pixels, image->original.data ) ) {
	 return GL_FALSE;
      }

      if ( image->wScale > 1 || image->hScale > 1 ) {
	 _mesa_rescale_teximage2d( texImage->TexFormat->IntFormat,
				   image->original.width,
				   image->original.height,
				   image->rescaled.width,
				   image->rescaled.height,
				   image->original.data,
				   image->rescaled.data );
      }
   }

   if ( !result )
      return GL_FALSE;

   t->reloadImages = GL_TRUE; /* signal the image needs to be reloaded */
   fxMesa->new_state |= TDFX_NEW_TEXTURE;  /* XXX this might be a bit much */

   return GL_TRUE;
}



#if ENABLE_COMPRESSED_TEXTURES

/**********************************************************************/
/**** COMPRESSED TEXTURE IMAGE FUNCTIONS                           ****/
/**********************************************************************/

static GLboolean
tdfxDDCompressedTexImage2D( GLcontext *ctx, GLenum target,
                            GLint level, GLsizei imageSize,
                            const GLvoid *data,
                            struct gl_texture_object *texObj,
                            struct gl_texture_image *texImage,
                            GLboolean *retainInternalCopy)
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   const GLboolean allow32bpt = TDFX_IS_NAPALM(fxMesa);
   GrTextureFormat_t gldformat;
   tdfxTexObjPtr t;
   tdfxMipMapLevel *mml;
   GLint dstWidth, dstHeight, wScale, hScale, texelSize;
   GLboolean isCompressedFormat;
   GLsizei texSize;

#if 0

   if (target != GL_TEXTURE_2D || texImage->Border > 0)
      return GL_FALSE;

   if (!texObj->DriverData)
      texObj->DriverData = tdfxAllocTexObj(fxMesa);

   t = TDFX_TEXTURE_DATA(texObj);
   mml = &t->mipmapLevel[level];

   isCompressedFormat = tdfxDDIsCompressedGlideFormatMacro(texImage->IntFormat);
   if (!isCompressedFormat) {
      gl_error( ctx, GL_INVALID_ENUM, "glCompressedTexImage2D(format)" );
      return GL_FALSE;
   }
   /* Determine the apporpriate GL internal texel format, Mesa internal
    * texel format, and texelSize (bytes) given the user's internal
    * texture format hint.
    */
   tdfxTexGetFormat(texImage->IntFormat, allow32bpt,
		    &gldformat, &intFormat, &texelSize);

   /* Determine width and height scale factors for texture.
    * Remember, Glide is limited to 8:1 aspect ratios.
    */
   tdfxTexGetInfo(ctx,
		  texImage->Width, texImage->Height,
		  NULL,       /* lod level          */
		  NULL,       /* aspect ratio       */
		  NULL, NULL, /* sscale, tscale     */
		  &wScale, &hScale);
   dstWidth = texImage->Width * wScale;
   dstHeight = texImage->Height * hScale;
   /* housekeeping */
   _mesa_set_teximage_component_sizes(intFormat, texImage);

   texSize = tdfxDDCompressedImageSize(ctx,
				       texImage->IntFormat,
				       2,
				       texImage->Width,
				       texImage->Height,
				       1);
   if (texSize != imageSize) {
      gl_error(ctx,
	       GL_INVALID_VALUE,
	       "glCompressedTexImage2D(texsize)");
      return GL_FALSE;
   }

   /* allocate new storage for texture image, if needed */
   if (!image->data || image->glideFormat != gldformat ||
       image->width != dstWidth || image->height != dstHeight ||
       texSize != image->dataSize) {
      if (image->data) {
	 FREE(image->data);
      }
      image->data = MALLOC(texSize);
      if (!image->data) {
	 return GL_FALSE;
      }
      image->texelSize = texelSize;
      image->glideFormat = gldformat;
      image->width = dstWidth;
      image->height = dstHeight;
      tdfxTMMoveOutTM(fxMesa, texObj);
      /*tdfxTexInvalidate(ctx, texObj);*/
   }

   /* save the texture data */
   MEMCPY(image->data, data, imageSize);

   tdfxRevalidateTexture(ctx, texObj);

   t->reloadImages = GL_TRUE;
   fxMesa->new_state |= TDFX_NEW_TEXTURE;

#endif

   *retainInternalCopy = GL_FALSE;
   return GL_TRUE;
}

static GLboolean
tdfxDDCompressedTexSubImage2D( GLcontext *ctx, GLenum target,
                               GLint level, GLint xoffset,
                               GLint yoffset, GLsizei width,
                               GLint height, GLenum format,
                               GLsizei imageSize, const GLvoid *data,
                               struct gl_texture_object *texObj,
                               struct gl_texture_image *texImage )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   tdfxTexObjPtr t;
   tdfxMipMapLevel *mml;

#if 0

   /*
    * We punt if we are not replacing the entire image.  This
    * is allowed by the spec.
    */
   if ((xoffset != 0) && (yoffset != 0)
       && (width != texImage->Width)
       && (height != texImage->Height)) {
      return GL_FALSE;
   }

   t = TDFX_TEXTURE_DATA(texObj);
   mml = &t->mipmapLevel[level];
   if (imageSize != image->dataSize) {
      return GL_FALSE;
   }
   MEMCPY(data, image->data, imageSize);

   t->reloadImages = GL_TRUE;
   fxMesa->new_state |= TDFX_NEW_TEXTURE;

#endif

   return GL_TRUE;
}


#endif /* ENABLE_COMPRESSED_TEXTURES */







/* ================================================================
 *
 */

static void tdfxDDBindTexture( GLcontext *ctx, GLenum target,
			       struct gl_texture_object *tObj )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   tdfxTexObjPtr t;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, __FUNCTION__ "( %d, %p )\n",
	       tObj->Name, tObj->DriverData );
   }

   if ( target != GL_TEXTURE_2D )
      return;

   if ( !tObj->DriverData )
      tObj->DriverData = tdfxAllocTexObj( fxMesa );

   t = TDFX_TEXTURE_DATA(tObj);
   t->lastTimeUsed = fxMesa->texBindNumber++;

   fxMesa->new_state |= TDFX_NEW_TEXTURE;
}

static void tdfxDDTexEnv( GLcontext *ctx, GLenum target,
			  GLenum pname, const GLfloat *param )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      if ( param ) {
	 fprintf( stderr, __FUNCTION__"( %x, %x )\n", pname, (GLint)(*param) );
      } else {
	 fprintf( stderr, __FUNCTION__"( %x )\n", pname );
      }
   }

   fxMesa->new_state |= TDFX_NEW_TEXTURE;
}

static void tdfxDDTexParameter( GLcontext *ctx, GLenum target,
				struct gl_texture_object *tObj,
				GLenum pname, const GLfloat *params )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLenum param = (GLenum) (GLint) params[0];
   tdfxTexObjPtr t;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, __FUNCTION__ "( %d, %p, %x, %x )\n",
	       tObj->Name, tObj->DriverData, pname, param );
   }

   if ( target != GL_TEXTURE_2D )
      return;

   if ( !tObj->DriverData )
      tObj->DriverData = tdfxAllocTexObj( fxMesa );

   t = TDFX_TEXTURE_DATA(tObj);

   switch ( pname ) {
   case GL_TEXTURE_MIN_FILTER:
      switch ( param ) {
      case GL_NEAREST:
	 t->mmMode = GR_MIPMAP_DISABLE;
	 t->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
	 t->LODblend = FXFALSE;
	 break;

      case GL_LINEAR:
	 t->mmMode = GR_MIPMAP_DISABLE;
	 t->minFilt = GR_TEXTUREFILTER_BILINEAR;
	 t->LODblend = FXFALSE;
	 break;

      case GL_NEAREST_MIPMAP_LINEAR:
	 if ( TDFX_IS_NAPALM(fxMesa) ) {
	    if ( fxMesa->haveTwoTMUs ) {
	       t->mmMode = GR_MIPMAP_NEAREST;
	       t->LODblend = FXTRUE;
	    } else {
	       t->mmMode = GR_MIPMAP_NEAREST_DITHER;
	       t->LODblend = FXFALSE;
	    }
	    t->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
	    break;
	 }
	 /* XXX Voodoo3/Banshee mipmap blending seems to produce
	  * incorrectly filtered colors for the smallest mipmap levels.
	  * To work-around we fall-through here and use a different filter.
	  */
      case GL_NEAREST_MIPMAP_NEAREST:
	 t->mmMode = GR_MIPMAP_NEAREST;
	 t->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
	 t->LODblend = FXFALSE;
	 break;

      case GL_LINEAR_MIPMAP_LINEAR:
	 if ( TDFX_IS_NAPALM(fxMesa) ) {
	    if ( fxMesa->haveTwoTMUs ) {
	       t->mmMode = GR_MIPMAP_NEAREST;
	       t->LODblend = FXTRUE;
	    } else {
	       t->mmMode = GR_MIPMAP_NEAREST_DITHER;
	       t->LODblend = FXFALSE;
	    }
	    t->minFilt = GR_TEXTUREFILTER_BILINEAR;
	    break;
	 }
	 /* XXX Voodoo3/Banshee mipmap blending seems to produce
	  * incorrectly filtered colors for the smallest mipmap levels.
	  * To work-around we fall-through here and use a different filter.
	  */
      case GL_LINEAR_MIPMAP_NEAREST:
	 t->mmMode = GR_MIPMAP_NEAREST;
	 t->minFilt = GR_TEXTUREFILTER_BILINEAR;
	 t->LODblend = FXFALSE;
	 break;
      default:
	 break;
      }
      tdfxRevalidateTexture( ctx, tObj );
      fxMesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_MAG_FILTER:
      switch ( param ) {
      case GL_NEAREST:
	 t->magFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
	 break;
      case GL_LINEAR:
	 t->magFilt = GR_TEXTUREFILTER_BILINEAR;
	 break;
      default:
	 break;
      }
      fxMesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_WRAP_S:
      switch ( param ) {
      case GL_CLAMP:
	 t->sClamp = GR_TEXTURECLAMP_CLAMP;
	 break;
      case GL_REPEAT:
	 t->sClamp = GR_TEXTURECLAMP_WRAP;
	 break;
      default:
	 break;
      }
      fxMesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_WRAP_T:
      switch ( param ) {
      case GL_CLAMP:
	 t->tClamp = GR_TEXTURECLAMP_CLAMP;
	 break;
      case GL_REPEAT:
	 t->tClamp = GR_TEXTURECLAMP_WRAP;
	 break;
      default:
	 break;
      }
      fxMesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_BASE_LEVEL:
      tdfxRevalidateTexture( ctx, tObj );
      break;

   case GL_TEXTURE_MAX_LEVEL:
      tdfxRevalidateTexture( ctx, tObj );
      break;

   case GL_TEXTURE_BORDER_COLOR:
      /* TO DO */
      break;
   case GL_TEXTURE_MIN_LOD:
      /* TO DO */
      break;
   case GL_TEXTURE_MAX_LOD:
      /* TO DO */
      break;

   default:
      break;
   }
}

static void tdfxDDDeleteTexture( GLcontext *ctx,
				 struct gl_texture_object *tObj )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   tdfxTMFreeTexture( fxMesa, tObj );

   fxMesa->new_state |= TDFX_NEW_TEXTURE;
}

static GLboolean tdfxDDIsTextureResident( GLcontext *ctx,
					  struct gl_texture_object *tObj )
{
   tdfxTexObjPtr t = TDFX_TEXTURE_DATA(tObj);

   return ( t && t->isInTM );
}


/* Convert a gl_color_table texture palette to Glide's format.
 */
static void
tdfxConvertPalette( FxU32 data[256], const struct gl_color_table *table )
{
   const GLubyte *tableUB = (const GLubyte *) table->Table;
   GLint width = table->Size;
   FxU32 r, g, b, a;
   GLint i;

   ASSERT( table->TableType == GL_UNSIGNED_BYTE );

   switch ( table->Format ) {
   case GL_RGBA:
      for ( i = 0 ; i < width ; i++ ) {
	 r = tableUB[i * 4 + 0];
	 g = tableUB[i * 4 + 1];
	 b = tableUB[i * 4 + 2];
	 a = tableUB[i * 4 + 3];
	 data[i] = PACK_COLOR_8888( a, r, g, b );
      }
      break;
   case GL_RGB:
      for ( i = 0 ; i < width ; i++ ) {
	 r = tableUB[i * 3 + 0];
	 g = tableUB[i * 3 + 1];
	 b = tableUB[i * 3 + 2];
	 a = 255;
	 data[i] = PACK_COLOR_8888( a, r, g, b );
      }
      break;
   case GL_LUMINANCE:
      for ( i = 0 ; i < width ; i++ ) {
	 r = tableUB[i];
	 g = tableUB[i];
	 b = tableUB[i];
	 a = 255;
	 data[i] = PACK_COLOR_8888( a, r, g, b );
      }
      break;
   case GL_ALPHA:
      for ( i = 0 ; i < width ; i++ ) {
	 r = g = b = 255;
	 a = tableUB[i];
	 data[i] = PACK_COLOR_8888( a, r, g, b );
      }
      break;
   case GL_LUMINANCE_ALPHA:
      for ( i = 0 ; i < width ; i++ ) {
	 r = g = b = tableUB[i * 2 + 0];
	 a = tableUB[i * 2 + 1];
	 data[i] = PACK_COLOR_8888( a, r, g, b );
      }
      break;
   case GL_INTENSITY:
      for ( i = 0 ; i < width ; i++ ) {
	 r = tableUB[i];
	 g = tableUB[i];
	 b = tableUB[i];
	 a = tableUB[i];
	 data[i] = PACK_COLOR_8888( a, r, g, b );
      }
      break;
   }
}

static void
tdfxDDTexturePalette( GLcontext *ctx, struct gl_texture_object *tObj )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   tdfxTexObjPtr t;

   if ( tObj ) {
      /* Per-texture palette */
      if ( !tObj->DriverData )
	 tObj->DriverData = tdfxAllocTexObj(fxMesa);

      t = TDFX_TEXTURE_DATA(tObj);
      tdfxConvertPalette( t->palette.data, &tObj->Palette );
      /*tdfxTexInvalidate( ctx, tObj );*/
   } else {
      /* Global texture palette */
      tdfxConvertPalette( fxMesa->glbPalette.data, &ctx->Texture.Palette );
   }

   fxMesa->new_state |= TDFX_NEW_TEXTURE; /* XXX too heavy-handed */
}




/**********************************************************************/
/**** NEW TEXTURE IMAGE FUNCTIONS                                  ****/
/**********************************************************************/



#if 0
static void
PrintTexture(int w, int h, int c, const GLubyte * data)
{
   int i, j;
   for (i = 0; i < h; i++) {
      for (j = 0; j < w; j++) {
	 if (c == 2)
	    printf("%02x %02x  ", data[0], data[1]);
	 else if (c == 3)
	    printf("%02x %02x %02x  ", data[0], data[1], data[2]);
	 data += c;
      }
      printf("\n");
   }
}
#endif


static GLboolean
tdfxDDTestProxyTexImage( GLcontext *ctx, GLenum target,
			 GLint level, GLint internalFormat,
			 GLenum format, GLenum type,
			 GLint width, GLint height,
			 GLint depth, GLint border )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   struct gl_shared_state *mesaShared = fxMesa->glCtx->Shared;
   struct tdfxSharedState *shared = (struct tdfxSharedState *) mesaShared->DriverData;

   switch (target) {
   case GL_PROXY_TEXTURE_1D:
      return GL_TRUE;  /* software rendering */
   case GL_PROXY_TEXTURE_2D:
   {
      struct gl_texture_object *tObj;
      tdfxTexObjPtr t;
      int memNeeded;

      tObj = ctx->Texture.Proxy2D;
      if (!tObj->DriverData)
	 tObj->DriverData = tdfxAllocTexObj(fxMesa);
      t = TDFX_TEXTURE_DATA(tObj);

      /* assign the parameters to test against */
      tObj->Image[level]->Width = width;
      tObj->Image[level]->Height = height;
      tObj->Image[level]->Border = border;
      tObj->Image[level]->IntFormat = internalFormat;
      if (level == 0) {
	 /* don't use mipmap levels > 0 */
	 tObj->MinFilter = tObj->MagFilter = GL_NEAREST;
      }
      else {
	 /* test with all mipmap levels */
	 tObj->MinFilter = GL_LINEAR_MIPMAP_LINEAR;
	 tObj->MagFilter = GL_NEAREST;
      }
      tdfxRevalidateTexture(ctx, tObj);

      /*
	printf("small lodlog2 0x%x\n", t->info.smallLodLog2);
	printf("large lodlog2 0x%x\n", t->info.largeLodLog2);
	printf("aspect ratio 0x%x\n", t->info.aspectRatioLog2);
	printf("glide format 0x%x\n", t->info.format);
	printf("data %p\n", t->info.data);
	printf("lodblend %d\n", (int) t->LODblend);
      */

      /* determine where texture will reside */
      if (t->LODblend && !shared->umaTexMemory) {
	 /* XXX GR_MIPMAPLEVELMASK_BOTH might not be right, but works */
	 memNeeded = FX_grTexTextureMemRequired_NoLock(
	    GR_MIPMAPLEVELMASK_BOTH, &(t->info));
      }
      else {
	 /* XXX GR_MIPMAPLEVELMASK_BOTH might not be right, but works */
	 memNeeded = FX_grTexTextureMemRequired_NoLock(
	    GR_MIPMAPLEVELMASK_BOTH, &(t->info));
      }
      /*
	printf("Proxy test %d > %d\n", memNeeded, shared->totalTexMem[0]);
      */
      if (memNeeded > shared->totalTexMem[0])
	 return GL_FALSE;
      else
	 return GL_TRUE;
   }
   case GL_PROXY_TEXTURE_3D:
      return GL_TRUE;  /* software rendering */
   default:
      return GL_TRUE;  /* never happens, silence compiler */
   }
}


/*
 * Return a texture image to Mesa.  This is either to satisfy
 * a glGetTexImage() call or to prepare for software texturing.
 */
static GLvoid *
tdfxDDGetTexImage( GLcontext *ctx, GLenum target, GLint level,
                  const struct gl_texture_object *texObj,
                  GLenum *formatOut, GLenum * typeOut,
                  GLboolean *freeImageOut )
{
   tdfxTexObjPtr t = TDFX_TEXTURE_DATA(texObj);
   tdfxTexImagePtr image;

   if ( target != GL_TEXTURE_2D )
      return NULL;

   if ( !t )
      return NULL;

#if 0

   t = TDFX_TEXTURE_DATA(texObj);
   mml = &t->mipmapLevel[level];
   if (image->data) {
      MesaIntTexFormat mesaFormat;
      GLenum glFormat;
      struct gl_texture_image *texImage = texObj->Image[level];
      GLint srcStride;
      void *uncompressedImage = NULL;

      GLubyte *data =
	 (GLubyte *) MALLOC(texImage->Width * texImage->Height * 4);
      if (!data)
	 return NULL;

      uncompressedImage = (void *)image->data;
      switch (image->glideFormat) {
      case GR_TEXFMT_INTENSITY_8:
	 mesaFormat = MESA_I8;
	 glFormat = GL_INTENSITY;
	 srcStride = image->width;
	 break;
      case GR_TEXFMT_ALPHA_INTENSITY_88:
	 mesaFormat = MESA_A8_L8;
	 glFormat = GL_LUMINANCE_ALPHA;
	 srcStride = image->width;
	 break;
      case GR_TEXFMT_ALPHA_8:
	 if (texImage->Format == GL_INTENSITY) {
	    mesaFormat = MESA_I8;
	    glFormat = GL_INTENSITY;
	 }
	 else {
	    mesaFormat = MESA_A8;
	    glFormat = GL_ALPHA;
	 }
	 srcStride = image->width;
	 break;
      case GR_TEXFMT_RGB_565:
	 mesaFormat = MESA_R5_G6_B5;
	 glFormat = GL_RGB;
	 srcStride = image->width * 2;
	 break;
      case GR_TEXFMT_ARGB_8888:
	 mesaFormat = MESA_A8_R8_G8_B8;
	 glFormat = GL_RGBA;
	 srcStride = image->width * 4;
	 break;
      case GR_TEXFMT_ARGB_4444:
	 mesaFormat = MESA_A4_R4_G4_B4;
	 glFormat = GL_RGBA;
	 srcStride = image->width * 2;
	 break;
      case GR_TEXFMT_ARGB_1555:
	 mesaFormat = MESA_A1_R5_G5_B5;
	 glFormat = GL_RGBA;
	 srcStride = image->width * 2;
	 break;
      case GR_TEXFMT_P_8:
	 mesaFormat = MESA_C8;
	 glFormat = GL_COLOR_INDEX;
	 srcStride = image->width;
	 break;
      case GR_TEXFMT_ARGB_CMP_FXT1:
	 mesaFormat = MESA_A8_R8_G8_B8;
	 glFormat = GL_RGBA;
	 srcStride = image->width * 4;
	 /*
	  * Allocate data for the uncompressed image,
	  * decompress the image.  The data will be deallocated
	  * after it is converted to the mesa format.
	  */
	 uncompressedImage = MALLOC(image->width * image->height * 4);
	 if (!uncompressedImage) {
	    gl_problem(NULL, "can't get memory in tdfxDDGetTexImage");
	    return NULL;
	 }
	 (*txImgDequantizeFXT1Proc)((FxU32 *)uncompressedImage,
				    (FxU32 *)image->data,
				    image->width,
				    image->height);
	 break;
      default:
	 gl_problem(NULL, "Bad glideFormat in tdfxDDGetTexImage");
	 return NULL;
      }
      _mesa_unconvert_teximage(mesaFormat, image->width, image->height,
			       uncompressedImage, srcStride, texImage->Width,
			       texImage->Height, glFormat, data);
      if (uncompressedImage != image->data) {
	 FREE(uncompressedImage);
      }
      *formatOut = glFormat;
      *typeOut = GL_UNSIGNED_BYTE;
      *freeImageOut = GL_TRUE;
      return data;
   }
   else
#endif
   {
      return NULL;
   }
}

#if ENABLE_COMPRESSED_TEXTURES

/* This is called from _mesa_GetCompressedTexImage.  We just
 * copy out the compressed data.
 */
static void
tdfxDDGetCompressedTexImage( GLcontext *ctx, GLenum target,
                             GLint lod, void *image,
                             const struct gl_texture_object *texObj,
                             struct gl_texture_image *texImage )
{
   tdfxTexObjPtr t;
   tdfxMipMapLevel *mml;

   if (target != GL_TEXTURE_2D)
      return;

   if (!texObj->DriverData)
      return;

   t = TDFX_TEXTURE_DATA(texObj);
   mml = &t->mipmapLevel[lod];
   if (image->data) {
      MEMCPY(image, image->data, image->dataSize);
   }
}

#endif




void tdfxDDInitTextureFuncs( GLcontext *ctx )
{
   ctx->Driver.BindTexture		= tdfxDDBindTexture;
   ctx->Driver.DeleteTexture		= tdfxDDDeleteTexture;
   ctx->Driver.TexEnv			= tdfxDDTexEnv;
   ctx->Driver.TexParameter		= tdfxDDTexParameter;
   ctx->Driver.TexImage2D		= tdfxDDTexImage2D;
   ctx->Driver.TexSubImage2D		= tdfxDDTexSubImage2D;
   ctx->Driver.GetTexImage		= tdfxDDGetTexImage;
   ctx->Driver.UpdateTexturePalette	= tdfxDDTexturePalette;
}
