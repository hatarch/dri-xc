/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */


/* test if window coord (px,py) is visible */
static GLboolean
inClipRects(tdfxContextPtr fxMesa, int px, int py)
{
    int i;
    for (i = 0; i < fxMesa->numClipRects; i++) {
        if ((px >= fxMesa->pClipRects[i].x1) &&
            (px < fxMesa->pClipRects[i].x2) &&
            (py >= fxMesa->pClipRects[i].y1) &&
            (py < fxMesa->pClipRects[i].y2)) return GL_TRUE;
    }
    return GL_FALSE;
}


GLboolean
tdfx_bitmap_R5G6B5(GLcontext * ctx, GLint px, GLint py,
		   GLsizei width, GLsizei height,
		   const struct gl_pixelstore_attrib *unpack,
		   const GLubyte * bitmap)
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GrLfbInfo_t info;
   TdfxU16 color;
   const struct gl_pixelstore_attrib *finalUnpack;
   struct gl_pixelstore_attrib scissoredUnpack;

   /* check if there's any raster operations enabled which we can't handle */
   if (ctx->RasterMask & (ALPHATEST_BIT |
			  BLEND_BIT |
			  DEPTH_BIT |
			  FOG_BIT |
			  LOGIC_OP_BIT |
			  SCISSOR_BIT |
			  STENCIL_BIT |
			  MASKING_BIT |
			  ALPHABUF_BIT | MULTI_DRAW_BIT)) return GL_FALSE;

   if (ctx->Scissor.Enabled) {
      /* This is a bit tricky, but by carefully adjusting the px, py,
       * width, height, skipPixels and skipRows values we can do
       * scissoring without special code in the rendering loop.
       */

      /* we'll construct a new pixelstore struct */
      finalUnpack = &scissoredUnpack;
      scissoredUnpack = *unpack;
      if (scissoredUnpack.RowLength == 0)
	 scissoredUnpack.RowLength = width;

      /* clip left */
      if (px < ctx->Scissor.X) {
	 scissoredUnpack.SkipPixels += (ctx->Scissor.X - px);
	 width -= (ctx->Scissor.X - px);
	 px = ctx->Scissor.X;
      }
      /* clip right */
      if (px + width >= ctx->Scissor.X + ctx->Scissor.Width) {
	 width -= (px + width - (ctx->Scissor.X + ctx->Scissor.Width));
      }
      /* clip bottom */
      if (py < ctx->Scissor.Y) {
	 scissoredUnpack.SkipRows += (ctx->Scissor.Y - py);
	 height -= (ctx->Scissor.Y - py);
	 py = ctx->Scissor.Y;
      }
      /* clip top */
      if (py + height >= ctx->Scissor.Y + ctx->Scissor.Height) {
	 height -= (py + height - (ctx->Scissor.Y + ctx->Scissor.Height));
      }

      if (width <= 0 || height <= 0)
	 return GL_TRUE;     /* totally scissored away */
   }
   else {
      finalUnpack = unpack;
   }

   /* compute pixel value */
   {
      GLint r = (GLint) (ctx->Current.RasterColor[0] * 255.0f);
      GLint g = (GLint) (ctx->Current.RasterColor[1] * 255.0f);
      GLint b = (GLint) (ctx->Current.RasterColor[2] * 255.0f);
      /*GLint a = (GLint)(ctx->Current.RasterColor[3]*255.0f); */
      if (fxMesa->bgrOrder) {
	 color = (TdfxU16)
	    (((TdfxU16) 0xf8 & b) << (11 - 3)) |
	    (((TdfxU16) 0xfc & g) << (5 - 3 + 1)) |
	    (((TdfxU16) 0xf8 & r) >> 3);
      }
      else
	 color = (TdfxU16)
	    (((TdfxU16) 0xf8 & r) << (11 - 3)) |
	    (((TdfxU16) 0xfc & g) << (5 - 3 + 1)) |
	    (((TdfxU16) 0xf8 & b) >> 3);
   }

   info.size = sizeof(info);
   if (!TDFX_grLfbLock(fxMesa,
		     GR_LFB_WRITE_ONLY,
		     fxMesa->currentFB,
		     GR_LFBWRITEMODE_565,
		     GR_ORIGIN_UPPER_LEFT, TDFXFALSE, &info)) {
#ifndef TDFX_SILENT
      fprintf(stderr, "tdfx Driver: error locking the linear frame buffer\n");
#endif
      return GL_TRUE;
   }

   {
      const GLint winX = fxMesa->x_offset;
      const GLint winY = fxMesa->y_offset + fxMesa->height - 1;
      /* The dest stride depends on the hardware and whether we're drawing
       * to the front or back buffer.  This compile-time test seems to do
       * the job for now.
       */
      const GLint dstStride = (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT)
	 ? (fxMesa->screen_width) : (info.strideInBytes / 2);
      GLint row;
      /* compute dest address of bottom-left pixel in bitmap */
      GLushort *dst = (GLushort *) info.lfbPtr
	 + (winY - py) * dstStride + (winX + px);

      for (row = 0; row < height; row++) {
	 const GLubyte *src =
	    (const GLubyte *) _mesa_image_address(finalUnpack,
						  bitmap, width, height,
						  GL_COLOR_INDEX,
						  GL_BITMAP, 0, row, 0);
	 if (finalUnpack->LsbFirst) {
	    /* least significan bit first */
	    GLubyte mask = 1U << (finalUnpack->SkipPixels & 0x7);
	    GLint col;
	    for (col = 0; col < width; col++) {
	       if (*src & mask) {
		  if (inClipRects(fxMesa, winX + px + col, winY - py - row))
		     dst[col] = color;
	       }
	       if (mask == 128U) {
		  src++;
		  mask = 1U;
	       }
	       else {
		  mask = mask << 1;
	       }
	    }
	    if (mask != 1)
	       src++;
	 }
	 else {
	    /* most significan bit first */
	    GLubyte mask = 128U >> (finalUnpack->SkipPixels & 0x7);
	    GLint col;
	    for (col = 0; col < width; col++) {
	       if (*src & mask) {
		  if (inClipRects(fxMesa, winX + px + col, winY - py - row))
		     dst[col] = color;
	       }
	       if (mask == 1U) {
		  src++;
		  mask = 128U;
	       }
	       else {
		  mask = mask >> 1;
	       }
	    }
	    if (mask != 128)
	       src++;
	 }
	 dst -= dstStride;
      }
   }

   TDFX_grLfbUnlock(fxMesa, GR_LFB_WRITE_ONLY, fxMesa->currentFB);
   return GL_TRUE;
}


GLboolean
tdfx_bitmap_R8G8B8A8(GLcontext * ctx, GLint px, GLint py,
		     GLsizei width, GLsizei height,
		     const struct gl_pixelstore_attrib *unpack,
		     const GLubyte * bitmap)
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GrLfbInfo_t info;
   GLuint color;
   const struct gl_pixelstore_attrib *finalUnpack;
   struct gl_pixelstore_attrib scissoredUnpack;

   /* check if there's any raster operations enabled which we can't handle */
   if (ctx->RasterMask & (ALPHATEST_BIT |
			  BLEND_BIT |
			  DEPTH_BIT |
			  FOG_BIT |
			  LOGIC_OP_BIT |
			  SCISSOR_BIT |
			  STENCIL_BIT |
			  MASKING_BIT |
			  ALPHABUF_BIT | MULTI_DRAW_BIT)) return GL_FALSE;

   if (ctx->Scissor.Enabled) {
      /* This is a bit tricky, but by carefully adjusting the px, py,
       * width, height, skipPixels and skipRows values we can do
       * scissoring without special code in the rendering loop.
       */

      /* we'll construct a new pixelstore struct */
      finalUnpack = &scissoredUnpack;
      scissoredUnpack = *unpack;
      if (scissoredUnpack.RowLength == 0)
	 scissoredUnpack.RowLength = width;

      /* clip left */
      if (px < ctx->Scissor.X) {
	 scissoredUnpack.SkipPixels += (ctx->Scissor.X - px);
	 width -= (ctx->Scissor.X - px);
	 px = ctx->Scissor.X;
      }
      /* clip right */
      if (px + width >= ctx->Scissor.X + ctx->Scissor.Width) {
	 width -= (px + width - (ctx->Scissor.X + ctx->Scissor.Width));
      }
      /* clip bottom */
      if (py < ctx->Scissor.Y) {
	 scissoredUnpack.SkipRows += (ctx->Scissor.Y - py);
	 height -= (ctx->Scissor.Y - py);
	 py = ctx->Scissor.Y;
      }
      /* clip top */
      if (py + height >= ctx->Scissor.Y + ctx->Scissor.Height) {
	 height -= (py + height - (ctx->Scissor.Y + ctx->Scissor.Height));
      }

      if (width <= 0 || height <= 0)
	 return GL_TRUE;     /* totally scissored away */
   }
   else {
      finalUnpack = unpack;
   }

   /* compute pixel value */
   {
      GLint r = (GLint) (ctx->Current.RasterColor[0] * 255.0f);
      GLint g = (GLint) (ctx->Current.RasterColor[1] * 255.0f);
      GLint b = (GLint) (ctx->Current.RasterColor[2] * 255.0f);
      GLint a = (GLint) (ctx->Current.RasterColor[3] * 255.0f);
      color = PACK_BGRA32(r, g, b, a);
   }

   info.size = sizeof(info);
   if (!TDFX_grLfbLock(fxMesa, GR_LFB_WRITE_ONLY,
		     fxMesa->currentFB, GR_LFBWRITEMODE_8888,
		     GR_ORIGIN_UPPER_LEFT, TDFXFALSE, &info)) {
#ifndef TDFX_SILENT
      fprintf(stderr, "tdfx Driver: error locking the linear frame buffer\n");
#endif
      return GL_TRUE;
   }

   {
      const GLint winX = fxMesa->x_offset;
      const GLint winY = fxMesa->y_offset + fxMesa->height - 1;
      GLint dstStride;
      GLuint *dst;
      GLint row;

      if (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT) {
	 dstStride = fxMesa->screen_width;
	 dst =
	    (GLuint *) info.lfbPtr + (winY - py) * dstStride + (winX +
								px);
      }
      else {
	 dstStride = info.strideInBytes / 4;
	 dst =
	    (GLuint *) info.lfbPtr + (winY - py) * dstStride + (winX +
								px);
      }

      /* compute dest address of bottom-left pixel in bitmap */
      for (row = 0; row < height; row++) {
	 const GLubyte *src =
	    (const GLubyte *) _mesa_image_address(finalUnpack,
						  bitmap, width, height,
						  GL_COLOR_INDEX,
						  GL_BITMAP, 0, row, 0);
	 if (finalUnpack->LsbFirst) {
	    /* least significan bit first */
	    GLubyte mask = 1U << (finalUnpack->SkipPixels & 0x7);
	    GLint col;
	    for (col = 0; col < width; col++) {
	       if (*src & mask) {
		  if (inClipRects(fxMesa, winX + px + col, winY - py - row))
		     dst[col] = color;
	       }
	       if (mask == 128U) {
		  src++;
		  mask = 1U;
	       }
	       else {
		  mask = mask << 1;
	       }
	    }
	    if (mask != 1)
	       src++;
	 }
	 else {
	    /* most significan bit first */
	    GLubyte mask = 128U >> (finalUnpack->SkipPixels & 0x7);
	    GLint col;
	    for (col = 0; col < width; col++) {
	       if (*src & mask) {
		  if (inClipRects(fxMesa, winX + px + col, winY - py - row))
		     dst[col] = color;
	       }
	       if (mask == 1U) {
		  src++;
		  mask = 128U;
	       }
	       else {
		  mask = mask >> 1;
	       }
	    }
	    if (mask != 128)
	       src++;
	 }
	 dst -= dstStride;
      }
   }

   TDFX_grLfbUnlock(fxMesa, GR_LFB_WRITE_ONLY, fxMesa->currentFB);
   return GL_TRUE;
}


GLboolean
tdfx_readpixels_R5G6B5(GLcontext * ctx, GLint x, GLint y,
		       GLsizei width, GLsizei height,
		       GLenum format, GLenum type,
		       const struct gl_pixelstore_attrib *packing,
		       GLvoid * dstImage)
{
   if (ctx->Pixel.ScaleOrBiasRGBA || ctx->Pixel.MapColorFlag) {
      return GL_FALSE;        /* can't do this */
   }
   else {
      tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
      GrLfbInfo_t info;
      GLboolean result = GL_FALSE;

      LOCK_HARDWARE( fxMesa );
      info.size = sizeof(info);
      if (grLfbLock(GR_LFB_READ_ONLY,
		    fxMesa->currentFB,
		    GR_LFBWRITEMODE_ANY,
		    GR_ORIGIN_UPPER_LEFT, TDFXFALSE, &info)) {
	 const GLint winX = fxMesa->x_offset;
	 const GLint winY = fxMesa->y_offset + fxMesa->height - 1;
	 const GLint srcStride =
	    (fxMesa->glCtx->Color.DrawBuffer ==
	     GL_FRONT) ? (fxMesa->screen_width) : (info.strideInBytes /
						   2);
	 const GLushort *src = (const GLushort *) info.lfbPtr
	    + (winY - y) * srcStride + (winX + x);
	 GLubyte *dst = (GLubyte *) _mesa_image_address(packing, dstImage,
							width, height,
							format, type, 0, 0,
							0);
	 GLint dstStride =
	    _mesa_image_row_stride(packing, width, format, type);

	 if (format == GL_RGB && type == GL_UNSIGNED_BYTE) {
	    /* convert 5R6G5B into 8R8G8B */
	    GLint row, col;
	    const GLint halfWidth = width >> 1;
	    const GLint extraPixel = (width & 1);
	    for (row = 0; row < height; row++) {
	       GLubyte *d = dst;
	       for (col = 0; col < halfWidth; col++) {
		  const GLuint pixel = ((const GLuint *) src)[col];
		  const GLint pixel0 = pixel & 0xffff;
		  const GLint pixel1 = pixel >> 16;
		  *d++ = TDFX_PixelToR(fxMesa, pixel0);
		  *d++ = TDFX_PixelToG(fxMesa, pixel0);
		  *d++ = TDFX_PixelToB(fxMesa, pixel0);
		  *d++ = TDFX_PixelToR(fxMesa, pixel1);
		  *d++ = TDFX_PixelToG(fxMesa, pixel1);
		  *d++ = TDFX_PixelToB(fxMesa, pixel1);
	       }
	       if (extraPixel) {
		  GLushort pixel = src[width - 1];
		  *d++ = TDFX_PixelToR(fxMesa, pixel);
		  *d++ = TDFX_PixelToG(fxMesa, pixel);
		  *d++ = TDFX_PixelToB(fxMesa, pixel);
	       }
	       dst += dstStride;
	       src -= srcStride;
	    }
	    result = GL_TRUE;
	 }
	 else if (format == GL_RGBA && type == GL_UNSIGNED_BYTE) {
	    /* convert 5R6G5B into 8R8G8B8A */
	    GLint row, col;
	    const GLint halfWidth = width >> 1;
	    const GLint extraPixel = (width & 1);
	    for (row = 0; row < height; row++) {
	       GLubyte *d = dst;
	       for (col = 0; col < halfWidth; col++) {
		  const GLuint pixel = ((const GLuint *) src)[col];
		  const GLint pixel0 = pixel & 0xffff;
		  const GLint pixel1 = pixel >> 16;
		  *d++ = TDFX_PixelToR(fxMesa, pixel0);
		  *d++ = TDFX_PixelToG(fxMesa, pixel0);
		  *d++ = TDFX_PixelToB(fxMesa, pixel0);
		  *d++ = 255;
		  *d++ = TDFX_PixelToR(fxMesa, pixel1);
		  *d++ = TDFX_PixelToG(fxMesa, pixel1);
		  *d++ = TDFX_PixelToB(fxMesa, pixel1);
		  *d++ = 255;
	       }
	       if (extraPixel) {
		  const GLushort pixel = src[width - 1];
		  *d++ = TDFX_PixelToR(fxMesa, pixel);
		  *d++ = TDFX_PixelToG(fxMesa, pixel);
		  *d++ = TDFX_PixelToB(fxMesa, pixel);
		  *d++ = 255;
	       }
	       dst += dstStride;
	       src -= srcStride;
	    }
	    result = GL_TRUE;
	 }
	 else if (format == GL_RGB && type == GL_UNSIGNED_SHORT_5_6_5) {
	    /* directly memcpy 5R6G5B pixels into client's buffer */
	    const GLint widthInBytes = width * 2;
	    GLint row;
	    for (row = 0; row < height; row++) {
	       MEMCPY(dst, src, widthInBytes);
	       dst += dstStride;
	       src -= srcStride;
	    }
	    result = GL_TRUE;
	 }
	 else {
	    result = GL_FALSE;
	 }

	 grLfbUnlock(GR_LFB_READ_ONLY, fxMesa->currentFB);
      }
      UNLOCK_HARDWARE( fxMesa );
      return result;
   }
}



GLboolean
tdfx_readpixels_R8G8B8A8(GLcontext * ctx, GLint x, GLint y,
			 GLsizei width, GLsizei height,
			 GLenum format, GLenum type,
			 const struct gl_pixelstore_attrib *packing,
			 GLvoid * dstImage)
{
   if (!(format == GL_BGRA && type == GL_UNSIGNED_INT_8_8_8_8)
       && !(format == GL_BGRA && type == GL_UNSIGNED_BYTE)
       && !(format == GL_RGBA && type == GL_UNSIGNED_BYTE)) {
      return GL_FALSE;        /* format/type not optimised */
   }

   if (ctx->Pixel.ScaleOrBiasRGBA || ctx->Pixel.MapColorFlag) {
      return GL_FALSE;        /* can't do this */
   }

   {
      tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
      GrLfbInfo_t info;
      GLboolean result = GL_FALSE;

      const GLint winX = fxMesa->x_offset;
      const GLint winY = fxMesa->y_offset + fxMesa->height - 1;
      const GLint scrX = winX + x;
      const GLint scrY = winY - y;

      LOCK_HARDWARE( fxMesa );
      info.size = sizeof(info);
      if (grLfbLock(GR_LFB_READ_ONLY,
		    fxMesa->currentFB,
		    GR_LFBWRITEMODE_ANY,
		    GR_ORIGIN_UPPER_LEFT, TDFXFALSE, &info)) {
	 const GLint srcStride = (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT)
	    ? (fxMesa->screen_width) : (info.strideInBytes / 4);
	 const GLuint *src = (const GLuint *) info.lfbPtr
	    + scrY * srcStride + scrX;
	 const GLint dstStride =
	    _mesa_image_row_stride(packing, width, format, type);
	 const GLubyte *dst = (GLubyte *) _mesa_image_address(packing,
							      dstImage, width, height, format, type, 0, 0, 0);

	 if ((format == GL_BGRA && type == GL_UNSIGNED_INT_8_8_8_8)
             || (format == GL_BGRA && type == GL_UNSIGNED_BYTE)) {
	    const GLint widthInBytes = width * 4;
	    GLint row;
	    for (row = 0; row < height; row++) {
	       MEMCPY(dst, src, widthInBytes);
	       dst += dstStride;
	       src -= srcStride;
	    }
	    result = GL_TRUE;
	 } else
            if (format == GL_RGBA && type == GL_UNSIGNED_BYTE) {
	       const GLint widthInBytes = width * 4;
	       GLuint *dstp = (GLuint *)dst;
	       GLint row;
	       GLint i;
	       for (row = 0; row < height; row++) {
		  MEMCPY(dst, src, widthInBytes);
		  dst += dstStride;
		  src -= srcStride;
		  /* Data is in memory in BGRA format */
		  /* We need to swap R & B values */
		  for (i = 0; i < width; i++, dstp++) {
		     char *dstp0 = ((char *)(dstp)) + 0;
		     char *dstp2 = ((char *)(dstp)) + 2;
		     *dstp0 ^= *dstp2;
		     *dstp2 ^= *dstp0;
		     *dstp0 ^= *dstp2;
		  }
	       }
	       result = GL_TRUE;
            }

	 grLfbUnlock(GR_LFB_READ_ONLY, fxMesa->currentFB);
      }
      UNLOCK_HARDWARE( fxMesa );
      return result;
   }
}



GLboolean
tdfx_drawpixels_R8G8B8A8(GLcontext * ctx, GLint x, GLint y,
			 GLsizei width, GLsizei height,
			 GLenum format, GLenum type,
			 const struct gl_pixelstore_attrib *unpack,
			 const GLvoid * pixels)
{
   if (!(format == GL_BGRA && type == GL_UNSIGNED_INT_8_8_8_8)
       && !(format == GL_BGRA && type == GL_UNSIGNED_BYTE)) {
      return GL_FALSE;        /* format/type not optimised */
   }

   if (ctx->Pixel.ZoomX!=1.0F || ctx->Pixel.ZoomY!=1.0F) {
      return GL_FALSE;        /* can't scale pixels */
   }

   if (ctx->Pixel.ScaleOrBiasRGBA || ctx->Pixel.MapColorFlag) {
      return GL_FALSE;        /* can't do this */
   }

   if (ctx->RasterMask) {
      return GL_FALSE;         /* can't do any raster ops */
   }

   {
      tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
      GrLfbInfo_t info;
      GLboolean result = GL_FALSE;

      const GLint winX = fxMesa->x_offset;
      const GLint winY = fxMesa->y_offset + fxMesa->height - 1;
      const GLint scrX = winX + x;
      const GLint scrY = winY - y;

      /* look for clipmasks, giveup if region obscured */
      if (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT) {
	 int i;
	 for (i = 0; i < fxMesa->numClipRects; i++) {
	    const XF86DRIClipRectPtr rect = &fxMesa->pClipRects[i];

	    if (scrY < rect->y1 || scrY+height > rect->y2) {
	       if (scrX < rect->x1 || scrX+width > rect->x2) {
		  return GL_FALSE;    /* dst is obscured */
	       }
	    }
	 }
      }

      LOCK_HARDWARE( fxMesa );
      info.size = sizeof(info);
      if (grLfbLock(GR_LFB_WRITE_ONLY,
		    fxMesa->currentFB,
		    GR_LFBWRITEMODE_8888, GR_ORIGIN_UPPER_LEFT, TDFXFALSE, &info)) {
	 const GLint dstStride = (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT)
	    ? (fxMesa->screen_width * 4) : (info.strideInBytes);
	 const GLubyte *dst = (const GLubyte *) info.lfbPtr
	    + scrY * dstStride + scrX * 4;
	 const GLint srcStride =
	    _mesa_image_row_stride(unpack, width, format, type);
	 const GLubyte *src = (GLubyte *) _mesa_image_address(unpack,
							      pixels, width, height, format, type, 0, 0, 0);

	 if ((format == GL_BGRA && type == GL_UNSIGNED_INT_8_8_8_8)
             || (format == GL_BGRA && type == GL_UNSIGNED_BYTE)) {
	    const GLint widthInBytes = width * 4;
	    GLint row;
	    for (row = 0; row < height; row++) {
	       MEMCPY(dst, src, widthInBytes);
	       dst -= dstStride;
	       src += srcStride;
	    }
	    result = GL_TRUE;
	 }

	 grLfbUnlock(GR_LFB_WRITE_ONLY, fxMesa->currentFB);
      }
      UNLOCK_HARDWARE( fxMesa );
      return result;
   }
}


GLboolean
tdfx_drawpixels_R8G8B8A8_v2(GLcontext * ctx, GLint x, GLint y,
			    GLsizei width, GLsizei height,
			    GLenum format, GLenum type,
			    const struct gl_pixelstore_attrib *unpack,
			    const GLvoid * pixels)
{
   if (!(format == GL_BGRA && type == GL_UNSIGNED_INT_8_8_8_8)
       && !(format == GL_BGRA && type == GL_UNSIGNED_BYTE)) {
      return GL_FALSE;        /* format/type not optimised */
   }

   if (ctx->Pixel.ZoomX!=1.0F || ctx->Pixel.ZoomY!=1.0F) {
      return GL_FALSE;        /* can't scale pixels */
   }

   if (ctx->Pixel.ScaleOrBiasRGBA || ctx->Pixel.MapColorFlag) {
      return GL_FALSE;        /* can't do this */
   }

   if (ctx->RasterMask & (~BLEND_BIT)) {
      return GL_FALSE;        /* can't do any raster ops, except blend */
   }

   {
      tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
      GrLfbInfo_t info;
      GLboolean result = GL_FALSE;

      const GLint winX = fxMesa->x_offset;
      const GLint winY = fxMesa->y_offset + fxMesa->height - 1;
      const GLint scrX = winX + x;
      const GLint scrY = winY - y;

      /* look for clipmasks, giveup if region obscured */
      if (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT) {
	 int i;
	 for (i = 0; i < fxMesa->numClipRects; i++) {
	    const XF86DRIClipRectPtr rect = &fxMesa->pClipRects[i];

	    if (scrY < rect->y1 || scrY+height > rect->y2) {
	       if (scrX < rect->x1 || scrX+width > rect->x2) {
		  return GL_FALSE;    /* dst is obscured */
	       }
	    }
	 }
      }

      LOCK_HARDWARE( fxMesa );
      info.size = sizeof(info);
      if (grLfbLock(GR_LFB_WRITE_ONLY,
		    fxMesa->currentFB,
		    GR_LFBWRITEMODE_8888,
		    GR_ORIGIN_UPPER_LEFT, TDFXTRUE, &info)) {
	 const GLint dstStride = (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT)
	    ? (fxMesa->screen_width * 4) : (info.strideInBytes);
	 const GLubyte *dst = (const GLubyte *) info.lfbPtr
	    + scrY * dstStride + scrX * 4;
	 const GLint srcStride =
	    _mesa_image_row_stride(unpack, width, format, type);
	 const GLubyte *src = (GLubyte *) _mesa_image_address(unpack,
							      pixels, width, height, format, type, 0, 0, 0);

	 void *grState = NULL;
	 GLint grSize;

	 if (grGet(GR_GLIDE_STATE_SIZE, sizeof(grSize), (void *) &grSize)) {
	    if ((grState = malloc(grSize)) != 0) {
	       grGlideGetState(grState);
	    }
	 }

	 if (ctx->RasterMask & BLEND_BIT) {
	    grDisableAllEffects();
	    grAlphaBlendFunction(GR_BLEND_SRC_ALPHA,
				 GR_BLEND_ONE_MINUS_SRC_ALPHA,
				 GR_BLEND_ONE,
				 GR_BLEND_ZERO);
	    grAlphaCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL,
			   GR_COMBINE_FACTOR_OTHER_ALPHA,
			   GR_COMBINE_LOCAL_NONE,
			   GR_COMBINE_OTHER_ITERATED,
			   TDFXFALSE);
	    grColorCombine(GR_COMBINE_FUNCTION_SCALE_OTHER_ADD_LOCAL,
			   GR_COMBINE_FACTOR_OTHER_ALPHA,
			   GR_COMBINE_LOCAL_ITERATED,
			   GR_COMBINE_OTHER_ITERATED,
			   TDFXFALSE);
	 }

	 if ((format == GL_BGRA && type == GL_UNSIGNED_INT_8_8_8_8)
             || (format == GL_BGRA && type == GL_UNSIGNED_BYTE)) {
	    const GLint widthInBytes = width * 4;
	    GLint row;
	    for (row = 0; row < height; row++) {
	       MEMCPY(dst, src, widthInBytes);
	       dst -= dstStride;
	       src += srcStride;
	    }
	    result = GL_TRUE;
	 }

	 if (grState) {
	    grGlideSetState(grState);
	    free(grState);
	 }

	 grLfbUnlock(GR_LFB_WRITE_ONLY, fxMesa->currentFB);
      }
      UNLOCK_HARDWARE( fxMesa );
      return result;
   }
}
