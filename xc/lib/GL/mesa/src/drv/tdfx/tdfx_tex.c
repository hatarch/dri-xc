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
 */

#include "image.h"
#include "texutil.h"
#include "texformat.h"
#include "teximage.h"
#include "texstore.h"

#include "tdfx_context.h"
#include "tdfx_tex.h"
#include "tdfx_texman.h"



static int
logbase2(int n)
{
   GLint i = 1;
   GLint log2 = 0;

   if (n < 0) {
      return -1;
   }

   while (n > i) {
      i *= 2;
      log2++;
   }
   if (i != n) {
      return -1;
   }
   else {
      return log2;
   }
}


/*
 * Compute various texture image parameters.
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
static void
tdfxTexGetInfo(const GLcontext *ctx, int w, int h,
               GrLOD_t *lodlevel, GrAspectRatio_t *aspectratio,
               float *sscale, float *tscale,
               int *wscale, int *hscale)
{
   int logw, logh, ar, lod, ws, hs;
   float s, t;

   ASSERT(w >= 1);
   ASSERT(h >= 1);

   logw = logbase2(w);
   logh = logbase2(h);
   ar = logw - logh;  /* aspect ratio = difference in log dimensions */

   /* Hardware only allows a maximum aspect ratio of 8x1, so handle
      |ar| > 3 by scaling the image and using an 8x1 aspect ratio */
   if (ar >= 0) {
      ASSERT(width >= height);
      lod = logw;
      s = 256.0;
      ws = 1;
      if (ar <= GR_ASPECT_LOG2_8x1) {
	 t = 256 >> ar;
	 hs = 1;
      }
      else {
	 /* have to stretch image height */
	 t = 32.0;
	 hs = 1 << (ar - 3);
      }
   }
   else {
      ASSERT(width < height);
      lod = logh;
      t = 256.0;
      hs = 1;
      if (ar >= GR_ASPECT_LOG2_1x8) {
	 s = 256 >> -ar;
	 ws = 1;
      }
      else {
	 /* have to stretch image width */
	 s = 32.0;
	 ws = 1 << (-ar - 3);
      }
   }

   if (ar < GR_ASPECT_LOG2_1x8)
      ar = GR_ASPECT_LOG2_1x8;
   else if (ar > GR_ASPECT_LOG2_8x1)
      ar = GR_ASPECT_LOG2_8x1;

   if (lodlevel)
      *lodlevel = (GrLOD_t) lod;
   if (aspectratio)
      *aspectratio = (GrAspectRatio_t) ar;
   if (sscale)
      *sscale = s;
   if (tscale)
      *tscale = t;
   if (wscale)
      *wscale = ws;
   if (hscale)
      *hscale = hs;
}


/*
 * We need to call this when a texture object's minification filter
 * or texture image sizes change.
 */
static void RevalidateTexture(GLcontext *ctx, struct gl_texture_object *texObj)
{
   tdfxTexObjPtr t = TDFX_TEXTURE_DATA(texObj);
   GLint minl, maxl;

   if (!t)
      return;

   minl = maxl = texObj->BaseLevel;

   if (texObj->Image[minl]) {
      maxl = MIN2(texObj->MaxLevel, texObj->Image[minl]->MaxLog2);

      /* compute largeLodLog2, aspect ratio and texcoord scale factors */
      tdfxTexGetInfo(ctx, texObj->Image[minl]->Width, texObj->Image[minl]->Height,
		     &t->info.largeLodLog2,
		     &t->info.aspectRatioLog2,
		     &(t->sScale), &(t->tScale), NULL, NULL);
   }

   if (texObj->Image[maxl] &&
       (texObj->MinFilter != GL_NEAREST) &&
       (texObj->MinFilter != GL_LINEAR)) {
      /* mipmapping: need to compute smallLodLog2 */
      tdfxTexGetInfo(ctx, texObj->Image[maxl]->Width,
		     texObj->Image[maxl]->Height,
		     &t->info.smallLodLog2, NULL,
		     NULL, NULL, NULL, NULL);
   }
   else {
      /* not mipmapping: smallLodLog2 = largeLodLog2 */
      t->info.smallLodLog2 = t->info.largeLodLog2;
      maxl = minl;
   }

   t->minLevel = minl;
   t->maxLevel = maxl;
   t->info.data = NULL;
}


static tdfxTexObjPtr
tdfxAllocTexObjData( tdfxContextPtr tmesa )
{
   tdfxTexObjPtr t;

   t = CALLOC( sizeof(tdfxTexObj) );
   if ( !t ) {
      _mesa_problem( NULL, "tdfx driver: out of memory" );
      return NULL;
   }

   t->isInTM = GL_FALSE;

   t->whichTMU = TDFX_TMU_NONE;

   t->range[TDFX_TMU0] = NULL;
   t->range[TDFX_TMU1] = NULL;

   t->minFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
   t->magFilt = GR_TEXTUREFILTER_BILINEAR;

   t->sClamp = GR_TEXTURECLAMP_WRAP;
   t->tClamp = GR_TEXTURECLAMP_WRAP;

   t->mmMode = GR_MIPMAP_NEAREST;
   t->LODblend = FXFALSE;

   return t;
}

/**********************************************************************/
/**** NEW TEXTURE IMAGE FUNCTIONS                                  ****/
/**********************************************************************/

#define TX_DITHER_NONE                                  0x00000000

static const struct gl_texture_format *
tdfxChooseTextureFormat( GLcontext *ctx, GLint internalFormat,
			 GLenum srcFormat, GLenum srcType )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   const GLboolean allow32bpt = TDFX_IS_NAPALM(tmesa);

   switch ( internalFormat ) {
   case GL_ALPHA:
   case GL_ALPHA4:
   case GL_ALPHA8:
   case GL_ALPHA12:
   case GL_ALPHA16:
      return &_mesa_texformat_a8;
   case 1:
   case GL_LUMINANCE:
   case GL_LUMINANCE4:
   case GL_LUMINANCE8:
   case GL_LUMINANCE12:
   case GL_LUMINANCE16:
      return &_mesa_texformat_l8;
   case 2:
   case GL_LUMINANCE_ALPHA:
   case GL_LUMINANCE4_ALPHA4:
   case GL_LUMINANCE6_ALPHA2:
   case GL_LUMINANCE8_ALPHA8:
   case GL_LUMINANCE12_ALPHA4:
   case GL_LUMINANCE12_ALPHA12:
   case GL_LUMINANCE16_ALPHA16:
      return &_mesa_texformat_al88;
   case GL_INTENSITY:
   case GL_INTENSITY4:
   case GL_INTENSITY8:
   case GL_INTENSITY12:
   case GL_INTENSITY16:
      return &_mesa_texformat_i8;
   case GL_R3_G3_B2:
   case GL_RGB4:
   case GL_RGB5:
      return &_mesa_texformat_rgb565;
   case 3:
   case GL_RGB:
   case GL_RGB8:
   case GL_RGB10:
   case GL_RGB12:
   case GL_RGB16:
      return (allow32bpt) ? &_mesa_texformat_argb8888
	 : &_mesa_texformat_rgb565;
      break;
   case GL_RGBA2:
   case GL_RGBA4:
      return &_mesa_texformat_argb4444;
   case 4:
   case GL_RGBA:
   case GL_RGBA8:
   case GL_RGB10_A2:
   case GL_RGBA12:
   case GL_RGBA16:
      return allow32bpt ? &_mesa_texformat_argb8888
	 : &_mesa_texformat_argb4444;
   case GL_RGB5_A1:
      return &_mesa_texformat_argb1555;
   case GL_COLOR_INDEX:
   case GL_COLOR_INDEX1_EXT:
   case GL_COLOR_INDEX2_EXT:
   case GL_COLOR_INDEX4_EXT:
   case GL_COLOR_INDEX8_EXT:
   case GL_COLOR_INDEX12_EXT:
   case GL_COLOR_INDEX16_EXT:
      return &_mesa_texformat_ci8;
   default:
      _mesa_problem(ctx, "unexpected format in tdfxDDChooseTextureFormat");
      return NULL;
   }
}


/*
 * Return the Glide format for the given mesa texture format.
 */
static GrTextureFormat_t
tdfxGlideFormat(GLint mesaFormat)
{
   switch (mesaFormat) {
   case MESA_FORMAT_I8:
      return GR_TEXFMT_ALPHA_8;
   case MESA_FORMAT_A8:
      return GR_TEXFMT_ALPHA_8;
   case MESA_FORMAT_L8:
      return GR_TEXFMT_INTENSITY_8;
   case MESA_FORMAT_CI8:
      return GR_TEXFMT_P_8;
   case MESA_FORMAT_AL88:
      return GR_TEXFMT_ALPHA_INTENSITY_88;
   case MESA_FORMAT_RGB565:
      return GR_TEXFMT_RGB_565;
   case MESA_FORMAT_ARGB4444:
      return GR_TEXFMT_ARGB_4444;
   case MESA_FORMAT_ARGB1555:
      return GR_TEXFMT_ARGB_1555;
   case MESA_FORMAT_ARGB8888:
      return GR_TEXFMT_ARGB_8888;
   default:
      _mesa_problem(NULL, "Unexpected format in fxGlideFormat");
      return 0;
   }
}


/* Texel-fetch functions for software texturing and glGetTexImage().
 * We should have been able to use some "standard" fetch functions (which
 * may get defined in texutil.c) but we have to account for scaled texture
 * images on tdfx hardware (the 8:1 aspect ratio limit).
 * Hence, we need special functions here.
 */

static void
fetch_intensity8( const struct gl_texture_image *texImage,
		  GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLubyte *texel;

   i = i * img->wScale;
   j = j * img->hScale;

   texel = ((GLubyte *) texImage->Data) + j * img->width + i;
   rgba[RCOMP] = *texel;
   rgba[GCOMP] = *texel;
   rgba[BCOMP] = *texel;
   rgba[ACOMP] = *texel;
}

static void
fetch_luminance8( const struct gl_texture_image *texImage,
		  GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLubyte *texel;

   i = i * img->wScale;
   j = j * img->hScale;

   texel = ((GLubyte *) texImage->Data) + j * img->width + i;
   rgba[RCOMP] = *texel;
   rgba[GCOMP] = *texel;
   rgba[BCOMP] = *texel;
   rgba[ACOMP] = 255;
}

static void
fetch_alpha8( const struct gl_texture_image *texImage,
	      GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLubyte *texel;

   i = i * img->wScale;
   j = j * img->hScale;
   i = i * img->width / texImage->Width;
   j = j * img->height / texImage->Height;

   texel = ((GLubyte *) texImage->Data) + j * img->width + i;
   rgba[RCOMP] = 255;
   rgba[GCOMP] = 255;
   rgba[BCOMP] = 255;
   rgba[ACOMP] = *texel;
}

static void
fetch_index8( const struct gl_texture_image *texImage,
	      GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   (void) img;
   /* XXX todo */
}

static void
fetch_luminance8_alpha8( const struct gl_texture_image *texImage,
			 GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLubyte *texel;

   i = i * img->wScale;
   j = j * img->hScale;

   texel = ((GLubyte *) texImage->Data) + (j * img->width + i) * 2;
   rgba[RCOMP] = texel[0];
   rgba[GCOMP] = texel[0];
   rgba[BCOMP] = texel[0];
   rgba[ACOMP] = texel[1];
}

static void
fetch_rgb565( const struct gl_texture_image *texImage,
	      GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLushort *texel;

   i = i * img->wScale;
   j = j * img->hScale;

   texel = ((GLushort *) texImage->Data) + j * img->width + i;
   rgba[RCOMP] = (((*texel) >> 11) & 0x1f) * 255 / 0x1f;
   rgba[GCOMP] = (((*texel) >>  5) & 0x3f) * 255 / 0x3f;
   rgba[BCOMP] = (((*texel) >>  0) & 0x1f) * 255 / 0x1f;
   rgba[ACOMP] = 255;
}

static void
fetch_argb4444( const struct gl_texture_image *texImage,
		GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLushort *texel;

   i = i * img->wScale;
   j = j * img->hScale;

   texel = ((GLushort *) texImage->Data) + j * img->width + i;
   rgba[RCOMP] = (((*texel) >> 12) & 0xf) * 255 / 0xf;
   rgba[GCOMP] = (((*texel) >>  8) & 0xf) * 255 / 0xf;
   rgba[BCOMP] = (((*texel) >>  4) & 0xf) * 255 / 0xf;
   rgba[ACOMP] = (((*texel) >>  0) & 0xf) * 255 / 0xf;
}

static void
fetch_argb1555( const struct gl_texture_image *texImage,
		GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLushort *texel;

   i = i * img->wScale;
   j = j * img->hScale;

   texel = ((GLushort *) texImage->Data) + j * img->width + i;
   rgba[RCOMP] = (((*texel) >> 11) & 0x1f) * 255 / 0x1f;
   rgba[GCOMP] = (((*texel) >>  6) & 0x1f) * 255 / 0x1f;
   rgba[BCOMP] = (((*texel) >>  1) & 0x1f) * 255 / 0x1f;
   rgba[ACOMP] = (((*texel) >>  0) & 0x01) * 255;
}

static void
fetch_argb8888( const struct gl_texture_image *texImage,
		GLint i, GLint j, GLint k, GLvoid *texelOut )
{
   GLchan *rgba = (GLchan *) texelOut;
   const tdfxTexImagePtr img = TDFX_TEXIMAGE_DATA(texImage);
   const GLuint *texel;

   i = i * img->wScale;
   j = j * img->hScale;

   texel = ((GLuint *) texImage->Data) + j * img->width + i;
   rgba[RCOMP] = (((*texel) >> 16) & 0xff);
   rgba[GCOMP] = (((*texel) >>  8) & 0xff);
   rgba[BCOMP] = (((*texel)      ) & 0xff);
   rgba[ACOMP] = (((*texel) >> 24) & 0xff);
}


static FetchTexelFunc
tdfxChooseFetchTexel( GLint mesaFormat )
{
   switch ( mesaFormat ) {
   case MESA_FORMAT_I8:
      return fetch_intensity8;
   case MESA_FORMAT_A8:
      return fetch_alpha8;
   case MESA_FORMAT_L8:
      return fetch_luminance8;
   case MESA_FORMAT_CI8:
      return fetch_index8;
   case MESA_FORMAT_AL88:
      return fetch_luminance8_alpha8;
   case MESA_FORMAT_RGB565:
      return fetch_rgb565;
   case MESA_FORMAT_ARGB4444:
      return fetch_argb4444;
   case MESA_FORMAT_ARGB1555:
      return fetch_argb1555;
   case MESA_FORMAT_ARGB8888:
      return fetch_argb8888;
   default:
      _mesa_problem( NULL, "Unexpected format in tdfxFetchFunction" );
      printf( "%d\n", mesaFormat );
      return NULL;
   }
}








static void
tdfxTexImage2D( GLcontext *ctx, GLenum target, GLint level,
		GLint internalFormat, GLint width, GLint height, GLint border,
		GLenum format, GLenum type, const GLvoid *pixels,
		const struct gl_pixelstore_attrib *packing,
		struct gl_texture_object *texObj,
		struct gl_texture_image *texImage )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   tdfxTexObjPtr t;
   tdfxTexImagePtr img;
   GLint texelBytes;

   /*
     printf("TexImage id=%d int 0x%x  format 0x%x  type 0x%x  %dx%d\n",
     texObj->Name, texImage->IntFormat, format, type,
     texImage->Width, texImage->Height);
   */

   t = TDFX_TEXTURE_DATA(texObj);
   if ( !t) {
      texObj->DriverData = tdfxAllocTexObjData(tmesa);
      if (!texObj->DriverData) {
	 _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
	 return;
      }
      t = TDFX_TEXTURE_DATA(texObj);
   }

   img = TDFX_TEXIMAGE_DATA(texImage);
   if ( !img ) {
      texImage->DriverData = CALLOC( sizeof(tdfxTexImage) );
      if (!texImage->DriverData) {
	 _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
	 return;
      }
      img = TDFX_TEXIMAGE_DATA(texImage);
   }

   /* Determine width and height scale factors for texture.
    * Remember, Glide is limited to 8:1 aspect ratios.
    */
   tdfxTexGetInfo(ctx,
		  texImage->Width, texImage->Height,
		  NULL,       /* lod level          */
		  NULL,       /* aspect ratio       */
		  NULL, NULL, /* sscale, tscale     */
		  &img->wScale, &img->hScale);

   /* rescaled size: */
   img->width = width * img->wScale;
   img->height = height * img->hScale;


   /* choose the texture format */
   assert( ctx->Driver.ChooseTextureFormat );
   texImage->TexFormat =
      (*ctx->Driver.ChooseTextureFormat)( ctx, internalFormat, format, type );
   assert( texImage->TexFormat );

   img->glideFormat = tdfxGlideFormat(texImage->TexFormat->MesaFormat);
   t->info.format = img->glideFormat;

   texImage->FetchTexel = tdfxChooseFetchTexel(texImage->TexFormat->MesaFormat);
   texelBytes = texImage->TexFormat->TexelBytes;

   if ( img->width != width || img->height != height ) {
      /* rescale the image to overcome 1:8 aspect limitation */
      GLvoid *tempImage;
      tempImage = MALLOC(width * height * texelBytes);
      if (!tempImage) {
	 _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
	 return;
      }
      /* unpack image, apply transfer ops and store in tempImage */
      _mesa_transfer_teximage(ctx, 2, texImage->Format,
			      texImage->TexFormat,
			      tempImage,
			      width, height, 1, 0, 0, 0,
			      width * texelBytes,
			      0, /* dstImageStride */
			      format, type, pixels, packing);
      assert(!texImage->Data);
      texImage->Data = MALLOC( img->width * img->height * texelBytes );
      if (!texImage->Data) {
	 _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
	 FREE(tempImage);
	 return;
      }
      _mesa_rescale_teximage2d(texelBytes,
			       img->width * texelBytes, /* dst stride */
			       width, height,
			       img->width, img->height,
			       tempImage /*src*/, texImage->Data /*dst*/ );
      FREE(tempImage);
   }
   else {
      /* no rescaling needed */
      assert(!texImage->Data);
      texImage->Data = MALLOC( img->width * img->height * texelBytes );
      if (!texImage->Data) {
	 _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexImage2D");
	 return;
      }
      /* unpack image, apply transfer ops and store in texImage->Data */
      _mesa_transfer_teximage(ctx, 2, texImage->Format,
                              texImage->TexFormat, texImage->Data,
                              width, height, 1, 0, 0, 0,
                              texImage->Width * texelBytes,
                              0, /* dstImageStride */
                              format, type, pixels, packing);
   }

   RevalidateTexture(ctx, texObj);

   t->reloadImages = GL_TRUE;
   tmesa->new_state |= TDFX_NEW_TEXTURE;
}

static void
tdfxTexSubImage2D( GLcontext *ctx, GLenum target, GLint level,
		   GLint xoffset, GLint yoffset,
		   GLsizei width, GLsizei height,
		   GLenum format, GLenum type,
		   const GLvoid *pixels,
		   const struct gl_pixelstore_attrib *packing,
		   struct gl_texture_object *texObj,
		   struct gl_texture_image *texImage )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   tdfxTexObjPtr t;
   tdfxTexImagePtr img;
   GLint texelBytes;

   if (!texObj->DriverData) {
      _mesa_problem(ctx, "problem in fxDDTexSubImage2D");
      return;
   }

   t = TDFX_TEXTURE_DATA(texObj);
   assert( t );
   img = TDFX_TEXIMAGE_DATA(texImage);
   assert( img );

   assert(texImage->Data);	/* must have an existing texture image! */
   assert(texImage->Format);

   texelBytes = texImage->TexFormat->TexelBytes;

   if ( img->wScale != 1 || img->hScale != 1) {
      /* need to rescale subimage to match mipmap level's rescale factors */
      const GLint newWidth = width * img->wScale;
      const GLint newHeight = height * img->hScale;
      GLvoid *scaledImage, *tempImage;
      GLubyte *destAddr;
      tempImage = MALLOC(width * height * texelBytes);
      if (!tempImage) {
	 _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexSubImage2D");
	 return;
      }

      _mesa_transfer_teximage(ctx, 2, texImage->Format,/* Tex int format */
			      texImage->TexFormat,     /* dest format */
			      (GLubyte *) tempImage,   /* dest */
			      width, height, 1,        /* subimage size */
			      0, 0, 0,                 /* subimage pos */
			      width * texelBytes,      /* dest row stride */
			      0,                       /* dst image stride */
			      format, type, pixels, packing);

      /* now rescale */
      scaledImage = MALLOC(newWidth * newHeight * texelBytes);
      if (!scaledImage) {
	 _mesa_error(ctx, GL_OUT_OF_MEMORY, "glTexSubImage2D");
	 FREE(tempImage);
	 return;
      }

      /* compute address of dest subimage within the overal tex image */
      destAddr = (GLubyte *) texImage->Data
	 + (yoffset * img->hScale * img->width
	    + xoffset * img->wScale) * texelBytes;

      _mesa_rescale_teximage2d(texelBytes,
			       img->width * texelBytes, /* dst stride */
			       width, height,
			       newWidth, newHeight,
			       tempImage, destAddr);

      FREE(tempImage);
      FREE(scaledImage);
   }
   else {
      /* no rescaling needed */
      _mesa_transfer_teximage(ctx, 2, texImage->Format,  /* Tex int format */
			      texImage->TexFormat,       /* dest format */
			      (GLubyte *) texImage->Data,/* dest */
			      width, height, 1,          /* subimage size */
			      xoffset, yoffset, 0,       /* subimage pos */
			      img->width * texelBytes, /* dest row stride */
			      0,                       /* dst image stride */
			      format, type, pixels, packing);
   }

   t->reloadImages = GL_TRUE; /* signal the image needs to be reloaded */
   tmesa->new_state |= TDFX_NEW_TEXTURE;  /* XXX this might be a bit much */
}



static GLboolean
tdfxTestProxyTexImage( GLcontext *ctx, GLenum target,
		       GLint level, GLint internalFormat,
		       GLenum format, GLenum type,
		       GLint width, GLint height,
		       GLint depth, GLint border )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   struct gl_shared_state *ss = tmesa->glCtx->Shared;
   tdfxSharedStatePtr tss = (tdfxSharedStatePtr) ss->DriverData;

   switch (target) {
   case GL_PROXY_TEXTURE_1D:
      return GL_TRUE;  /* software rendering */
   case GL_PROXY_TEXTURE_2D:
   {
      struct gl_texture_object *texObj;
      tdfxTexObjPtr t;
      int memNeeded;

      texObj = ctx->Texture.Proxy2D;
      if (!texObj->DriverData)
	 texObj->DriverData = tdfxAllocTexObjData(tmesa);
      t = TDFX_TEXTURE_DATA(texObj);

      /* assign the parameters to test against */
      texObj->Image[level]->Width = width;
      texObj->Image[level]->Height = height;
      texObj->Image[level]->Border = border;
#if 0
      texObj->Image[level]->IntFormat = internalFormat;
#endif
      if (level == 0) {
	 /* don't use mipmap levels > 0 */
	 texObj->MinFilter = texObj->MagFilter = GL_NEAREST;
      }
      else {
	 /* test with all mipmap levels */
	 texObj->MinFilter = GL_LINEAR_MIPMAP_LINEAR;
	 texObj->MagFilter = GL_NEAREST;
      }
      RevalidateTexture(ctx, texObj);

      /*
	printf("small lodlog2 0x%x\n", t->info.smallLodLog2);
	printf("large lodlog2 0x%x\n", t->info.largeLodLog2);
	printf("aspect ratio 0x%x\n", t->info.aspectRatioLog2);
	printf("glide format 0x%x\n", t->info.format);
	printf("data %p\n", t->info.data);
	printf("lodblend %d\n", (int) t->LODblend);
      */

      LOCK_HARDWARE( tmesa );

      /* determine where texture will reside */
      if ( t->LODblend && !tss->umaTexMemory ) {
	 /* XXX GR_MIPMAPLEVELMASK_BOTH might not be right, but works */
	 memNeeded = grTexTextureMemRequired( GR_MIPMAPLEVELMASK_BOTH,
					      &(t->info) );
      }
      else {
	 /* XXX GR_MIPMAPLEVELMASK_BOTH might not be right, but works */
	 memNeeded = grTexTextureMemRequired( GR_MIPMAPLEVELMASK_BOTH,
					      &(t->info) );
      }

      UNLOCK_HARDWARE( tmesa );
      /*
	printf("Proxy test %d > %d\n", memNeeded, tss->totalTexMem[0]);
      */
      if (memNeeded > tss->totalTexMem[0])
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




static void
tdfxTexEnv( GLcontext *ctx, GLenum target,
	    GLenum pname, const GLfloat *param )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   if ( TDFX_DEBUG & DEBUG_VERBOSE_API ) {
      if (param)
	 fprintf(stderr, "fxmesa: texenv(%x,%x)\n", pname,
		 (GLint) (*param));
      else
	 fprintf(stderr, "fxmesa: texenv(%x)\n", pname);
   }

   tmesa->new_state |= TDFX_NEW_TEXTURE;
}

static void
tdfxTexParameter( GLcontext *ctx, GLenum target,
		  struct gl_texture_object *texObj,
		  GLenum pname, const GLfloat *params )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GLenum param = (GLenum) (GLint) params[0];
   tdfxTexObjPtr t;

   if (MESA_VERBOSE & VERBOSE_DRIVER) {
      fprintf(stderr, "fxmesa: fxDDTexParam(%d,%p,%x,%x)\n", texObj->Name,
	      texObj->DriverData, pname, param);
   }

   if (target != GL_TEXTURE_2D)
      return;

   if (!texObj->DriverData)
      texObj->DriverData = tdfxAllocTexObjData(tmesa);

   t = TDFX_TEXTURE_DATA(texObj);

   switch (pname) {
   case GL_TEXTURE_MIN_FILTER:
      switch (param) {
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
	 if (TDFX_IS_NAPALM(tmesa)) {
	    if ( ctx->Const.MaxTextureUnits > 1 ) {
	       t->mmMode = GR_MIPMAP_NEAREST;
	       t->LODblend = FXTRUE;
	    }
	    else {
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
	 if (TDFX_IS_NAPALM(tmesa)) {
	    if ( ctx->Const.MaxTextureUnits > 1 ) {
	       t->mmMode = GR_MIPMAP_NEAREST;
	       t->LODblend = FXTRUE;
	    }
	    else {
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
      RevalidateTexture(ctx, texObj);
      tmesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_MAG_FILTER:
      switch (param) {
      case GL_NEAREST:
	 t->magFilt = GR_TEXTUREFILTER_POINT_SAMPLED;
	 break;
      case GL_LINEAR:
	 t->magFilt = GR_TEXTUREFILTER_BILINEAR;
	 break;
      default:
	 break;
      }
      tmesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_WRAP_S:
      switch (param) {
      case GL_CLAMP:
	 t->sClamp = GR_TEXTURECLAMP_CLAMP;
	 break;
      case GL_REPEAT:
	 t->sClamp = GR_TEXTURECLAMP_WRAP;
	 break;
      default:
	 break;
      }
      tmesa->new_state |= TDFX_NEW_TEXTURE;
      break;

   case GL_TEXTURE_WRAP_T:
      switch (param) {
      case GL_CLAMP:
	 t->tClamp = GR_TEXTURECLAMP_CLAMP;
	 break;
      case GL_REPEAT:
	 t->tClamp = GR_TEXTURECLAMP_WRAP;
	 break;
      default:
	 break;
      }
      tmesa->new_state |= TDFX_NEW_TEXTURE;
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
   case GL_TEXTURE_BASE_LEVEL:
      RevalidateTexture(ctx, texObj);
      break;
   case GL_TEXTURE_MAX_LEVEL:
      RevalidateTexture(ctx, texObj);
      break;

   default:
      break;
   }
}






static void
tdfxBindTexture( GLcontext *ctx, GLenum target,
		 struct gl_texture_object *texObj )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   tdfxTexObjPtr t;

   if ( target != GL_TEXTURE_2D )
      return;

   if ( !texObj->DriverData ) {
      texObj->DriverData = tdfxAllocTexObjData( tmesa );
   }

   t = TDFX_TEXTURE_DATA( texObj );
   t->lastTimeUsed = tmesa->texBindNumber++;

   tmesa->new_state |= TDFX_NEW_TEXTURE;
}


/*
 * Called via glDeleteTextures to delete a texture object.
 * Here, we delete the Glide data associated with the texture.
 */
static void
tdfxDeleteTexture( GLcontext *ctx, struct gl_texture_object *texObj )
{
   if ( ctx && ctx->DriverCtx ) {
      tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
      tdfxTMFreeTexture( tmesa, texObj );
      tmesa->new_state |= TDFX_NEW_TEXTURE;
   }
}


/*
 * Return true if texture is resident, false otherwise.
 */
static GLboolean
tdfxIsTextureResident( GLcontext *ctx, struct gl_texture_object *texObj )
{
   tdfxTexObjPtr t = TDFX_TEXTURE_DATA(texObj);
   return ( t && t->isInTM );
}



/*
 * Convert a gl_color_table texture palette to Glide's format.
 */
static void
convert_palette( FxU32 data[256], const struct gl_color_table *table )
{
   const GLubyte *tableUB = (const GLubyte *) table->Table;
   GLint width = table->Size;
   FxU32 r, g, b, a;
   GLint i;

   ASSERT(table->TableType == GL_UNSIGNED_BYTE);

   switch ( table->Format ) {
   case GL_INTENSITY:
      for (i = 0; i < width; i++) {
	 r = tableUB[i];
	 g = tableUB[i];
	 b = tableUB[i];
	 a = tableUB[i];
	 data[i] = (a << 24) | (r << 16) | (g << 8) | b;
      }
      break;
   case GL_LUMINANCE:
      for (i = 0; i < width; i++) {
	 r = tableUB[i];
	 g = tableUB[i];
	 b = tableUB[i];
	 a = 255;
	 data[i] = (a << 24) | (r << 16) | (g << 8) | b;
      }
      break;
   case GL_ALPHA:
      for (i = 0; i < width; i++) {
	 r = g = b = 255;
	 a = tableUB[i];
	 data[i] = (a << 24) | (r << 16) | (g << 8) | b;
      }
      break;
   case GL_LUMINANCE_ALPHA:
      for (i = 0; i < width; i++) {
	 r = g = b = tableUB[i * 2 + 0];
	 a = tableUB[i * 2 + 1];
	 data[i] = (a << 24) | (r << 16) | (g << 8) | b;
      }
      break;
   case GL_RGB:
      for (i = 0; i < width; i++) {
	 r = tableUB[i * 3 + 0];
	 g = tableUB[i * 3 + 1];
	 b = tableUB[i * 3 + 2];
	 a = 255;
	 data[i] = (a << 24) | (r << 16) | (g << 8) | b;
      }
      break;
   case GL_RGBA:
      for (i = 0; i < width; i++) {
	 r = tableUB[i * 4 + 0];
	 g = tableUB[i * 4 + 1];
	 b = tableUB[i * 4 + 2];
	 a = tableUB[i * 4 + 3];
	 data[i] = (a << 24) | (r << 16) | (g << 8) | b;
      }
      break;
   }
}



static void
tdfxTexturePalette( GLcontext *ctx, struct gl_texture_object *texObj )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   if (texObj) {
      /* per-texture palette */
      tdfxTexObjPtr t;
      if (!texObj->DriverData)
	 texObj->DriverData = tdfxAllocTexObjData(tmesa);
      t = TDFX_TEXTURE_DATA(texObj);
      convert_palette(t->palette.data, &texObj->Palette);
      /*tdfxTexInvalidate(ctx, texObj);*/
   }
   else {
      /* global texture palette */
      convert_palette(tmesa->glbPalette.data, &ctx->Texture.Palette);
   }
   tmesa->new_state |= TDFX_NEW_TEXTURE; /* XXX too heavy-handed */
}
