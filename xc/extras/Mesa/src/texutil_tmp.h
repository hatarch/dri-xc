

#define DST_ROW_STRIDE		(convert->width * DST_TEXEL_BYTES)
#define TEXELS_PER_DWORD	(1 << DST_DWORD_SHIFT)


static GLboolean
TAG(convert_teximage)( struct gl_texture_convert *convert )
{
   const GLubyte *src = (const GLubyte *)convert->srcImage;
   GLuint *dst = (GLuint *)convert->dstImage;
   GLint dwords, i;
   (void) dwords; (void) i;

   if ( DBG )
      fprintf( stderr, __FUNCTION__ "\n" );

#ifdef CONVERT_DIRECT
   MEMCPY( dst, src, convert->height * DST_ROW_STRIDE );
#else
   dwords = (convert->width * convert->height +
	     TEXELS_PER_DWORD - 1) / TEXELS_PER_DWORD;

   for ( i = 0 ; i < dwords ; i++ ) {
      *dst++ = CONVERT_TEXEL_DWORD( src );
      src += SRC_TEXEL_BYTES * TEXELS_PER_DWORD;
   }
#endif

   return GL_TRUE;
}


static GLboolean
TAG(convert_texsubimage)( struct gl_texture_convert *convert )
{
   const GLubyte *src = (const GLubyte *)convert->srcImage;
   DST_TYPE *dst = (DST_TYPE *)((GLubyte *)convert->dstImage +
				(convert->yoffset * convert->pitch +
				 convert->xoffset) * DST_TEXEL_BYTES);
   GLint adjust;
   GLint row, col;

   adjust = convert->pitch - convert->width;

   if ( DBG ) {
      fprintf( stderr, __FUNCTION__ ":\n" );
      fprintf( stderr, "   x=%d y=%d w=%d h=%d p=%d\n",
	       convert->xoffset, convert->yoffset, convert->width,
	       convert->height, convert->pitch );
      fprintf( stderr, "   adjust=%d\n", adjust );
   }

   for ( row = 0 ; row < convert->height ; row++ ) {
      for ( col = 0 ; col < convert->width ; col++ ) {
	 *dst++ = CONVERT_TEXEL( src );
	 src += SRC_TEXEL_BYTES;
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
			   convert->width, convert->height,
			   convert->format, convert->type, 0, 0, 0 );
   const GLint srcRowStride =
      _mesa_image_row_stride( convert->packing, convert->width,
			      convert->format, convert->type );
   GLuint *dst = (GLuint *)convert->dstImage;
   GLint width;
   GLint row, col;
   (void) width; (void) col;

   if ( DBG )
      fprintf( stderr, __FUNCTION__ "\n" );

#ifndef CONVERT_DIRECT
   width = (convert->width + TEXELS_PER_DWORD - 1) & ~(TEXELS_PER_DWORD - 1);
#endif

   for ( row = 0 ; row < convert->height ; row++ ) {
#ifdef CONVERT_DIRECT
      MEMCPY( dst, src, DST_ROW_STRIDE );
      src += srcRowStride;
      dst = (GLuint *)((GLubyte *)dst + DST_ROW_STRIDE);
#else
      const GLubyte *srcRow = src;
      for ( col = width >> DST_DWORD_SHIFT ; col ; col-- ) {
	 *dst++ = CONVERT_TEXEL_DWORD( src );
	 src += SRC_TEXEL_BYTES * TEXELS_PER_DWORD;
      }
      src = srcRow + srcRowStride;
#endif
   }

   return GL_TRUE;
}


static GLboolean
TAG(convert_texsubimage_pack)( struct gl_texture_convert *convert )
{
   return GL_TRUE;
}


static convert_func TAG(convert_teximage_tab)[] = {
   TAG(convert_teximage),
   TAG(convert_teximage_pack),
};

static convert_func TAG(convert_texsubimage_tab)[] = {
   TAG(convert_texsubimage),
   TAG(convert_texsubimage_pack),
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
