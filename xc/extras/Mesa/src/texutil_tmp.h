

#define DST_ROW_STRIDE		(convert->dstWidth * DST_TEXEL_BYTES)
#define TEXELS_PER_DWORD	(1 << DST_DWORD_SHIFT)


static GLboolean
TAG(convert_teximage)( struct gl_texture_convert *convert )
{
   const GLubyte *src = (const GLubyte *)convert->srcImage;
   GLuint *dst = (GLuint *)convert->dstImage;
   GLint row, col;
   (void) row; (void) col;

   if ( DBG )
      fprintf( stderr, __FUNCTION__ "\n" );

#ifdef CONVERT_DIRECT
   MEMCPY( dst, src, convert->dstHeight * DST_ROW_STRIDE );
#else
   for ( row = 0 ; row < convert->dstHeight ; row++ ) {
      for ( col = convert->dstWidth >> DST_DWORD_SHIFT ; col ; col-- ) {
	 *dst++ = CONVERT_TEXEL_DWORD( src );
	 src += SRC_TEXEL_BYTES * TEXELS_PER_DWORD;
      }
   }
#endif

   return GL_TRUE;
}

static GLboolean
TAG(convert_texsubimage)( struct gl_texture_convert *convert )
{
   const GLubyte *src = (const GLubyte *)convert->srcImage;
   GLuint *dst = (GLuint *)((GLubyte *)convert->dstImage
			    + convert->y * DST_ROW_STRIDE
			    + convert->x * DST_TEXEL_BYTES);
   GLint width, adjust;
   GLint row, col;
   (void) row; (void) col;

   if ( DBG )
      fprintf( stderr, __FUNCTION__ "\n" );

   /* Round the width up to a whole number of dwords.
    */
   width = (convert->width + TEXELS_PER_DWORD - 1) & ~(TEXELS_PER_DWORD - 1);
   adjust = (DST_ROW_STRIDE - width * DST_TEXEL_BYTES) >> DST_DWORD_SHIFT;

   for ( row = 0 ; row < convert->height ; row++ ) {
      for ( col = width >> DST_DWORD_SHIFT ; col ; col-- ) {
	 *dst++ = CONVERT_TEXEL_DWORD( src );
	 src += SRC_TEXEL_BYTES * TEXELS_PER_DWORD;
      }
      dst += adjust;
   }

   return GL_TRUE;
}




static GLboolean
TAG(convert_teximage_pack)( struct gl_texture_convert *convert )
{
   const GLubyte *src = (const GLubyte *)
      _mesa_image_address( convert->packing, convert->srcImage,
			   convert->srcWidth, convert->srcHeight,
			   convert->srcFormat, convert->srcType,
			   0, 0, 0 );
   const GLint srcRowStride =
      _mesa_image_row_stride( convert->packing, convert->srcWidth,
			      convert->srcFormat, convert->srcType );
   GLuint *dst = (GLuint *)convert->dstImage;
   GLint row, col;
   (void) col;

   if ( DBG )
      fprintf( stderr, __FUNCTION__ "\n" );

   for ( row = 0 ; row < convert->dstHeight ; row++ ) {
#ifdef CONVERT_DIRECT
      MEMCPY( dst, src, DST_ROW_STRIDE );
      src += srcRowStride;
      dst = (GLuint *)((GLubyte *)dst + DST_ROW_STRIDE);
#else
      const GLubyte *srcRow = src;
      for ( col = convert->dstWidth >> DST_DWORD_SHIFT ; col ; col-- ) {
	 *dst++ = CONVERT_TEXEL_DWORD( src );
	 src += SRC_TEXEL_BYTES * TEXELS_PER_DWORD;
      }
      src = srcRow + srcRowStride;
#endif
   }

   return GL_TRUE;
}



static GLboolean
TAG(convert_teximage_rescale)( struct gl_texture_convert *convert )
{
   const GLubyte *src = (const GLubyte *)convert->srcImage;
   DST_TYPE *dst = (DST_TYPE *)convert->dstImage;
   GLint row, col, w, h;

   if ( DBG )
      fprintf( stderr, __FUNCTION__ "\n" );

   for ( row = 0 ; row < convert->dstHeight ; row++ ) {
      const GLubyte *saved = src;
      for ( h = 0 ; h < convert->hScale ; h++ ) {
	 src = saved;
	 for ( col = 0 ; col < convert->srcWidth ; col++ ) {
	    for ( w = 0 ; w < convert->wScale ; w++ ) {
	       *dst++ = CONVERT_TEXEL( src );
	    }
	    src += SRC_TEXEL_BYTES;
	 }
      }
   }

   return GL_TRUE;
}



static GLboolean
TAG(convert_teximage_pack_rescale)( struct gl_texture_convert *convert )
{
   DST_TYPE *dst = (DST_TYPE *)convert->dstImage;
   GLint row, col, w;

   if ( DBG )
      fprintf( stderr, __FUNCTION__ "\n" );

   for ( row = 0 ; row < convert->dstHeight ; row++ ) {
      const GLubyte *src = (const GLubyte *)
	 _mesa_image_address( convert->packing, convert->srcImage,
			      convert->srcWidth, convert->srcHeight,
			      convert->srcFormat, convert->srcType,
			      0, row / convert->hScale, 0 );
      for ( col = 0 ; col < convert->srcWidth ; col++ ) {
	 for ( w = 0 ; w < convert->wScale ; w++ ) {
	    *dst++ = CONVERT_TEXEL( src );
	 }
	 src += SRC_TEXEL_BYTES;
      }
   }

   return GL_TRUE;
}


static convert_func TAG(convert_teximage_tab)[] = {
   TAG(convert_teximage),
   TAG(convert_teximage_pack),
   TAG(convert_teximage_rescale),
   TAG(convert_teximage_pack_rescale),
};


#ifndef PRESERVE_DST_TYPE
#undef DST_TYPE
#undef DST_TEXEL_BYTES
#undef DST_DWORD_SHIFT
#endif

#undef SRC_TEXEL_BYTES
#undef DST_ROW_STRIDE
#undef TEXELS_PER_DWORD

#undef CONVERT_TEXEL
#undef CONVERT_TEXEL_DWORD
#undef CONVERT_DIRECT

#undef TAG

#undef PRESERVE_DST_TYPE
