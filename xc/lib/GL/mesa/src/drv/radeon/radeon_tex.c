/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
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
 *
 */

#include "radeon_context.h"
#include "radeon_state.h"
#include "radeon_ioctl.h"
#include "radeon_vb.h"
#include "radeon_tex.h"

#include "mmath.h"
#include "simple_list.h"
#include "enums.h"
#include "mem.h"

#define RADEON_BLIT_BUFFER_SHIFT	11


static void radeonSetTexWrap(radeonTexObjPtr t, GLenum srwap, GLenum twrap);
static void radeonSetTexFilter(radeonTexObjPtr t, GLenum minf, GLenum magf);
static void radeonSetTexBorderColor(radeonTexObjPtr t, GLubyte c[4]);

/* Allocate and initialize hardware state associated with texture `t' */
/* NOTE: This function is only called while holding the hardware lock */
static radeonTexObjPtr radeonCreateTexObj( radeonContextPtr radeon_ctx,
					   struct gl_texture_object *tObj )
{
   radeonTexObjPtr t;
   struct gl_texture_image *image;
   int log2Pitch, log2Height, log2Size, log2MinSize;
   int totalSize;
   int i;

   image = tObj->Image[0];
   if ( !image )
      return NULL;

   t = (radeonTexObjPtr)CALLOC( sizeof(*t) );
   if ( !t )
      return NULL;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API )
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, tObj );

   switch ( image->Format ) {
   case GL_RGBA:
   case GL_ALPHA:
   case GL_LUMINANCE_ALPHA:
   case GL_INTENSITY:
      if ( radeon_ctx->radeonScreen->bpp == 32 ) {
	 t->texelBytes = 4;
#if 0
	 t->textureFormat = RADEON_DATATYPE_ARGB8888;
#endif
      } else {
	 t->texelBytes = 2;
#if 0
	 t->textureFormat = RADEON_DATATYPE_ARGB4444;
#endif
      }
      break;

   case GL_RGB:
      if ( radeon_ctx->radeonScreen->bpp == 32 ) {
	 t->texelBytes = 4;
#if 0
	 t->textureFormat = RADEON_DATATYPE_ARGB8888;
#endif
      } else {
	 t->texelBytes = 2;
#if 0
	 t->textureFormat = RADEON_DATATYPE_RGB565;
#endif
      }
      break;

   case GL_LUMINANCE:
      if ( radeon_ctx->radeonScreen->bpp == 32 ) {
	 t->texelBytes = 4;
#if 0
	 t->textureFormat = RADEON_DATATYPE_ARGB8888;
#endif
      } else {
	 t->texelBytes = 2;
	 /* Use this to get true greys */
#if 0
	 t->textureFormat = RADEON_DATATYPE_ARGB1555;
#endif
      }
      break;

   case GL_COLOR_INDEX:
      t->texelBytes = 1;
#if 0
      t->textureFormat = RADEON_DATATYPE_CI8;
#endif
      break;

   default:
      fprintf( stderr, "%s: bad image->Format\n", __FUNCTION__ );
      FREE( t );
      return NULL;
   }

   /* Calculate dimensions in log domain */
   for ( i = 1, log2Height = 0 ; i < image->Height ; i *= 2 ) {
      log2Height++;
   }
   for ( i = 1, log2Pitch = 0 ;  i < image->Width ;  i *= 2 ) {
      log2Pitch++;
   }
   if ( image->Width > image->Height ) {
      log2Size = log2Pitch;
   } else {
      log2Size = log2Height;
   }

   t->dirty_images = 0;

   /* Calculate mipmap offsets and dimensions */
   totalSize = 0;
   for ( i = 0 ; i <= log2Size && tObj->Image[i] ; i++ ) {
      t->image[i].offset = totalSize;
      t->image[i].width  = tObj->Image[i]->Width;
      t->image[i].height = tObj->Image[i]->Height;

      t->dirty_images |= (1 << i);

      totalSize += (tObj->Image[i]->Height *
		    tObj->Image[i]->Width *
		    t->texelBytes);

      /* Offsets must be 32-byte aligned for host data blits */
      totalSize = (totalSize + 31) & ~31;
   }
   log2MinSize = log2Size - i + 1;

   t->totalSize = totalSize;
   t->internFormat = image->IntFormat;

   t->bound = 0;
   t->heap = 0;
   t->tObj = tObj;

   t->memBlock = NULL;
   t->bufAddr = NULL;

   /* Hardware state:
    */
#if 0
   t->setup.tex_cntl = (RADEON_MIN_BLEND_NEAREST |
			RADEON_MAG_BLEND_NEAREST |
			RADEON_TEX_CLAMP_S_WRAP |
			RADEON_TEX_CLAMP_T_WRAP |
			t->textureFormat);

   t->setup.tex_combine_cntl = 0x00000000;

   t->setup.tex_size_pitch = ((log2Pitch   << RADEON_TEX_PITCH_SHIFT) |
			      (log2Size    << RADEON_TEX_SIZE_SHIFT) |
			      (log2Height  << RADEON_TEX_HEIGHT_SHIFT) |
			      (log2MinSize << RADEON_TEX_MIN_SIZE_SHIFT));

   for ( i = 0 ; i < RADEON_TEX_MAXLEVELS ; i++ ) {
      t->setup.tex_offset[i]  = 0x00000000;
   }
   t->setup.tex_border_color = 0x00000000;

   if ( ( log2MinSize == log2Size ) || ( log2MinSize != 0 ) ) {
      t->setup.tex_cntl |= RADEON_MIP_MAP_DISABLE;
   }
#endif

   radeonSetTexWrap( t, tObj->WrapS, tObj->WrapT );
   radeonSetTexFilter( t, tObj->MinFilter, tObj->MagFilter );
   radeonSetTexBorderColor( t, tObj->BorderColor );

   tObj->DriverData = t;

   make_empty_list( t );

   return t;
}

/* Destroy hardware state associated with texture `t' */
void radeonDestroyTexObj( radeonContextPtr radeon_ctx, radeonTexObjPtr t )
{
#if ENABLE_PERF_BOXES
   /* Bump the performace counter */
   radeon_ctx->c_textureSwaps++;
#endif
   if ( !t ) return;

   if ( t->memBlock ) {
      mmFreeMem( t->memBlock );
      t->memBlock = NULL;
   }

   if ( t->tObj )
      t->tObj->DriverData = NULL;
   if ( t->bound )
      radeon_ctx->CurrentTexObj[t->bound-1] = NULL;

   remove_from_list( t );
   FREE( t );
}

/* Keep track of swapped out texture objects */
static void radeonSwapOutTexObj( radeonContextPtr radeon_ctx,
				 radeonTexObjPtr t )
{
#if ENABLE_PERF_BOXES
   /* Bump the performace counter */
   radeon_ctx->c_textureSwaps++;
#endif
   if ( t->memBlock ) {
      mmFreeMem( t->memBlock );
      t->memBlock = NULL;
   }

   t->dirty_images = ~0;
   move_to_tail( &radeon_ctx->SwappedOut, t );
}

/* Print out debugging information about texture LRU */
void radeonPrintLocalLRU( radeonContextPtr radeon_ctx, int heap )
{
   radeonTexObjPtr t;
   int sz = 1 << (radeon_ctx->radeonScreen->log2TexGran[heap]);

   foreach(t, &radeon_ctx->TexObjList[heap]) {
      if (!t->tObj) {
	 fprintf(stderr, "Placeholder %d at 0x%x sz 0x%x\n",
		 t->memBlock->ofs / sz,
		 t->memBlock->ofs,
		 t->memBlock->size);
      } else {
	 fprintf(stderr, "Texture (bound %d) at 0x%x sz 0x%x\n",
		 t->bound,
		 t->memBlock->ofs,
		 t->memBlock->size);
      }
   }
}

void radeonPrintGlobalLRU( radeonContextPtr radeon_ctx, int heap )
{
   radeon_tex_region_t *list = radeon_ctx->sarea->texList[heap];
   int i, j;

   for (i = 0, j = RADEON_NR_TEX_REGIONS ; i < RADEON_NR_TEX_REGIONS ; i++) {
      fprintf(stderr, "list[%d] age %d next %d prev %d\n",
	      j, list[j].age, list[j].next, list[j].prev);
      j = list[j].next;
      if (j == RADEON_NR_TEX_REGIONS) break;
   }

   if (j != RADEON_NR_TEX_REGIONS) {
      fprintf(stderr, "Loop detected in global LRU\n");
   }
}

/* Reset the global texture LRU */
/* NOTE: This function is only called while holding the hardware lock */
static void radeonResetGlobalLRU(radeonContextPtr radeon_ctx, int heap)
{
   radeon_tex_region_t *list   = radeon_ctx->sarea->texList[heap];
   int log2sz = 1 << radeon_ctx->radeonScreen->log2TexGran[heap];
   int i;

   /*
    * (Re)initialize the global circular LRU list.  The last element in
    * the array (RADEON_NR_TEX_REGIONS) is the sentinal.  Keeping it at
    * the end of the array allows it to be addressed rationally when
    * looking up objects at a particular location in texture memory.
    */

   for (i = 0;
	(i+1) * log2sz <= radeon_ctx->radeonScreen->texSize[heap];
	i++) {
      list[i].prev = i-1;
      list[i].next = i+1;
      list[i].age = 0;
   }

   i--;
   list[0].prev = RADEON_NR_TEX_REGIONS;
   list[i].prev = i-1;
   list[i].next = RADEON_NR_TEX_REGIONS;
   list[RADEON_NR_TEX_REGIONS].prev = i;
   list[RADEON_NR_TEX_REGIONS].next = 0;
   radeon_ctx->sarea->texAge[heap] = 0;
}

/* Update the local and glock texture LRUs */
/* NOTE: This function is only called while holding the hardware lock */
static void radeonUpdateTexLRU(radeonContextPtr radeon_ctx, radeonTexObjPtr t)
{
   int heap = t->heap;
   radeon_tex_region_t *list = radeon_ctx->sarea->texList[heap];
   int log2sz = radeon_ctx->radeonScreen->log2TexGran[heap];

   int start = t->memBlock->ofs >> log2sz;
   int end = (t->memBlock->ofs + t->memBlock->size-1) >> log2sz;
   int i;

   radeon_ctx->lastTexAge[heap] = ++radeon_ctx->sarea->texAge[heap];

   /* Update our local LRU */
   move_to_head(&radeon_ctx->TexObjList[heap], t);

   /* Update the global LRU */
   for (i = start ; i <= end ; i++) {
      list[i].in_use = 1;
      list[i].age = radeon_ctx->lastTexAge[heap];

      /* remove_from_list(i) */
      list[(CARD32)list[i].next].prev = list[i].prev;
      list[(CARD32)list[i].prev].next = list[i].next;

      /* insert_at_head(list, i) */
      list[i].prev = RADEON_NR_TEX_REGIONS;
      list[i].next = list[RADEON_NR_TEX_REGIONS].next;
      list[(CARD32)list[RADEON_NR_TEX_REGIONS].next].prev = i;
      list[RADEON_NR_TEX_REGIONS].next = i;
   }
}

/* Update our notion of what textures have been changed since we last
   held the lock.  This pertains to both our local textures and the
   textures belonging to other clients.  Keep track of other client's
   textures by pushing a placeholder texture onto the LRU list -- these
   are denoted by (tObj == NULL). */
/* NOTE: This function is only called while holding the hardware lock */
static void radeonTexturesGone(radeonContextPtr radeon_ctx, int heap,
			       int offset, int size, int in_use)
{
   radeonTexObjPtr t, tmp;

   foreach_s (t, tmp, &radeon_ctx->TexObjList[heap]) {
      if (t->memBlock->ofs >= offset + size ||
	  t->memBlock->ofs + t->memBlock->size <= offset)
	 continue;

      /* It overlaps - kick it out.  Need to hold onto the currently
	 bound objects, however. */
      if (t->bound) radeonSwapOutTexObj(radeon_ctx, t);
      else          radeonDestroyTexObj(radeon_ctx, t);
   }

   if (in_use) {
      t = (radeonTexObjPtr) CALLOC( sizeof(*t) );
      if (!t) return;

      t->memBlock = mmAllocMem(radeon_ctx->texHeap[heap], size, 0, offset);
      insert_at_head(&radeon_ctx->TexObjList[heap], t);
   }
}

/* Update our client's shared texture state.  If another client has
   modified a region in which we have textures, then we need to figure
   out which of our textures has been removed, and update our global
   LRU. */
void radeonAgeTextures(radeonContextPtr radeon_ctx, int heap)
{
   RADEONSAREAPriv *sarea = radeon_ctx->sarea;

   if (sarea->texAge[heap] != radeon_ctx->lastTexAge[heap]) {
      int log2sz = 1 << radeon_ctx->radeonScreen->log2TexGran[heap];
      int nr     = 0;
      int idx;

      for (idx = sarea->texList[heap][RADEON_NR_TEX_REGIONS].prev;
	   idx != RADEON_NR_TEX_REGIONS && nr < RADEON_NR_TEX_REGIONS;
	   idx = sarea->texList[heap][idx].prev, nr++) {

	 /* If switching texturing schemes, then the SAREA might not
	    have been properly cleared, so we need to reset the
	    global texture LRU. */
	 if (idx * log2sz > radeon_ctx->radeonScreen->texSize[heap]) {
	    nr = RADEON_NR_TEX_REGIONS;
	    break;
	 }

	 if (sarea->texList[heap][idx].age > radeon_ctx->lastTexAge[heap])
	    radeonTexturesGone(radeon_ctx, heap, idx * log2sz, log2sz,
			     sarea->texList[heap][idx].in_use);
      }

      if (nr == RADEON_NR_TEX_REGIONS) {
	 radeonTexturesGone(radeon_ctx, heap,
			  0, radeon_ctx->radeonScreen->texSize[heap], 0);
	 radeonResetGlobalLRU(radeon_ctx, heap);
      }

      radeon_ctx->dirty |= (RADEON_UPLOAD_CONTEXT |
			 RADEON_UPLOAD_TEX0IMAGES |
			 RADEON_UPLOAD_TEX1IMAGES);
      radeon_ctx->lastTexAge[heap] = sarea->texAge[heap];
   }
}

/* Convert a block of Mesa-formatted texture to an 8bpp hardware format */
static void radeonConvertTexture8bpp( CARD32 *dst,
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
	    *dst++= ((RADEONPACKCOLOR332( src[0], src[1], src[2] )) |
		     (RADEONPACKCOLOR332( src[3], src[4], src[5] ) << 8) |
		     (RADEONPACKCOLOR332( src[6], src[7], src[8] ) << 16) |
		     (RADEONPACKCOLOR332( src[9], src[10], src[11] ) << 24));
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
static void radeonConvertTexture16bpp( CARD32 *dst,
				       struct gl_texture_image *image,
				       int x, int y, int width, int height,
				       int pitch )
{
   CARD8 *src;
   int i, j;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s: %d,%d at %d,%d\n",
	       __FUNCTION__, width, height, x, y );
   }


   switch ( image->Format ) {
   case GL_RGB:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 3;
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((RADEONPACKCOLOR565( src[0], src[1], src[2] )) |
		      (RADEONPACKCOLOR565( src[3], src[4], src[5] ) << 16));
	    src += 6;
	 }
      }
      break;

   case GL_RGBA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 4;
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((RADEONPACKCOLOR4444( src[0], src[1], src[2], src[3] )) |
		      (RADEONPACKCOLOR4444( src[4], src[5], src[6], src[7] ) << 16));
	    src += 8;
	 }
      }
      break;

   case GL_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((RADEONPACKCOLOR4444( 0xff, 0xff, 0xff, src[0] )) |
		      (RADEONPACKCOLOR4444( 0xff, 0xff, 0xff, src[1] ) << 16));
	    src += 2;
	 }
      }
      break;

   case GL_LUMINANCE:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((RADEONPACKCOLOR1555( src[0], src[0], src[0], 0xff )) |
		      (RADEONPACKCOLOR1555( src[1], src[1], src[1], 0xff ) << 16));
	    src += 2;
	 }
      }
      break;

   case GL_LUMINANCE_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 2;
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((RADEONPACKCOLOR4444( src[0], src[0], src[0], src[1] )) |
		      (RADEONPACKCOLOR4444( src[2], src[2], src[2], src[3] ) << 16));
	    src += 4;
	 }
      }
      break;

   case GL_INTENSITY:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width >> 1 ; j ; j-- ) {
	    *dst++ = ((RADEONPACKCOLOR4444( src[0], src[0], src[0], src[0] )) |
		      (RADEONPACKCOLOR4444( src[1], src[1], src[1], src[1] ) << 16));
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
static void radeonConvertTexture32bpp( CARD32 *dst,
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
	    *dst++ = RADEONPACKCOLOR8888( src[0], src[1], src[2], 0xff );
	    src += 3;
	 }
      }
      break;

   case GL_RGBA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 4;
	 for ( j = width ; j ; j-- ) {
	    *dst++ = RADEONPACKCOLOR8888( src[0], src[1], src[2], src[3] );
	    src += 4;
	 }
      }
      break;

   case GL_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width ; j ; j-- ) {
	    *dst++ = RADEONPACKCOLOR8888( 0xff, 0xff, 0xff, src[0] );
	    src += 1;
	 }
      }
      break;

   case GL_LUMINANCE:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width ; j ; j-- ) {
	    *dst++ = RADEONPACKCOLOR8888( src[0], src[0], src[0], 0xff );
	    src += 1;
	 }
      }
      break;

   case GL_LUMINANCE_ALPHA:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x) * 2;
	 for ( j = width ; j ; j-- ) {
	    *dst++ = RADEONPACKCOLOR8888( src[0], src[0], src[0], src[1] );
	    src += 2;
	 }
      }
      break;

   case GL_INTENSITY:
      for ( i = 0 ; i < height ; i++ ) {
	 src = (CARD8 *)image->Data + ((y + i) * pitch + x);
	 for ( j = width ; j ; j-- ) {
	    *dst++ = RADEONPACKCOLOR8888( src[0], src[0], src[0], src[0] );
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

/* Upload the texture image associated with texture `t' at level `level'
   at the address relative to `start'. */
/* NOTE: This function is only called while holding the hardware lock */
static void radeonUploadSubImage( radeonContextPtr radeon_ctx,
				  radeonTexObjPtr t, int level,
				  int x, int y, int width, int height )
{
   struct gl_texture_image *image;
   int texelsPerDword = 0;
   int imageWidth, imageHeight;
   int remaining, rows;
   int format, dwords, buffers;
   CARD32 pitch, offset;
   drmBufPtr buffer;
   drmRadeonBlitRectPtr blit;
   CARD32 *dst;
   int i;

   /* Ensure we have a valid texture to upload */
   if ( ( level < 0 ) || ( level > RADEON_TEX_MAXLEVELS ) )
      return;

   image = t->tObj->Image[level];
   if ( !image )
      return;

   switch ( t->texelBytes ) {
   case 1: texelsPerDword = 4; break;
   case 2: texelsPerDword = 2; break;
   case 4: texelsPerDword = 1; break;
   }

#if 1
   /* FIXME: The subimage index calcs are wrong - who changed them? */
   x = 0;
   y = 0;
   width = image->Width;
   height = image->Height;
#endif

   imageWidth  = image->Width;
   imageHeight = image->Height;

   format = t->textureFormat >> 16;

   /* The texel upload routines have a minimum width, so force the size
    * if needed.
    */
   if ( imageWidth < texelsPerDword ) {
      int factor;

      factor = texelsPerDword / imageWidth;
      imageWidth = texelsPerDword;
      imageHeight /= factor;
      if ( imageHeight == 0 ) {
	 /* In this case, the texel converter will actually walk a
	  * texel or two off the end of the image, but normal malloc
	  * alignment should prevent it from ever causing a fault.
	  */
	 imageHeight = 1;
      }
   }

   /* We can't upload to a pitch less than 8 texels so we will need to
    * linearly upload all modified rows for textures smaller than this.
    * This makes the x/y/width/height different for the blitter and the
    * texture walker.
    */
   if ( imageWidth >= 8 ) {
      /* The texture walker and the blitter look identical */
      pitch = imageWidth >> 3;
   } else {
      int factor;
      int y2;
      int start, end;

      start = (y * imageWidth) & ~7;
      end = (y + height) * imageWidth;

      if ( end - start < 8 ) {
	 /* Handle the case where the total number of texels
	  * uploaded is < 8.
	  */
	 x = 0;
	 y = start / 8;
	 width = end - start;
	 height = 1;
      } else {
	 /* Upload some number of full 8 texel blit rows */
	 factor = 8 / imageWidth;

	 y2 = y + height - 1;
	 y /= factor;
	 y2 /= factor;

	 x = 0;
	 width = 8;
	 height = y2 - y + 1;
      }

      /* Fixed pitch of 8 */
      pitch = 1;
   }

   dwords = width * height / texelsPerDword;
   offset = (CARD32)(t->bufAddr + t->image[level].offset);

   /* Fix offset for AGP textures */
   if ( t->heap == RADEON_AGP_TEX_HEAP ) {
      offset += RADEON_AGP_TEX_OFFSET + radeon_ctx->radeonScreen->agpTexOffset;
   }

#if ENABLE_PERF_BOXES
   /* Bump the performace counter */
   radeon_ctx->c_textureBytes += (dwords << 2);
#endif

   /* Grab the indirect buffers for the texture blit */
   buffers = ((dwords + (1 << RADEON_BLIT_BUFFER_SHIFT) - 1) >>
	      RADEON_BLIT_BUFFER_SHIFT);
   radeonGetBlitBuffersLocked( radeon_ctx, buffers );

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "radeonUploadSubImage: %d,%d of %d,%d at %d,%d\n",
	       width, height, image->Width, image->Height, x, y );
      fprintf( stderr, "          blit ofs: 0x%07x pitch: 0x%x dwords: %d "
	       "level: %d format: %x\n",
	       (int)offset, pitch, dwords, level, format );
   }

   /* Subdivide the texture if required */
   if ( dwords <= RADEON_CP_PACKET_MAX_DWORDS / 2 ) {
      rows = height;
   } else {
      rows = (RADEON_CP_PACKET_MAX_DWORDS * texelsPerDword) / (2 * width);
   }

   for ( i = 0, remaining = height ;
	 remaining > 0 ;
	 remaining -= rows, y += rows, i++ )
   {
      height = (remaining >= rows) ? rows : remaining;
      dwords = width * height / texelsPerDword;

      buffer = radeon_ctx->BlitBuffers[i];
      blit = (drmRadeonBlitRectPtr) &radeon_ctx->BlitRects[i];

      if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
	 fprintf( stderr, "          blitting: %d,%d at %d,%d - %d dwords\n",
		 width, height, x, y, dwords );
      }

      blit->x = x;
      blit->y = y;
      blit->width = width;
      blit->height = height;

      dst = (CARD32 *)((char *)buffer->address + RADEON_HOSTDATA_BLIT_OFFSET);

      /* Actually do the texture conversion */
      switch ( t->texelBytes ) {
      case 1:
	 radeonConvertTexture8bpp( dst, image,
				   x, y, width, height, width );
	 break;
      case 2:
	 radeonConvertTexture16bpp( dst, image,
				    x, y, width, height, width );
	 break;
      case 4:
	 radeonConvertTexture32bpp( dst, image,
				    x, y, width, height, width );
	 break;
      }
   }

   radeonFireBlitLocked( radeon_ctx, offset, pitch, format );

   radeon_ctx->new_state |= RADEON_NEW_CONTEXT;
   radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_MASKS;
}

/* Upload the texture images associated with texture `t'.  This might
 * require removing our own and/or other client's texture objects to
 * make room for these images.
 */
/* NOTE: This function is only called while holding the hardware lock */
int radeonUploadTexImages( radeonContextPtr radeon_ctx, radeonTexObjPtr t )
{
   int i;
   int minLevel;
   int maxLevel;
   int heap;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, %p )\n",
	       __FUNCTION__, radeon_ctx->glCtx, t );
   }

   if ( !t ) return 0;

   /* Choose the heap appropriately */
   heap = t->heap = RADEON_LOCAL_TEX_HEAP;
   if ( !radeon_ctx->radeonScreen->IsPCI &&
	t->totalSize > radeon_ctx->radeonScreen->texSize[heap] ) {
      heap = t->heap = RADEON_AGP_TEX_HEAP;
   }

   /* Do we need to eject LRU texture objects? */
   if ( !t->memBlock ) {
      /* Allocate a memory block on a 4k boundary (1<<12 == 4096) */
      t->memBlock = mmAllocMem( radeon_ctx->texHeap[heap],
				t->totalSize, 12, 0 );

      /* Try AGP before kicking anything out of local mem */
      if ( !t->memBlock && heap == RADEON_LOCAL_TEX_HEAP ) {
	 t->memBlock = mmAllocMem( radeon_ctx->texHeap[RADEON_AGP_TEX_HEAP],
				   t->totalSize, 12, 0 );

	 if ( t->memBlock )
	    heap = t->heap = RADEON_AGP_TEX_HEAP;
      }

      /* Kick out textures until the requested texture fits */
      while ( !t->memBlock ) {
	 if ( radeon_ctx->TexObjList[heap].prev->bound ) {
	    fprintf( stderr,
		     "radeonUploadTexImages: ran into bound texture\n" );
	    return -1;
	 }
	 if ( radeon_ctx->TexObjList[heap].prev ==
	      &radeon_ctx->TexObjList[heap] ) {
	    if ( radeon_ctx->radeonScreen->IsPCI ) {
	       fprintf( stderr, "radeonUploadTexImages: upload texture "
			"failure on local texture heaps, sz=%d\n",
			t->totalSize );
	       return -1;
	    } else if ( heap == RADEON_LOCAL_TEX_HEAP ) {
	       heap = t->heap = RADEON_AGP_TEX_HEAP;
	       continue;
	    } else {
	       fprintf( stderr, "radeonUploadTexImages: upload texture "
			"failure on both local and AGP texture heaps, "
			"sz=%d\n",
			t->totalSize );
	       return -1;
	    }
	 }

	 radeonDestroyTexObj( radeon_ctx, radeon_ctx->TexObjList[heap].prev );

	 t->memBlock = mmAllocMem( radeon_ctx->texHeap[heap],
				   t->totalSize, 12, 0 );
      }

      /* Set the base offset of the texture image */
      t->bufAddr = (unsigned char *)radeon_ctx->radeonScreen->texOffset[heap];
      t->bufAddr += t->memBlock->ofs;

#if 0
      maxLevel = ((t->setup.tex_size_pitch & RADEON_TEX_SIZE_MASK) >>
		  RADEON_TEX_SIZE_SHIFT);
      minLevel = ((t->setup.tex_size_pitch & RADEON_TEX_MIN_SIZE_MASK) >>
		  RADEON_TEX_MIN_SIZE_SHIFT);

      /* Set texture offsets */
      if ( t->setup.tex_cntl & RADEON_MIP_MAP_DISABLE ) {
	 for ( i = 0 ; i < RADEON_TEX_MAXLEVELS ; i++ ) {
	    t->setup.tex_offset[i] = (CARD32)t->bufAddr;
	 }
      } else {
	 for ( i = maxLevel ; i >= minLevel ; i-- ) {
	    t->setup.tex_offset[i] =
	       t->image[maxLevel-i].offset + (CARD32)t->bufAddr;
	 }
      }
      /* Fix AGP texture offsets */
      if ( heap == RADEON_AGP_TEX_HEAP ) {
	 for ( i = 0 ; i < RADEON_TEX_MAXLEVELS ; i++ ) {
	    t->setup.tex_offset[i] += RADEON_AGP_TEX_OFFSET +
	       radeon_ctx->radeonScreen->agpTexOffset;
	 }
      }
#endif

      /* Force loading the new state into the hardware */
      switch ( t->bound ) {
      case 1:
	 radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_TEX0;
	 break;

      case 2:
	 radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_TEX1;
	 break;

      default:
	 return -1;
      }
   }

   /* Let the world know we've used this memory recently */
   radeonUpdateTexLRU( radeon_ctx, t );

   /* Upload any images that are new */
   if ( t->dirty_images ) {
#if 0
      int num_levels = (((t->setup.tex_size_pitch & RADEON_TEX_SIZE_MASK) >>
			 RADEON_TEX_SIZE_SHIFT) -
			((t->setup.tex_size_pitch & RADEON_TEX_MIN_SIZE_MASK) >>
			 RADEON_TEX_MIN_SIZE_SHIFT));

      for ( i = 0 ; i <= num_levels ; i++ ) {
	 if ( t->dirty_images & (1 << i) ) {
	    radeonUploadSubImage( radeon_ctx, t, i, 0, 0,
				  t->image[i].width, t->image[i].height );
	 }
      }

      radeon_ctx->setup.tex_cntl_c |= RADEON_TEX_CACHE_FLUSH;
#endif

      radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT;
   }

   t->dirty_images = 0;
   return 0;
}


/*
 * Texture combiners:
 */

#if 1
#define COLOR_COMB_DISABLE 0
#define COLOR_COMB_COPY_INPUT 0
#define COLOR_COMB_MODULATE 0
#define COLOR_COMB_MODULATE_NTEX 0
#define COLOR_COMB_ADD 0
#define COLOR_COMB_BLEND_TEX 0
#define ALPHA_COMB_DISABLE 0
#define ALPHA_COMB_COPY_INPUT 0
#define ALPHA_COMB_MODULATE 0
#define ALPHA_COMB_MODULATE_NTEX 0
#define INPUT_INTERP 0
#define INPUT_PREVIOUS 0
#else
#define COLOR_COMB_DISABLE	(RADEON_COMB_DIS |			\
				 RADEON_COLOR_FACTOR_TEX)
#define COLOR_COMB_COPY_INPUT	(RADEON_COMB_COPY_INP |			\
				 RADEON_COLOR_FACTOR_TEX)
#define COLOR_COMB_MODULATE	(RADEON_COMB_MODULATE |			\
				 RADEON_COLOR_FACTOR_TEX)
#define COLOR_COMB_MODULATE_NTEX (RADEON_COMB_MODULATE |		\
				  RADEON_COLOR_FACTOR_NTEX)
#define COLOR_COMB_ADD		(RADEON_COMB_ADD |			\
				 RADEON_COLOR_FACTOR_TEX)
#define COLOR_COMB_BLEND_TEX	(RADEON_COMB_BLEND_TEXTURE |		\
				 RADEON_COLOR_FACTOR_TEX)

#define ALPHA_COMB_DISABLE	(RADEON_COMB_ALPHA_DIS |		\
				 RADEON_ALPHA_FACTOR_TEX_ALPHA)
#define ALPHA_COMB_COPY_INPUT	(RADEON_COMB_ALPHA_COPY_INP |		\
				 RADEON_ALPHA_FACTOR_TEX_ALPHA)
#define ALPHA_COMB_MODULATE	(RADEON_COMB_ALPHA_MODULATE |		\
				 RADEON_ALPHA_FACTOR_TEX_ALPHA)
#define ALPHA_COMB_MODULATE_NTEX (RADEON_COMB_ALPHA_MODULATE |		\
				  RADEON_ALPHA_FACTOR_NTEX_ALPHA)

#define INPUT_INTERP		(RADEON_INPUT_FACTOR_INT_COLOR |	\
				 RADEON_INP_FACTOR_A_INT_ALPHA)
#define INPUT_PREVIOUS		(RADEON_INPUT_FACTOR_PREV_COLOR |	\
				 RADEON_INP_FACTOR_A_PREV_ALPHA)
#endif

static void radeonUpdateTextureStage( GLcontext *ctx, int unit )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   int source = radeon_ctx->tmu_source[unit];
   struct gl_texture_object *tObj;
   radeonTexObjPtr t;
   GLuint enabled;
   CARD32 combine;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, %d )\n",
	       __FUNCTION__, ctx, unit );
   }

   enabled = (ctx->Texture.ReallyEnabled >> (source * 4)) & TEXTURE0_ANY;
   if ( enabled != TEXTURE0_2D && enabled != TEXTURE0_1D )
      return;

   /* Only update the hardware texture state if the texture is current,
    * complete and enabled.
    */
   tObj = ctx->Texture.Unit[source].Current;
   if ( !tObj || !tObj->Complete )
      return;

   if ( ( tObj != ctx->Texture.Unit[source].CurrentD[2] ) &&
	( tObj != ctx->Texture.Unit[source].CurrentD[1] ) )
      return;

   /* We definately have a valid texture now */
   t = tObj->DriverData;

   if ( unit == 0 ) {
      combine = INPUT_INTERP;
   } else {
      combine = INPUT_PREVIOUS;
   }

   /* Set the texture environment state */
   switch ( ctx->Texture.Unit[source].EnvMode ) {
   case GL_REPLACE:
      switch ( tObj->Image[0]->Format ) {
      case GL_RGBA:
      case GL_LUMINANCE_ALPHA:
      case GL_INTENSITY:
	 combine |= (COLOR_COMB_DISABLE |
		     ALPHA_COMB_DISABLE);
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 combine |= (COLOR_COMB_DISABLE |
		     ALPHA_COMB_COPY_INPUT);
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |
		     ALPHA_COMB_DISABLE);
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   case GL_MODULATE:
      switch ( tObj->Image[0]->Format ) {
      case GL_RGBA:
      case GL_LUMINANCE_ALPHA:
      case GL_INTENSITY:
	 combine |= (COLOR_COMB_MODULATE |
		     ALPHA_COMB_MODULATE);
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 combine |= (COLOR_COMB_MODULATE |
		     ALPHA_COMB_COPY_INPUT);
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |
		     ALPHA_COMB_MODULATE);
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   case GL_DECAL:
      switch ( tObj->Image[0]->Format ) {
      case GL_RGBA:
	 combine |= (COLOR_COMB_BLEND_TEX |
		     ALPHA_COMB_COPY_INPUT);
	 break;
      case GL_RGB:
	 combine |= (COLOR_COMB_DISABLE |
		     ALPHA_COMB_COPY_INPUT);
	 break;
      case GL_ALPHA:
      case GL_LUMINANCE:
      case GL_LUMINANCE_ALPHA:
      case GL_INTENSITY:
	 /* Undefined behaviour - just copy the incoming fragment */
	 combine |= (COLOR_COMB_COPY_INPUT |
		     ALPHA_COMB_COPY_INPUT);
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   case GL_BLEND:
      switch ( tObj->Image[0]->Format ) {
      case GL_RGBA:
      case GL_LUMINANCE_ALPHA:
	 switch ( radeon_ctx->envcolor ) {
	 case 0x00000000:
	 case 0xffffffff:
	    combine |= (COLOR_COMB_MODULATE_NTEX |
			ALPHA_COMB_MODULATE);
	    break;
	 default:
	    combine |= (COLOR_COMB_MODULATE |
			ALPHA_COMB_MODULATE);
	    radeon_ctx->Fallback |= RADEON_FALLBACK_TEXTURE;
	    break;
	 }
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 switch ( radeon_ctx->envcolor ) {
	 case 0x00000000:
	 case 0xffffffff:
	    combine |= (COLOR_COMB_MODULATE_NTEX |
			ALPHA_COMB_COPY_INPUT);
	    break;
	 default:
	    combine |= (COLOR_COMB_MODULATE |
			ALPHA_COMB_COPY_INPUT);
	    radeon_ctx->Fallback |= RADEON_FALLBACK_TEXTURE;
	    break;
	 }
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |
		     ALPHA_COMB_MODULATE);
	 break;
      case GL_INTENSITY:
	 switch ( radeon_ctx->envcolor ) {
	 case 0x00000000:
	 case 0xffffffff:
	    combine |= (COLOR_COMB_MODULATE_NTEX |
			ALPHA_COMB_MODULATE_NTEX);
	    break;
	 default:
	    combine |= (COLOR_COMB_MODULATE |
			ALPHA_COMB_MODULATE);
	    radeon_ctx->Fallback |= RADEON_FALLBACK_TEXTURE;
	    break;
	 }
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   case GL_ADD:
      switch ( tObj->Image[0]->Format ) {
      case GL_RGBA:
      case GL_LUMINANCE_ALPHA:
      case GL_INTENSITY:
	 combine |= (COLOR_COMB_ADD |
		     ALPHA_COMB_MODULATE);
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 combine |= (COLOR_COMB_ADD |
		     ALPHA_COMB_COPY_INPUT);
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |
		     ALPHA_COMB_MODULATE);
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   default:
      return;
   }

#if 0
   t->setup.tex_combine_cntl = combine;
#endif
}

static void radeonUpdateTextureObject( GLcontext *ctx, int unit )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   int source = radeon_ctx->tmu_source[unit];
   struct gl_texture_object *tObj;
   radeonTexObjPtr t;
   GLuint enabled;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, %d )\n",
	       __FUNCTION__, ctx, unit );
   }

   /* Disable all texturing until it is known to be good */
#if 0
   radeon_ctx->setup.tex_cntl_c &= ~(RADEON_TEXMAP_ENABLE |
				  RADEON_SEC_TEXMAP_ENABLE);
#endif

   enabled = (ctx->Texture.ReallyEnabled >> (source * 4)) & TEXTURE0_ANY;
   if ( enabled != TEXTURE0_2D && enabled != TEXTURE0_1D ) {
      if ( enabled )
	 radeon_ctx->Fallback |= RADEON_FALLBACK_TEXTURE;
      return;
   }

   /* Only update the hardware texture state if the texture is current,
    * complete and enabled.
    */
   tObj = ctx->Texture.Unit[source].Current;
   if ( !tObj || !tObj->Complete )
      return;

   if ( ( tObj != ctx->Texture.Unit[source].CurrentD[2] ) &&
	( tObj != ctx->Texture.Unit[source].CurrentD[1] ) )
      return;

   if ( !tObj->DriverData ) {
      /* If this is the first time the texture has been used, then create
       * a new texture object for it.
       */
      radeonCreateTexObj( radeon_ctx, tObj );

      if ( !tObj->DriverData ) {
	 /* Can't create a texture object... */
	 fprintf( stderr, "%s: texture object creation failed!\n",
		  __FUNCTION__ );
	 radeon_ctx->Fallback |= RADEON_FALLBACK_TEXTURE;
	 return;
      }
   }

   /* We definately have a valid texture now */
   t = tObj->DriverData;

   /* Force the texture unit state to be loaded into the hardware */
   radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | (RADEON_UPLOAD_TEX0 << unit);

   /* Force any texture images to be loaded into the hardware */
   if ( t->dirty_images )
      radeon_ctx->dirty |= (RADEON_UPLOAD_TEX0IMAGES << unit);

   /* Bind to the given texture unit */
   radeon_ctx->CurrentTexObj[unit] = t;
   t->bound = unit + 1;

   if ( t->memBlock )
      radeonUpdateTexLRU( radeon_ctx, t );

#if 0
   if ( unit == 0 ) {
      radeon_ctx->setup.tex_cntl_c       |= RADEON_TEXMAP_ENABLE;
      radeon_ctx->setup.tex_size_pitch_c |= t->setup.tex_size_pitch << 0;
      radeon_ctx->setup.scale_3d_cntl    &= ~RADEON_TEX_CACHE_SPLIT;

      t->setup.tex_cntl &= ~RADEON_SEC_SELECT_SEC_ST;
   } else {
      t->setup.tex_cntl |=  RADEON_SEC_SELECT_SEC_ST;

      radeon_ctx->setup.tex_cntl_c       |= (RADEON_TEXMAP_ENABLE |
					  RADEON_SEC_TEXMAP_ENABLE) ;
      radeon_ctx->setup.tex_size_pitch_c |= t->setup.tex_size_pitch << 16;
      radeon_ctx->setup.scale_3d_cntl    |= RADEON_TEX_CACHE_SPLIT;
   }
#endif
}

/* Update the hardware texture state */
void radeonUpdateTextureState( GLcontext *ctx )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p ) en=0x%x\n",
	       __FUNCTION__, ctx, ctx->Texture.ReallyEnabled );
   }

   /* Clear any texturing fallbacks */
   radeon_ctx->Fallback &= ~RADEON_FALLBACK_TEXTURE;

    /* Unbind any currently bound textures */
   if ( radeon_ctx->CurrentTexObj[0] ) radeon_ctx->CurrentTexObj[0]->bound = 0;
   if ( radeon_ctx->CurrentTexObj[1] ) radeon_ctx->CurrentTexObj[1]->bound = 0;
   radeon_ctx->CurrentTexObj[0] = NULL;
   radeon_ctx->CurrentTexObj[1] = NULL;

   if ( ctx->Enabled & (TEXTURE0_3D|TEXTURE1_3D) )
      radeon_ctx->Fallback |= RADEON_FALLBACK_TEXTURE;

#if 0
   radeon_ctx->setup.tex_size_pitch_c = 0x00000000;
#endif

   radeonUpdateTextureObject( ctx, 0 );
   radeonUpdateTextureStage( ctx, 0 );

   if ( radeon_ctx->multitex ) {
      radeonUpdateTextureObject( ctx, 1 );
      radeonUpdateTextureStage( ctx, 1 );
   }
}


/* Set the texture wrap mode */
static void radeonSetTexWrap( radeonTexObjPtr t, GLenum swrap, GLenum twrap )
{
#if 0
   t->setup.tex_cntl &= ~(RADEON_TEX_CLAMP_S_MASK | RADEON_TEX_CLAMP_T_MASK);

   switch ( swrap ) {
   case GL_CLAMP:
      t->setup.tex_cntl |= RADEON_TEX_CLAMP_S_CLAMP;
      break;
   case GL_REPEAT:
      t->setup.tex_cntl |= RADEON_TEX_CLAMP_S_WRAP;
      break;
   }

   switch ( twrap ) {
   case GL_CLAMP:
      t->setup.tex_cntl |= RADEON_TEX_CLAMP_T_CLAMP;
      break;
   case GL_REPEAT:
      t->setup.tex_cntl |= RADEON_TEX_CLAMP_T_WRAP;
      break;
   }
#endif
}

/* Set the texture filter mode */
static void radeonSetTexFilter( radeonTexObjPtr t, GLenum minf, GLenum magf )
{
#if 0
   t->setup.tex_cntl &= ~(RADEON_MIN_BLEND_MASK | RADEON_MAG_BLEND_MASK);

   switch ( minf ) {
   case GL_NEAREST:
      t->setup.tex_cntl |= RADEON_MIN_BLEND_NEAREST;
      break;
   case GL_LINEAR:
      t->setup.tex_cntl |= RADEON_MIN_BLEND_LINEAR;
      break;
   case GL_NEAREST_MIPMAP_NEAREST:
      t->setup.tex_cntl |= RADEON_MIN_BLEND_MIPNEAREST;
      break;
   case GL_LINEAR_MIPMAP_NEAREST:
      t->setup.tex_cntl |= RADEON_MIN_BLEND_LINEARMIPNEAREST;
      break;
   case GL_NEAREST_MIPMAP_LINEAR:
      t->setup.tex_cntl |= RADEON_MIN_BLEND_MIPLINEAR;
      break;
   case GL_LINEAR_MIPMAP_LINEAR:
      t->setup.tex_cntl |= RADEON_MIN_BLEND_LINEARMIPLINEAR;
      break;
   }

   switch ( magf ) {
   case GL_NEAREST:
      t->setup.tex_cntl |= RADEON_MAG_BLEND_NEAREST;
      break;
   case GL_LINEAR:
      t->setup.tex_cntl |= RADEON_MAG_BLEND_LINEAR;
      break;
   }
#endif
}

/* Set the texture border color */
static void radeonSetTexBorderColor( radeonTexObjPtr t, GLubyte c[4] )
{
#if 0
   t->setup.tex_border_color = radeonPackColor( 32, c[0], c[1], c[2], c[3] );
#endif
}


/*
============================================================================

Driver functions called directly from mesa

============================================================================
*/


/* Set the texture environment state */
static void radeonDDTexEnv( GLcontext *ctx, GLenum target,
			  GLenum pname, const GLfloat *param )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   struct gl_texture_unit *texUnit;
   GLubyte c[4];
   CARD32 col;
   int bias;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %s )\n",
	       __FUNCTION__, gl_lookup_enum_by_nr( pname ) );
   }

   switch ( pname ) {
   case GL_TEXTURE_ENV_MODE:
      /* TexEnv modes are handled in UpdateTextureState */
      FLUSH_BATCH( radeon_ctx );
      radeon_ctx->new_state |= RADEON_NEW_TEXTURE | RADEON_NEW_ALPHA;
      break;

   case GL_TEXTURE_ENV_COLOR:
      texUnit = &ctx->Texture.Unit[ctx->Texture.CurrentUnit];
      FLOAT_RGBA_TO_UBYTE_RGBA( texUnit->EnvColor, c );
      col = radeonPackColor( 32, c[0], c[1], c[2], c[3] );
#if 0
      if ( radeon_ctx->setup.constant_color_c != col ) {
	 FLUSH_BATCH( radeon_ctx );
	 radeon_ctx->setup.constant_color_c = col;

	 radeon_ctx->new_state |= RADEON_NEW_TEXTURE;
      }
#endif
      break;

   case GL_TEXTURE_LOD_BIAS_EXT:
      /* GTH: This isn't exactly correct, but gives good results up to a
       * certain point.  It is better than completely ignoring the LOD
       * bias.  Unfortunately there isn't much range in the bias, the
       * spec mentions strides that vary between 0.5 and 2.0 but these
       * numbers don't seem to relate the the GL LOD bias value at all.
       */
      if ( param[0] >= 1.0 ) {
	 bias = -128;
      } else if ( param[0] >= 0.5 ) {
	 bias = -64;
      } else if ( param[0] >= 0.25 ) {
	 bias = 0;
      } else if ( param[0] >= 0.0 ) {
	 bias = 63;
      } else {
	 bias = 127;
      }
      if ( radeon_ctx->lod_bias != bias ) {
	 FLUSH_BATCH( radeon_ctx );
	 radeon_ctx->lod_bias = bias;

	 radeon_ctx->new_state |= RADEON_NEW_RENDER;
      }
      break;

   default:
      return;
   }
}

/* Upload a new texture image */
static void radeonDDTexImage( GLcontext *ctx, GLenum target,
			      struct gl_texture_object *tObj, GLint level,
			      GLint internalFormat,
			      const struct gl_texture_image *image )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   radeonTexObjPtr t;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API )
      fprintf( stderr, "%s( %p, level %d )\n", __FUNCTION__, tObj, level );

   if ( ( target != GL_TEXTURE_2D ) && ( target != GL_TEXTURE_1D ) ) return;
   if ( level >= RADEON_TEX_MAXLEVELS ) return;

   t = (radeonTexObjPtr)tObj->DriverData;
   if ( t ) {
      if ( t->bound ) FLUSH_BATCH( radeon_ctx );

      /* Destroy the old texture, and upload a new one.  The actual
       * uploading of the texture image occurs in the UploadSubImage
       * function.
       */
      radeonDestroyTexObj( radeon_ctx, t );
      radeon_ctx->new_state |= RADEON_NEW_TEXTURE;
   }
}

/* Upload a new texture sub-image */
static void radeonDDTexSubImage( GLcontext *ctx, GLenum target,
				 struct gl_texture_object *tObj, GLint level,
				 GLint xoffset, GLint yoffset,
				 GLsizei width, GLsizei height,
				 GLint internalFormat,
				 const struct gl_texture_image *image )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   radeonTexObjPtr t;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, level %d ) size: %d,%d of %d,%d\n",
	       __FUNCTION__, tObj, level, width, height,
	       image->Width, image->Height );
   }

   if ( ( target != GL_TEXTURE_2D ) && ( target != GL_TEXTURE_1D ) ) return;
   if ( level >= RADEON_TEX_MAXLEVELS ) return;

   t = (radeonTexObjPtr)tObj->DriverData;
   if ( t ) {
      if ( t->bound ) FLUSH_BATCH( radeon_ctx );

      LOCK_HARDWARE( radeon_ctx );
      radeonUploadSubImage( radeon_ctx, t, level,
			  xoffset, yoffset, width, height );
      UNLOCK_HARDWARE( radeon_ctx );

      /* Update the context state */
#if 0
      radeon_ctx->setup.tex_cntl_c |= RADEON_TEX_CACHE_FLUSH;
#endif

      radeon_ctx->new_state |= RADEON_NEW_TEXTURE;
   }
}

/* Set the texture parameter state */
static void radeonDDTexParameter( GLcontext *ctx, GLenum target,
				  struct gl_texture_object *tObj,
				  GLenum pname, const GLfloat *params )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   radeonTexObjPtr t = (radeonTexObjPtr)tObj->DriverData;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %s )\n",
	       __FUNCTION__, gl_lookup_enum_by_nr( pname ) );
   }

   if ( !t ) return;
   if ( ( target != GL_TEXTURE_2D ) && ( target != GL_TEXTURE_1D ) ) return;

   switch ( pname ) {
   case GL_TEXTURE_MIN_FILTER:
   case GL_TEXTURE_MAG_FILTER:
      if ( t->bound ) FLUSH_BATCH( radeon_ctx );
      radeonSetTexFilter( t, tObj->MinFilter, tObj->MagFilter );
      break;

   case GL_TEXTURE_WRAP_S:
   case GL_TEXTURE_WRAP_T:
      if ( t->bound ) FLUSH_BATCH( radeon_ctx );
      radeonSetTexWrap( t, tObj->WrapS, tObj->WrapT );
      break;

   case GL_TEXTURE_BORDER_COLOR:
      if ( t->bound ) FLUSH_BATCH( radeon_ctx );
      radeonSetTexBorderColor( t, tObj->BorderColor );
      break;

   default:
      return;
   }

   radeon_ctx->new_state |= RADEON_NEW_TEXTURE;
}

/* Bind a texture to the currently active texture unit */
static void radeonDDBindTexture( GLcontext *ctx, GLenum target,
				 struct gl_texture_object *tObj )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

   if ( RADEON_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p ) unit=%d\n",
	       __FUNCTION__, tObj, ctx->Texture.CurrentUnit );
   }

   FLUSH_BATCH( radeon_ctx );

   /* Unbind the old texture */
   if ( radeon_ctx->CurrentTexObj[ctx->Texture.CurrentUnit] ) {
      radeon_ctx->CurrentTexObj[ctx->Texture.CurrentUnit]->bound = 0;
      radeon_ctx->CurrentTexObj[ctx->Texture.CurrentUnit] = NULL;
   }

   /* The actualy binding occurs in the Tex[01]UpdateState function */
   radeon_ctx->new_state |= RADEON_NEW_TEXTURE;
}

/* Remove texture from AGP/local texture memory */
static void radeonDDDeleteTexture( GLcontext *ctx,
				 struct gl_texture_object *tObj )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   radeonTexObjPtr t = (radeonTexObjPtr)tObj->DriverData;

   if ( t ) {
      if ( t->bound ) {
	 FLUSH_BATCH( radeon_ctx );

	 radeon_ctx->CurrentTexObj[t->bound-1] = 0;
	 radeon_ctx->new_state|= RADEON_NEW_TEXTURE;
      }

      radeonDestroyTexObj( radeon_ctx, t );
      tObj->DriverData = NULL;
   }
}

/* Determine if a texture is currently residing in either AGP/local
 * texture memory.
 */
static GLboolean radeonDDIsTextureResident( GLcontext *ctx,
					    struct gl_texture_object *tObj )
{
   radeonTexObjPtr t = (radeonTexObjPtr)tObj->DriverData;

   return t && t->memBlock;
}

/* Initialize the driver's texture functions */
void radeonDDInitTextureFuncs( GLcontext *ctx )
{
   ctx->Driver.TexEnv			= radeonDDTexEnv;
   ctx->Driver.TexImage			= radeonDDTexImage;
   ctx->Driver.TexSubImage		= radeonDDTexSubImage;
   ctx->Driver.TexParameter		= radeonDDTexParameter;
   ctx->Driver.BindTexture		= radeonDDBindTexture;
   ctx->Driver.DeleteTexture		= radeonDDDeleteTexture;
   ctx->Driver.UpdateTexturePalette	= NULL;
   ctx->Driver.ActiveTexture		= NULL;
   ctx->Driver.IsTextureResident	= radeonDDIsTextureResident;
   ctx->Driver.PrioritizeTexture	= NULL;
}
