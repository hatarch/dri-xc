
/*
 * Mesa 3-D graphics library
 * Version:  3.4
 *
 * Copyright (C) 1999-2000  Brian Paul   All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * BRIAN PAUL BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
 * AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Author:
 *    Gareth Hughes <gareth@valinux.com>
 */

#ifdef PC_HEADER
#include "all.h"
#else
#include "glheader.h"
#include "context.h"
#include "image.h"
#include "mem.h"
#include "texformat.h"
#include "texutil.h"
#include "types.h"
#endif

#define DBG 0


struct gl_texture_convert {
   GLint xoffset, yoffset;		/* TexSubImage only */
   GLint width, height;
   GLint pitch;				/* TexSubImage only */

   GLenum format, type;

   const struct gl_pixelstore_attrib *packing;

   const GLvoid *srcImage;
   GLvoid *dstImage;

   GLint index;
};

typedef GLboolean (*convert_func)( struct gl_texture_convert *convert );

#define CONVERT_PACKING_BIT	0x1



/* ================================================================
 * RGBA8888 textures:
 */

#define DST_TYPE		GLuint
#define DST_TEXEL_BYTES		4
#define DST_DWORD_SHIFT		0

#define CONVERT_TEXEL( src )						\
		PACK_COLOR_8888( src[0], src[1], src[2], src[4] )

#define CONVERT_DIRECT

#define SRC_TEXEL_BYTES		4

#define TAG(x) x##_rgba8888_direct
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_8888( src[0], src[1], src[2], 0xff )

#define CONVERT_TEXEL_DWORD( src )	CONVERT_TEXEL( src )

#define SRC_TEXEL_BYTES		3

#define TAG(x) x##_rgb888_to_rgba8888
#include "texutil_tmp.h"


#define FUNC( name )							\
static GLboolean name##_rgba8888( struct gl_texture_convert *convert )	\
{									\
   convert_func *tab;							\
   GLint index = convert->index;					\
									\
   if ( convert->format == GL_RGBA &&					\
	( convert->type == GL_UNSIGNED_BYTE ||				\
	  convert->type == GL_UNSIGNED_INT_8_8_8_8 ) )			\
   {									\
      tab = name##_tab_rgba8888_direct;					\
   }									\
   else if ( convert->format == GL_RGB &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_rgb888_to_rgba8888;				\
   }									\
   else									\
   {									\
      /* Can't handle this source format/type combination */		\
      return GL_FALSE;							\
   }									\
									\
   return tab[index]( convert );					\
}

FUNC( convert_teximage )
FUNC( convert_texsubimage )

#undef FUNC



/* ================================================================
 * ARGB8888 textures:
 */

#define DST_TYPE		GLuint
#define DST_TEXEL_BYTES		4
#define DST_DWORD_SHIFT		0

#define CONVERT_TEXEL( src )						\
		PACK_COLOR_8888( src[3], src[0], src[1], src[2] )

#define CONVERT_DIRECT

#define SRC_TEXEL_BYTES		4

#define TAG(x) x##_argb8888_direct
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_8888( src[3], src[0], src[1], src[2] )

#define CONVERT_TEXEL_DWORD( src )	CONVERT_TEXEL( src )

#define SRC_TEXEL_BYTES		4

#define TAG(x) x##_rgba8888_to_argb8888
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_8888( 0xff, src[0], src[1], src[2] )

#define CONVERT_TEXEL_DWORD( src )	CONVERT_TEXEL( src )

#define SRC_TEXEL_BYTES		3

#define TAG(x) x##_rgb888_to_argb8888
#include "texutil_tmp.h"


#define FUNC( name )							\
static GLboolean name##_argb8888( struct gl_texture_convert *convert )	\
{									\
   convert_func *tab;							\
   GLint index = convert->index;					\
									\
   if ( convert->format == GL_BGRA &&					\
	convert->type == GL_UNSIGNED_INT_8_8_8_8_REV )			\
   {									\
      tab = name##_tab_argb8888_direct;					\
   }									\
   else if ( convert->format == GL_RGBA &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_rgba8888_to_argb8888;				\
   }									\
   else if ( convert->format == GL_RGB &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_rgb888_to_argb8888;				\
   }									\
   else									\
   {									\
      /* Can't handle this source format/type combination */		\
      return GL_FALSE;							\
   }									\
									\
   return tab[index]( convert );					\
}

FUNC( convert_teximage )
FUNC( convert_texsubimage )

#undef FUNC



/* ================================================================
 * RGB888 textures:
 */

static GLboolean
convert_teximage_rgb888( struct gl_texture_convert *convert )
{
   /* This is a placeholder for now...
    */
   return GL_FALSE;
}

static GLboolean
convert_texsubimage_rgb888( struct gl_texture_convert *convert )
{
   /* This is a placeholder for now...
    */
   return GL_FALSE;
}



/* ================================================================
 * RGB565 textures:
 */

#define DST_TYPE		GLushort
#define DST_TEXEL_BYTES		2
#define DST_DWORD_SHIFT		1

#define CONVERT_TEXEL( src )						\
		PACK_COLOR_565( src[0], src[1], src[2] )

#define CONVERT_DIRECT

#define SRC_TEXEL_BYTES		2

#define TAG(x) x##_rgb565_direct
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_565( src[0], src[1], src[2] )

#define CONVERT_TEXEL_DWORD( src )					\
		((PACK_COLOR_565( src[0], src[1], src[2] )) |		\
		 (PACK_COLOR_565( src[3], src[4], src[5] ) << 16))

#define SRC_TEXEL_BYTES		3

#define TAG(x) x##_rgb888_to_rgb565
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_565( src[0], src[1], src[2] )

#define CONVERT_TEXEL_DWORD( src )					\
		((PACK_COLOR_565( src[0], src[1], src[2] )) |		\
		 (PACK_COLOR_565( src[4], src[5], src[6] ) << 16))

#define SRC_TEXEL_BYTES		4

#define TAG(x) x##_rgba8888_to_rgb565
#include "texutil_tmp.h"


#define FUNC( name )							\
static GLboolean name##_rgb565( struct gl_texture_convert *convert )	\
{									\
   convert_func *tab;							\
   GLint index = convert->index;					\
									\
   if ( convert->format == GL_RGB &&					\
	convert->type == GL_UNSIGNED_SHORT_5_6_5 )			\
   {									\
      tab = name##_tab_rgb565_direct;					\
   }									\
   else if ( convert->format == GL_RGB &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_rgb888_to_rgb565;				\
   }									\
   else if ( convert->format == GL_RGBA &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_rgba8888_to_rgb565;				\
   }									\
   else									\
   {									\
      /* Can't handle this source format/type combination */		\
      return GL_FALSE;							\
   }									\
									\
   return tab[index]( convert );					\
}

FUNC( convert_teximage )
FUNC( convert_texsubimage )

#undef FUNC



/* ================================================================
 * ARGB4444 textures:
 */

#define DST_TYPE		GLushort
#define DST_TEXEL_BYTES		2
#define DST_DWORD_SHIFT		1

#define CONVERT_TEXEL( src )						\
		PACK_COLOR_4444( src[3], src[0], src[1], src[2] )

#define CONVERT_DIRECT

#define SRC_TEXEL_BYTES		2

#define TAG(x) x##_argb4444_direct
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_4444( src[3], src[0], src[1], src[2] )

#define CONVERT_TEXEL_DWORD( src )					\
		((PACK_COLOR_4444( src[3], src[0], src[1], src[2] )) |	\
		 (PACK_COLOR_4444( src[7], src[4], src[5], src[6] ) << 16))

#define SRC_TEXEL_BYTES		4

#define TAG(x) x##_rgba8888_to_argb4444
#include "texutil_tmp.h"


#define FUNC( name )							\
static GLboolean name##_argb4444( struct gl_texture_convert *convert )	\
{									\
   convert_func *tab;							\
   GLint index = convert->index;					\
									\
   if ( convert->format == GL_BGRA &&					\
	convert->type == GL_UNSIGNED_SHORT_4_4_4_4_REV )		\
   {									\
      tab = name##_tab_argb4444_direct;					\
   }									\
   else if ( convert->format == GL_RGBA &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_rgba8888_to_argb4444;				\
   }									\
   else									\
   {									\
      /* Can't handle this source format/type combination */		\
      return GL_FALSE;							\
   }									\
									\
   return tab[index]( convert );					\
}

FUNC( convert_teximage )
FUNC( convert_texsubimage )

#undef FUNC



/* ================================================================
 * ARGB1555 textures:
 */

#define DST_TYPE		GLushort
#define DST_TEXEL_BYTES		2
#define DST_DWORD_SHIFT		1

#define CONVERT_TEXEL( src )						\
		PACK_COLOR_1555( src[3], src[0], src[1], src[2] )

#define CONVERT_DIRECT

#define SRC_TEXEL_BYTES		2

#define TAG(x) x##_argb1555_direct
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_1555( src[3], src[0], src[1], src[2] )

#define CONVERT_TEXEL_DWORD( src )					\
		((PACK_COLOR_1555( src[3], src[0], src[1], src[2] )) |	\
		 (PACK_COLOR_1555( src[7], src[4], src[5], src[6] ) << 16))

#define SRC_TEXEL_BYTES		4

#define TAG(x) x##_rgba8888_to_argb1555
#include "texutil_tmp.h"


#define FUNC( name )							\
static GLboolean name##_argb1555( struct gl_texture_convert *convert )	\
{									\
   convert_func *tab;							\
   GLint index = convert->index;					\
									\
   if ( convert->format == GL_BGRA &&					\
	convert->type == GL_UNSIGNED_SHORT_1_5_5_5_REV )		\
   {									\
      tab = name##_tab_argb1555_direct;					\
   }									\
   else if ( convert->format == GL_RGBA &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_rgba8888_to_argb1555;				\
   }									\
   else									\
   {									\
      /* Can't handle this source format/type combination */		\
      return GL_FALSE;							\
   }									\
									\
   return tab[index]( convert );					\
}

FUNC( convert_teximage )
FUNC( convert_texsubimage )

#undef FUNC



/* ================================================================
 * AL88 textures:
 */

#define DST_TYPE		GLushort
#define DST_TEXEL_BYTES		2
#define DST_DWORD_SHIFT		1

#define CONVERT_TEXEL( src )						\
		PACK_COLOR_88( src[0], src[1] )

#define CONVERT_DIRECT

#define SRC_TEXEL_BYTES		2

#define TAG(x) x##_al88_direct
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_88( 0x00, src[0] )

#define CONVERT_TEXEL_DWORD( src )					\
		((PACK_COLOR_88( 0x00, src[0] )) |			\
		 (PACK_COLOR_88( 0x00, src[1] ) << 16))

#define SRC_TEXEL_BYTES		1

#define TAG(x) x##_a8_to_al88
#define PRESERVE_DST_TYPE
#include "texutil_tmp.h"


#define CONVERT_TEXEL( src )						\
		PACK_COLOR_88( src[0], 0xff )

#define CONVERT_TEXEL_DWORD( src )					\
		((PACK_COLOR_88( src[0], 0xff )) |			\
		 (PACK_COLOR_88( src[1], 0xff ) << 16))

#define SRC_TEXEL_BYTES		1

#define TAG(x) x##_l8_to_al88
#include "texutil_tmp.h"


#define FUNC( name )							\
static GLboolean name##_al88( struct gl_texture_convert *convert )	\
{									\
   convert_func *tab;							\
   GLint index = convert->index;					\
									\
   if ( convert->format == GL_LUMINANCE_ALPHA &&			\
	convert->type == GL_UNSIGNED_BYTE )				\
   {									\
      tab = name##_tab_al88_direct;					\
   }									\
   else if ( convert->format == GL_ALPHA &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_a8_to_al88;					\
   }									\
   else if ( convert->format == GL_LUMINANCE &&				\
	     convert->type == GL_UNSIGNED_BYTE )			\
   {									\
      tab = name##_tab_l8_to_al88;					\
   }									\
   else									\
   {									\
      /* Can't handle this source format/type combination */		\
      return GL_FALSE;							\
   }									\
									\
   return tab[index]( convert );					\
}

FUNC( convert_teximage )
FUNC( convert_texsubimage )

#undef FUNC



/* ================================================================
 * RGB332 textures:
 */

static GLboolean
convert_teximage_rgb332( struct gl_texture_convert *convert )
{
   /* This is a placeholder for now...
    */
   return GL_FALSE;
}

static GLboolean
convert_texsubimage_rgb332( struct gl_texture_convert *convert )
{
   /* This is a placeholder for now...
    */
   return GL_FALSE;
}



/* ================================================================
 * CI8 (and all other single-byte texel) textures:
 */

#define DST_TYPE		GLubyte
#define DST_TEXEL_BYTES		1
#define DST_DWORD_SHIFT		2

#define CONVERT_TEXEL( src )		src[0]

#define CONVERT_DIRECT

#define SRC_TEXEL_BYTES		1

#define TAG(x) x##_ci8_direct
#include "texutil_tmp.h"


#define FUNC( name )							\
static GLboolean name##_ci8( struct gl_texture_convert *convert )	\
{									\
   convert_func *tab;							\
   GLint index = convert->index;					\
									\
   if ( ( convert->format == GL_ALPHA ||				\
	  convert->format == GL_LUMINANCE ||				\
	  convert->format == GL_INTENSITY ||				\
	  convert->format == GL_COLOR_INDEX ) &&			\
	convert->type == GL_UNSIGNED_BYTE )				\
   {									\
      tab = name##_tab_ci8_direct;					\
   }									\
   else									\
   {									\
      /* Can't handle this source format/type combination */		\
      return GL_FALSE;							\
   }									\
									\
   return tab[index]( convert );					\
}

FUNC( convert_teximage )
FUNC( convert_texsubimage )

#undef FUNC




static convert_func gl_convert_teximage_tab[] = {
   convert_teximage_rgba8888,
   convert_teximage_argb8888,
   convert_teximage_rgb888,
   convert_teximage_rgb565,
   convert_teximage_argb4444,
   convert_teximage_argb1555,
   convert_teximage_al88,
   convert_teximage_rgb332,
   convert_teximage_ci8,		/* These are all the same... */
   convert_teximage_ci8,
   convert_teximage_ci8,
   convert_teximage_ci8,
};

static convert_func gl_convert_texsubimage_tab[] = {
   convert_texsubimage_rgba8888,
   convert_texsubimage_argb8888,
   convert_texsubimage_rgb888,
   convert_texsubimage_rgb565,
   convert_texsubimage_argb4444,
   convert_texsubimage_argb1555,
   convert_texsubimage_al88,
   convert_texsubimage_rgb332,
   convert_texsubimage_ci8,		/* These are all the same... */
   convert_texsubimage_ci8,
   convert_texsubimage_ci8,
   convert_texsubimage_ci8,
};


/* See if we need to care about the pixel store attributes when we're
 * converting the texture image.  This should be stored as
 * packing->_SomeBoolean and updated when the values change, to avoid
 * testing every time...
 */
static GLboolean
convert_needs_packing( const struct gl_pixelstore_attrib *packing,
		       GLenum format, GLenum type )
{
   if ( ( packing->Alignment == 1 ||
	  ( packing->Alignment == 4 &&	/* Pick up the common Q3 case... */
	    format == GL_RGBA && type == GL_UNSIGNED_BYTE ) ) &&
	packing->RowLength == 0 &&
	packing->SkipPixels == 0 &&
	packing->SkipRows == 0 &&
	packing->ImageHeight == 0 &&
	packing->SkipImages == 0 &&
	packing->SwapBytes == GL_FALSE &&
	packing->LsbFirst == GL_FALSE ) {
      return GL_FALSE;
   } else {
      if ( DBG ) {
	 fprintf( stderr, "convert needs packing:\n" );
	 fprintf( stderr, "     Alignment = %d\n", packing->Alignment );
	 fprintf( stderr, "     RowLength = %d\n", packing->RowLength );
	 fprintf( stderr, "    SkipPixels = %d\n", packing->SkipPixels );
	 fprintf( stderr, "      SkipRows = %d\n", packing->SkipRows );
	 fprintf( stderr, "   ImageHeight = %d\n", packing->ImageHeight );
	 fprintf( stderr, "    SkipImages = %d\n", packing->SkipImages );
	 fprintf( stderr, "     SwapBytes = %d\n", packing->SwapBytes );
	 fprintf( stderr, "      LsbFirst = %d\n", packing->LsbFirst );
      }
      return GL_TRUE;
   }
}


GLboolean
_mesa_convert_teximage( GLint mesaFormat,
			GLint width, GLint height,
			GLenum format, GLenum type,
			const struct gl_pixelstore_attrib *packing,
			const GLvoid *srcImage, GLvoid *dstImage )
{
   struct gl_texture_convert convert;

   ASSERT( packing );
   ASSERT( srcImage );
   ASSERT( dstImage );

   ASSERT( mesaFormat >= MESA_FORMAT_RGBA8888 );
   ASSERT( mesaFormat <= MESA_FORMAT_CI8 );

   /* Make it easier to pass all the parameters around.
    */
   convert.width = width;
   convert.height = height;
   convert.format = format;
   convert.type = type;
   convert.packing = packing;
   convert.srcImage = srcImage;
   convert.dstImage = dstImage;

   convert.index = 0;

   if ( convert_needs_packing( packing, format, type ) )
      convert.index |= CONVERT_PACKING_BIT;

   return gl_convert_teximage_tab[mesaFormat]( &convert );
}


GLboolean
_mesa_convert_texsubimage( GLint mesaFormat,
			   GLint xoffset, GLint yoffset,
			   GLint width, GLint height, GLint pitch,
			   GLenum format, GLenum type,
			   const struct gl_pixelstore_attrib *packing,
			   const GLvoid *srcImage, GLvoid *dstImage )
{
   struct gl_texture_convert convert;

   ASSERT( packing );
   ASSERT( srcImage );
   ASSERT( dstImage );

   ASSERT( mesaFormat >= MESA_FORMAT_RGBA8888 );
   ASSERT( mesaFormat <= MESA_FORMAT_CI8 );

   /* Make it easier to pass all the parameters around.
    */
   convert.xoffset = xoffset;
   convert.yoffset = yoffset;
   convert.width = width;
   convert.height = height;
   convert.pitch = pitch;
   convert.format = format;
   convert.type = type;
   convert.packing = packing;
   convert.srcImage = srcImage;
   convert.dstImage = dstImage;

   convert.index = 0;

   if ( convert_needs_packing( packing, format, type ) )
      convert.index |= CONVERT_PACKING_BIT;

   return gl_convert_texsubimage_tab[mesaFormat]( &convert );
}



#if 0
/*
 * Used to convert 16-bit texels into GLubyte color components.
 */
static GLubyte R5G6B5toRed[0xffff];
static GLubyte R5G6B5toGreen[0xffff];
static GLubyte R5G6B5toBlue[0xffff];

static GLubyte A4R4G4B4toRed[0xffff];
static GLubyte A4R4G4B4toGreen[0xffff];
static GLubyte A4R4G4B4toBlue[0xffff];
static GLubyte A4R4G4B4toAlpha[0xffff];

static GLubyte A1R5G5B5toRed[0xffff];
static GLubyte A1R5G5B5toGreen[0xffff];
static GLubyte A1R5G5B5toBlue[0xffff];
static GLubyte A1R5G5B5toAlpha[0xffff];

static void
generate_lookup_tables(void)
{
   GLint i;
   for (i = 0; i <= 0xffff; i++) {
      GLint r = (i >> 8) & 0xf8;
      GLint g = (i >> 3) & 0xfc;
      GLint b = (i << 3) & 0xf8;
      r = r * 255 / 0xf8;
      g = g * 255 / 0xfc;
      b = b * 255 / 0xf8;
      R5G6B5toRed[i]   = r;
      R5G6B5toGreen[i] = g;
      R5G6B5toBlue[i]  = b;
   }

   for (i = 0; i <= 0xffff; i++) {
      GLint r = (i >>  8) & 0xf;
      GLint g = (i >>  4) & 0xf;
      GLint b = (i      ) & 0xf;
      GLint a = (i >> 12) & 0xf;
      r = r * 255 / 0xf;
      g = g * 255 / 0xf;
      b = b * 255 / 0xf;
      a = a * 255 / 0xf;
      A4R4G4B4toRed[i]   = r;
      A4R4G4B4toGreen[i] = g;
      A4R4G4B4toBlue[i]  = b;
      A4R4G4B4toAlpha[i] = a;
   }

   for (i = 0; i <= 0xffff; i++) {
      GLint r = (i >> 10) & 0xf8;
      GLint g = (i >>  5) & 0xf8;
      GLint b = (i      ) & 0xf8;
      GLint a = (i >> 15) & 0x1;
      r = r * 255 / 0xf8;
      g = g * 255 / 0xf8;
      b = b * 255 / 0xf8;
      a = a * 255;
      A1R5G5B5toRed[i]   = r;
      A1R5G5B5toGreen[i] = g;
      A1R5G5B5toBlue[i]  = b;
      A1R5G5B5toAlpha[i] = a;
   }
}



/*
 * Convert a texture image from an internal format to one of Mesa's
 * core internal formats.  This is likely to be used by glGetTexImage
 * and for fetching texture images when falling back to software rendering.
 *
 * Input:
 *   srcFormat - source image format
 *   srcWidth, srcHeight - source image size
 *   srcImage - source image pointer
 *   srcRowStride - bytes to jump between image rows
 *   dstWidth, dstHeight - size of dest image
 *   dstFormat - format of dest image (must be one of Mesa's IntFormat values)
 *   dstImage - pointer to dest image
 * Notes:
 *   This function will do power of two image down-scaling to accomodate
 *   drivers with limited texture image aspect ratios.
 *   The implicit dest data type is GL_UNSIGNED_BYTE.
 */
void
_mesa_unconvert_teximage(MesaIntTexFormat srcFormat,
                         GLint srcWidth, GLint srcHeight,
                         const GLvoid *srcImage, GLint srcRowStride,
                         GLint dstWidth, GLint dstHeight,
                         GLenum dstFormat, GLubyte *dstImage)
{
   static GLboolean firstCall = GL_TRUE;
   const GLint wScale = srcWidth / dstWidth;   /* must be power of two */
   const GLint hScale = srcHeight / dstHeight; /* must be power of two */
   ASSERT(srcWidth >= dstWidth);
   ASSERT(srcHeight >= dstHeight);
   ASSERT(dstImage);
   ASSERT(srcImage);

   if (firstCall) {
      generate_lookup_tables();
      firstCall = GL_FALSE;
   }

   switch (srcFormat) {
      case MESA_I8:
      case MESA_L8:
      case MESA_A8:
      case MESA_C8:
#ifdef DEBUG
         if (srcFormat == MESA_I8) {
            ASSERT(dstFormat == GL_INTENSITY);
         }
         else if (srcFormat == MESA_L8) {
            ASSERT(dstFormat == GL_LUMINANCE);
         }
         else if (srcFormat == MESA_A8) {
            ASSERT(dstFormat == GL_ALPHA);
         }
         else if (srcFormat == MESA_C8) {
            ASSERT(dstFormat == GL_COLOR_INDEX);
         }
#endif
         if (wScale == 1 && hScale == 1) {
            /* easy! */
            MEMCPY(dstImage, srcImage, dstWidth * dstHeight * sizeof(GLubyte));
         }
         else {
            /* rescale */
            const GLubyte *src8 = (const GLubyte *) srcImage;
            GLint row, col;
            for (row = 0; row < dstHeight; row++) {
               GLint srcRow = row * hScale;
               for (col = 0; col < dstWidth; col++) {
                  GLint srcCol = col * wScale;
                  *dstImage++ = src8[srcRow * srcWidth + srcCol];
               }
            }
         }
         break;
      case MESA_A8_L8:
         ASSERT(dstFormat == GL_LUMINANCE_ALPHA);
         if (wScale == 1 && hScale == 1) {
            GLint i, n = dstWidth * dstHeight;
            const GLushort *texel = (const GLushort *) srcImage;
            for (i = 0; i < n; i++) {
               const GLushort tex = *texel++;
               *dstImage++ = (tex & 0xff); /* luminance */
               *dstImage++ = (tex >> 8);   /* alpha */
            }
         }
         else {
            /* rescale */
            const GLushort *src16 = (const GLushort *) srcImage;
            GLint row, col;
            for (row = 0; row < dstHeight; row++) {
               GLint srcRow = row * hScale;
               for (col = 0; col < dstWidth; col++) {
                  GLint srcCol = col * wScale;
                  const GLushort tex = src16[srcRow * srcWidth + srcCol];
                  *dstImage++ = (tex & 0xff); /* luminance */
                  *dstImage++ = (tex >> 8);   /* alpha */
               }
            }
         }
         break;
      case MESA_R5_G6_B5:
         ASSERT(dstFormat == GL_RGB);
         if (wScale == 1 && hScale == 1) {
            GLint i, n = dstWidth * dstHeight;
            const GLushort *texel = (const GLushort *) srcImage;
            for (i = 0; i < n; i++) {
               const GLushort tex = *texel++;
               *dstImage++ = R5G6B5toRed[tex];
               *dstImage++ = R5G6B5toGreen[tex];
               *dstImage++ = R5G6B5toBlue[tex];
            }
         }
         else {
            /* rescale */
            const GLushort *src16 = (const GLushort *) srcImage;
            GLint row, col;
            for (row = 0; row < dstHeight; row++) {
               GLint srcRow = row * hScale;
               for (col = 0; col < dstWidth; col++) {
                  GLint srcCol = col * wScale;
                  const GLushort tex = src16[srcRow * srcWidth + srcCol];
                  *dstImage++ = R5G6B5toRed[tex];
                  *dstImage++ = R5G6B5toGreen[tex];
                  *dstImage++ = R5G6B5toBlue[tex];
               }
            }
         }
         break;
      case MESA_A4_R4_G4_B4:
         ASSERT(dstFormat == GL_RGBA);
         if (wScale == 1 && hScale == 1) {
            GLint i, n = dstWidth * dstHeight;
            const GLushort *texel = (const GLushort *) srcImage;
            for (i = 0; i < n; i++) {
               const GLushort tex = *texel++;
               *dstImage++ = A4R4G4B4toRed[tex];
               *dstImage++ = A4R4G4B4toGreen[tex];
               *dstImage++ = A4R4G4B4toBlue[tex];
               *dstImage++ = A4R4G4B4toAlpha[tex];
            }
         }
         else {
            /* rescale */
            const GLushort *src16 = (const GLushort *) srcImage;
            GLint row, col;
            for (row = 0; row < dstHeight; row++) {
               GLint srcRow = row * hScale;
               for (col = 0; col < dstWidth; col++) {
                  GLint srcCol = col * wScale;
                  const GLushort tex = src16[srcRow * srcWidth + srcCol];
                  *dstImage++ = A4R4G4B4toRed[tex];
                  *dstImage++ = A4R4G4B4toGreen[tex];
                  *dstImage++ = A4R4G4B4toBlue[tex];
                  *dstImage++ = A4R4G4B4toAlpha[tex];
               }
            }
         }
         break;
      case MESA_A1_R5_G5_B5:
         ASSERT(dstFormat == GL_RGBA);
         if (wScale == 1 && hScale == 1) {
            GLint i, n = dstWidth * dstHeight;
            const GLushort *texel = (const GLushort *) srcImage;
            for (i = 0; i < n; i++) {
               const GLushort tex = *texel++;
               *dstImage++ = A1R5G5B5toRed[tex];
               *dstImage++ = A1R5G5B5toGreen[tex];
               *dstImage++ = A1R5G5B5toBlue[tex];
               *dstImage++ = A1R5G5B5toAlpha[tex];
            }
         }
         else {
            /* rescale */
            const GLushort *src16 = (const GLushort *) srcImage;
            GLint row, col;
            for (row = 0; row < dstHeight; row++) {
               GLint srcRow = row * hScale;
               for (col = 0; col < dstWidth; col++) {
                  GLint srcCol = col * wScale;
                  const GLushort tex = src16[srcRow * srcWidth + srcCol];
                  *dstImage++ = A1R5G5B5toRed[tex];
                  *dstImage++ = A1R5G5B5toGreen[tex];
                  *dstImage++ = A1R5G5B5toBlue[tex];
                  *dstImage++ = A1R5G5B5toAlpha[tex];
               }
            }
         }
         break;
      case MESA_A8_R8_G8_B8:
      case MESA_FF_R8_G8_B8:
         ASSERT(dstFormat == GL_RGBA);
         if (wScale == 1 && hScale == 1) {
            GLint i, n = dstWidth * dstHeight;
            const GLuint *texel = (const GLuint *) srcImage;
            for (i = 0; i < n; i++) {
               const GLuint tex = *texel++;
               *dstImage++ = (tex >> 16) & 0xff; /* R */
               *dstImage++ = (tex >>  8) & 0xff; /* G */
               *dstImage++ = (tex      ) & 0xff; /* B */
               *dstImage++ = (tex >> 24) & 0xff; /* A */
            }
         }
         else {
            /* rescale */
            const GLuint *src = (const GLuint *) srcImage;
            GLint row, col;
            for (row = 0; row < dstHeight; row++) {
               GLint srcRow = row * hScale;
               for (col = 0; col < dstWidth; col++) {
                  GLint srcCol = col * wScale;
                  const GLuint tex = src[srcRow * srcWidth + srcCol];
                  *dstImage++ = (tex >> 16) & 0xff; /* R */
                  *dstImage++ = (tex >>  8) & 0xff; /* G */
                  *dstImage++ = (tex      ) & 0xff; /* B */
                  *dstImage++ = (tex >> 24) & 0xff; /* A */
               }
            }
         }
         break;
      default:
         gl_problem(NULL, "bad srcFormat in _mesa_uncovert_teximage()");
   }
}



/*
 * Given an internal Mesa driver texture format, fill in the component
 * bit sizes in the given texture image struct.
 */
void
_mesa_set_teximage_component_sizes(MesaIntTexFormat mesaFormat,
                                   struct gl_texture_image *texImage)
{
   static const GLint bitSizes [][8] = {
      /* format            R  G  B  A  I  L  C */
      { MESA_I8,           0, 0, 0, 0, 8, 0, 0 },
      { MESA_L8,           0, 0, 0, 0, 0, 8, 0 },
      { MESA_A8,           0, 0, 0, 8, 0, 0, 0 },
      { MESA_C8,           0, 0, 0, 0, 0, 0, 8 },
      { MESA_A8_L8,        0, 0, 0, 8, 0, 8, 0 },
      { MESA_R5_G6_B5,     5, 6, 5, 0, 0, 0, 0 },
      { MESA_A4_R4_G4_B4,  4, 4, 4, 4, 0, 0, 0 },
      { MESA_A1_R5_G5_B5,  5, 5, 5, 1, 0, 0, 0 },
      { MESA_A8_R8_G8_B8,  8, 8, 8, 8, 0, 0, 0 },
      { MESA_FF_R8_G8_B8,  8, 8, 8, 8, 0, 0, 0 },
      { -1,                0, 0, 0, 0, 0, 0, 0 }
   };
   GLint i;
   for (i = 0; i < bitSizes[i][0] >= 0; i++) {
      if (bitSizes[i][0] == mesaFormat) {
         texImage->RedBits       = bitSizes[i][1];
         texImage->GreenBits     = bitSizes[i][2];
         texImage->BlueBits      = bitSizes[i][3];
         texImage->AlphaBits     = bitSizes[i][4];
         texImage->IntensityBits = bitSizes[i][5];
         texImage->LuminanceBits = bitSizes[i][6];
         texImage->IndexBits     = bitSizes[i][7];
         return;
      }
   }
   gl_problem(NULL, "bad format in _mesa_set_teximage_component_sizes");
}

#endif
