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
#include "mach64_tex.h"
#include "mach64_vb.h"

#include "mmath.h"
#include "simple_list.h"
#include "enums.h"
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

/* Free all memory associated with a texture.
 */
void mach64DestroyTexObj( mach64ContextPtr mmesa, mach64TextureObjectPtr t )
{
#if ENABLE_PERF_BOXES
   /* Bump the performace counter */
   mmesa->c_textureSwaps++;
#endif
   if ( !t ) return;

   if ( t->memBlock ) {
      mmFreeMem( t->memBlock );
      t->memBlock = NULL;
   }

   if ( t->tObj )
      t->tObj->DriverData = NULL;
   if ( t->bound )
      mmesa->CurrentTexObj[t->bound-1] = NULL;

   remove_from_list( t );
   FREE( t );
}

/* Keep track of swapped out texture objects */
static void mach64SwapOutTexObj( mach64ContextPtr mmesa,
				 mach64TextureObjectPtr t )
{
#if ENABLE_PERF_BOXES
   /* Bump the performace counter */
   mmesa->c_textureSwaps++;
#endif
   if ( t->memBlock ) {
      mmFreeMem( t->memBlock );
      t->memBlock = NULL;
   }

   t->dirty = ~0;
   move_to_tail( &mmesa->SwappedOut, t );
}

/* Print out debugging information about texture LRU */
void mach64PrintLocalLRU( mach64ContextPtr mmesa, int heap )
{
   mach64TextureObjectPtr t;
   int sz = 1 << (mmesa->mach64Screen->logTextureGranularity[heap]);

   fprintf( stderr, "\nLocal LRU, heap %d:\n", heap );

   foreach( t, &mmesa->TexObjList[heap] ) {
      if ( !t->tObj ) {
	 fprintf( stderr, "Placeholder %d at 0x%x sz 0x%x\n",
		  t->memBlock->ofs / sz,
		  t->memBlock->ofs,
		  t->memBlock->size );
      } else {
	 fprintf( stderr, "Texture (bound %d) at 0x%x sz 0x%x\n",
		  t->bound,
		  t->memBlock->ofs,
		  t->memBlock->size );
      }
   }

   fprintf( stderr, "\n" );
}

void mach64PrintGlobalLRU( mach64ContextPtr mmesa, int heap )
{
   mach64_tex_region_t *list = mmesa->sarea->texList[heap];
   int i, j;

   fprintf( stderr, "\nGlobal LRU, heap %d list %p:\n", heap, list );

   for ( i = 0, j = MACH64_NR_TEX_REGIONS ; i < MACH64_NR_TEX_REGIONS ; i++ ) {
      fprintf( stderr, "list[%d] age %d next %d prev %d\n",
	       j, list[j].age, list[j].next, list[j].prev );
      j = list[j].next;
      if ( j == MACH64_NR_TEX_REGIONS ) break;
   }

   if ( j != MACH64_NR_TEX_REGIONS ) {
      fprintf( stderr, "Loop detected in global LRU\n" );
      for ( i = 0 ; i < MACH64_NR_TEX_REGIONS ; i++ ) {
	 fprintf( stderr, "list[%d] age %d next %d prev %d\n",
		  i, list[i].age, list[i].next, list[i].prev );
      }
   }

   fprintf( stderr, "\n" );
}

/* Reset the global texture LRU */
/* NOTE: This function is only called while holding the hardware lock */
static void mach64ResetGlobalLRU( mach64ContextPtr mmesa, int heap )
{
   mach64_tex_region_t *list = mmesa->sarea->texList[heap];
   int sz = 1 << mmesa->mach64Screen->logTextureGranularity[heap];
   int i;

   /* (Re)initialize the global circular LRU list.  The last element in
    * the array (MACH64_NR_TEX_REGIONS) is the sentinal.  Keeping it at
    * the end of the array allows it to be addressed rationally when
    * looking up objects at a particular location in texture memory.
    */
   for ( i = 0 ; (i+1) * sz <= mmesa->mach64Screen->textureSize[heap] ; i++ ) {
      list[i].prev = i-1;
      list[i].next = i+1;
      list[i].age = 0;
   }

   i--;
   list[0].prev = MACH64_NR_TEX_REGIONS;
   list[i].prev = i-1;
   list[i].next = MACH64_NR_TEX_REGIONS;
   list[MACH64_NR_TEX_REGIONS].prev = i;
   list[MACH64_NR_TEX_REGIONS].next = 0;
   mmesa->sarea->texAge[heap] = 0;
}

/* Update the local and glock texture LRUs */
/* NOTE: This function is only called while holding the hardware lock */
static void mach64UpdateTexLRU( mach64ContextPtr mmesa,
				mach64TextureObjectPtr t )
{
   int heap = t->heap;
   mach64_tex_region_t *list = mmesa->sarea->texList[heap];
   int log2sz = mmesa->mach64Screen->logTextureGranularity[heap];
   int start = t->memBlock->ofs >> log2sz;
   int end = (t->memBlock->ofs + t->memBlock->size - 1) >> log2sz;
   int i;

   mmesa->texAge[heap] = ++mmesa->sarea->texAge[heap];

   if ( !t->memBlock ) {
      fprintf( stderr, "no memblock\n\n" );
      return;
   }

   /* Update our local LRU */
   move_to_head( &mmesa->TexObjList[heap], t );

   /* Update the global LRU */
   for ( i = start ; i <= end ; i++ ) {
      list[i].in_use = 1;
      list[i].age = mmesa->texAge[heap];

      /* remove_from_list(i) */
      list[(GLuint)list[i].next].prev = list[i].prev;
      list[(GLuint)list[i].prev].next = list[i].next;

      /* insert_at_head(list, i) */
      list[i].prev = MACH64_NR_TEX_REGIONS;
      list[i].next = list[MACH64_NR_TEX_REGIONS].next;
      list[(GLuint)list[MACH64_NR_TEX_REGIONS].next].prev = i;
      list[MACH64_NR_TEX_REGIONS].next = i;
   }

   if ( 0 ) {
      mach64PrintGlobalLRU( mmesa, t->heap );
      mach64PrintLocalLRU( mmesa, t->heap );
   }
}

/* Update our notion of what textures have been changed since we last
   held the lock.  This pertains to both our local textures and the
   textures belonging to other clients.  Keep track of other client's
   textures by pushing a placeholder texture onto the LRU list -- these
   are denoted by (tObj == NULL). */
/* NOTE: This function is only called while holding the hardware lock */
static void mach64TexturesGone( mach64ContextPtr mmesa, int heap,
				int offset, int size, int in_use )
{
   mach64TextureObjectPtr t, tmp;

   foreach_s ( t, tmp, &mmesa->TexObjList[heap] ) {
      if ( t->memBlock->ofs >= offset + size ||
	   t->memBlock->ofs + t->memBlock->size <= offset )
	 continue;

      /* It overlaps - kick it out.  Need to hold onto the currently
       * bound objects, however.
       */
      if ( t->bound ) {
	 mach64SwapOutTexObj( mmesa, t );
      } else {
	 mach64DestroyTexObj( mmesa, t );
      }
   }

   if ( in_use ) {
      t = (mach64TextureObjectPtr) CALLOC( sizeof(*t) );
      if (!t) return;

      t->memBlock = mmAllocMem( mmesa->texHeap[heap], size, 0, offset );
      if ( !t->memBlock ) {
	 fprintf( stderr, "Couldn't alloc placeholder sz %x ofs %x\n",
		  (int)size, (int)offset );
	 mmDumpMemInfo( mmesa->texHeap[heap] );
	 return;
      }
      insert_at_head( &mmesa->TexObjList[heap], t );
   }
}

/* Update our client's shared texture state.  If another client has
   modified a region in which we have textures, then we need to figure
   out which of our textures has been removed, and update our global
   LRU. */
void mach64AgeTextures( mach64ContextPtr mmesa, int heap )
{
   ATISAREAPrivPtr sarea = mmesa->sarea;

   if ( sarea->texAge[heap] != mmesa->texAge[heap] ) {
      int sz = 1 << mmesa->mach64Screen->logTextureGranularity[heap];
      int nr = 0;
      int idx;

      /* Have to go right round from the back to ensure stuff ends up
       * LRU in our local list...  Fix with a cursor pointer.
       */
      for ( idx = sarea->texList[heap][MACH64_NR_TEX_REGIONS].prev ;
	    idx != MACH64_NR_TEX_REGIONS && nr < MACH64_NR_TEX_REGIONS ;
	    idx = sarea->texList[heap][idx].prev, nr++ )
      {
	 /* If switching texturing schemes, then the SAREA might not
	    have been properly cleared, so we need to reset the
	    global texture LRU. */
	 if ( idx * sz > mmesa->mach64Screen->textureSize[heap] ) {
	    nr = MACH64_NR_TEX_REGIONS;
	    break;
	 }

	 if ( sarea->texList[heap][idx].age > mmesa->texAge[heap] ) {
	    mach64TexturesGone( mmesa, heap, idx * sz, sz,
				sarea->texList[heap][idx].in_use );
	 }
      }

      /* If switching texturing schemes, then the SAREA might not
       * have been properly cleared, so we need to reset the
       * global texture LRU.
       */
      if ( nr == MACH64_NR_TEX_REGIONS ) {
	 mach64TexturesGone( mmesa, heap, 0,
			     mmesa->mach64Screen->textureSize[heap], 0 );
	 mach64ResetGlobalLRU( mmesa, heap );
      }

      if ( 0 ) {
	 mach64PrintGlobalLRU( mmesa, heap );
	 mach64PrintLocalLRU( mmesa, heap );
      }

      mmesa->dirty |= (MACH64_UPLOAD_CONTEXT |
		       MACH64_UPLOAD_TEX0IMAGE |
		       MACH64_UPLOAD_TEX1IMAGE);
      mmesa->texAge[heap] = sarea->texAge[heap];
   }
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


/* Upload the texture image associated with texture `t' at level `level'
   at the address relative to `start'. */
static void mach64UploadSubImage( mach64ContextPtr mmesa,
				  mach64TextureObjectPtr t, int level,
				  int x, int y, int width, int height )
{
   mach64ScreenPrivate *mach64Screen = mmesa->mach64Screen;
   __DRIscreenPrivate *sPriv = mmesa->driScreen;
   struct gl_texture_image *image;
   int dwordShift = 0;
   int format, dwords;
   CARD32 pitch, offset;
   drmBufPtr buffer;
   CARD32 *dst;
   int i;

   if ( level != 0 )
      return;

   image = t->tObj->Image[0];
   if ( !image )
      return;

   switch ( t->texelBytes ) {
   case 1: dwordShift = 2; break;
   case 2: dwordShift = 1; break;
   case 4: dwordShift = 0; break;
   }

   dwords = width * height >> dwordShift;
   offset = t->offset;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "mach64UploadSubImage: %d,%d of %d,%d at %d,%d\n",
	       width, height, image->Width, image->Height, x, y );
      fprintf( stderr, "            blit ofs: 0x%07x pitch: 0x%x dwords: %d\n",
	       (GLuint)offset, (GLint)width, dwords );
      mmDumpMemInfo( mmesa->texHeap[0] );
   }

   dst = (CARD32 *)((char *)sPriv->pFB + t->offset);

   /* Actually do the texture conversion */
   switch ( t->texelBytes ) {
   case 1:
      mach64ConvertTexture8bpp( dst, image,
				x, y, width, height, width );
	 break;
   case 2:
#if 0
      mach64ConvertTexture16bpp( dst, image,
				 x, y, width, height, image->Width );
#else
      mach64ConvertTexture16bpp( dst, image,
				 0, 0, image->Width, image->Height,
				 image->Width );
#endif
      break;
   case 4:
      mach64ConvertTexture32bpp( dst, image,
				 x, y, width, height, width );
      break;
   }

#if 0
   mmesa->new_state |= MACH64_NEW_CONTEXT;
   mmesa->dirty |= MACH64_UPLOAD_CONTEXT | MACH64_UPLOAD_MASKS;
#endif
}

/* Upload the texture images associated with texture `t'.  This might
 * require removing our own and/or other client's texture objects to
 * make room for these images.
 */
GLint mach64UploadTexImage( mach64ContextPtr mmesa, mach64TextureObjectPtr t )
{
   GLint heap;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, %p )\n",
	       __FUNCTION__, mmesa->glCtx, t );
   }

   if ( !t ) return 0;

   /* Choose the heap appropriately */
   heap = t->heap = MACH64_CARD_HEAP;
   if ( /*!mmesa->mach64Screen->IsPCI &&*/
	t->size > mmesa->mach64Screen->textureSize[heap] ) {
      heap = t->heap = MACH64_AGP_HEAP;
   }

   /* Do we need to eject LRU texture objects? */
   if ( !t->memBlock ) {
      /* Allocate a memory block on a 64-byte boundary */
      t->memBlock = mmAllocMem( mmesa->texHeap[heap], t->size, 6, 0 );

      /* Try AGP before kicking anything out of local mem */
      if ( !t->memBlock && heap == MACH64_CARD_HEAP ) {
	 t->memBlock = mmAllocMem( mmesa->texHeap[MACH64_AGP_HEAP],
				   t->size, 6, 0 );

	 if ( t->memBlock )
	    heap = t->heap = MACH64_AGP_HEAP;
      }

      /* Kick out textures until the requested texture fits */
      while ( !t->memBlock ) {
	 if ( mmesa->TexObjList[heap].prev->bound ) {
	    fprintf( stderr,
		     "mach64UploadTexImages: ran into bound texture\n" );
	    return -1;
	 }
	 if ( mmesa->TexObjList[heap].prev == &mmesa->TexObjList[heap] ) {
	    if ( 0 /*mmesa->mach64Screen->IsPCI*/ ) {
	       fprintf( stderr, "mach64UploadTexImages: upload texture "
			"failure on local texture heaps, sz=%d\n",
			t->size );
	       return -1;
	    } else if ( 0 /*heap == MACH64_CARD_HEAP*/ ) {
	       heap = t->heap = MACH64_AGP_HEAP;
	       continue;
	    } else {
	       fprintf( stderr, "mach64UploadTexImages: upload texture "
			"failure on both local and AGP texture heaps, "
			"sz=%d\n",
			t->size );
	       return -1;
	    }
	 }

	 mach64DestroyTexObj( mmesa, mmesa->TexObjList[heap].prev );

	 t->memBlock = mmAllocMem( mmesa->texHeap[heap], t->size, 6, 0 );
      }

      /* Set the base offset of the texture image */
      t->offset = mmesa->mach64Screen->textureOffset[heap] + t->memBlock->ofs;

      /* Force loading the new state into the hardware */
      mmesa->dirty |= (MACH64_UPLOAD_SCALE_3D_CNTL |
		       MACH64_UPLOAD_TEXTURE);
   }

   /* Let the world know we've used this memory recently */
   mach64UpdateTexLRU( mmesa, t );

   /* Upload any images that are new */
   if ( t->dirty ) {
      mach64WaitForIdleLocked( mmesa );
      mach64UploadSubImage( mmesa, t, 0, 0, 0,
			    t->tObj->Image[0]->Width,
			    t->tObj->Image[0]->Height );
      mach64WaitForIdleLocked( mmesa );

      mmesa->setup.tex_cntl |= MACH64_TEX_CACHE_FLUSH;
   }

   mmesa->dirty |= MACH64_UPLOAD_TEXTURE;

   t->dirty = 0;
   return 0;
}


/* ================================================================
 * Texture unit state
 */

static void mach64UpdateTextureStage( GLcontext *ctx, int unit )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   int source = mmesa->tmu_source[unit];
   struct gl_texture_object *tObj;
   mach64TextureObjectPtr t;
   GLuint enabled;
   GLuint s = mmesa->setup.scale_3d_cntl;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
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

   /* This code is from r128, but I'm leaving it here for now as
    * a reference.
    */
#if 0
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
	 combine |= (COLOR_COMB_DISABLE |		/* C = Ct            */
		     ALPHA_COMB_DISABLE);		/* A = At            */
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 combine |= (COLOR_COMB_DISABLE |		/* C = Ct            */
		     ALPHA_COMB_COPY_INPUT);		/* A = Af            */
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |		/* C = Cf            */
		     ALPHA_COMB_DISABLE);		/* A = At            */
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
	 combine |= (COLOR_COMB_MODULATE |		/* C = CfCt          */
		     ALPHA_COMB_MODULATE);		/* A = AfAt          */
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 combine |= (COLOR_COMB_MODULATE |		/* C = CfCt          */
		     ALPHA_COMB_COPY_INPUT);		/* A = Af            */
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |		/* C = Cf            */
		     ALPHA_COMB_MODULATE);		/* A = AfAt          */
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   case GL_DECAL:
      switch ( tObj->Image[0]->Format ) {
      case GL_RGBA:
	 combine |= (COLOR_COMB_BLEND_TEX |		/* C = Cf(1-At)+CtAt */
		     ALPHA_COMB_COPY_INPUT);		/* A = Af            */
	 break;
      case GL_RGB:
	 combine |= (COLOR_COMB_DISABLE |		/* C = Ct            */
		     ALPHA_COMB_COPY_INPUT);		/* A = Af            */
	 break;
      case GL_ALPHA:
      case GL_LUMINANCE:
      case GL_LUMINANCE_ALPHA:
      case GL_INTENSITY:
	 /* Undefined behaviour - just copy the incoming fragment */
	 combine |= (COLOR_COMB_COPY_INPUT |		/* C = undefined     */
		     ALPHA_COMB_COPY_INPUT);		/* A = undefined     */
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   case GL_BLEND:
      /* Catch the cases of GL_BLEND we can't handle (yet, in some cases).
       */
      if ( mmesa->blend_flags ) {
	 mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
      }
      switch ( tObj->Image[0]->Format ) {
      case GL_RGBA:
      case GL_LUMINANCE_ALPHA:
	 switch ( mmesa->env_color ) {
	 case 0x00000000:
	    combine |= (COLOR_COMB_MODULATE_NTEX |	/* C = Cf(1-Ct)      */
			ALPHA_COMB_MODULATE);		/* A = AfAt          */
	    break;
	 case 0xffffffff:
	    if ( unit == 0 ) {
	       combine |= (COLOR_COMB_MODULATE_NTEX |	/* C = Cf(1-Ct)      */
			   ALPHA_COMB_MODULATE);	/* A = AfAt          */
	    } else {
	       combine |= (COLOR_COMB_ADD |		/* C = Cf+Ct         */
			   ALPHA_COMB_COPY_INPUT);	/* A = Af            */
	    }
	    break;
	 default:
	    combine |= (COLOR_COMB_MODULATE |		/* C = fallback      */
			ALPHA_COMB_MODULATE);		/* A = fallback      */
	    mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
	    break;
	 }
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 switch ( mmesa->env_color ) {
	 case 0x00000000:
	    combine |= (COLOR_COMB_MODULATE_NTEX |	/* C = Cf(1-Ct)      */
			ALPHA_COMB_COPY_INPUT);		/* A = Af            */
	    break;
	 case 0xffffffff:
	    if ( unit == 0 ) {
	       combine |= (COLOR_COMB_MODULATE_NTEX |	/* C = Cf(1-Ct)      */
			   ALPHA_COMB_COPY_INPUT);	/* A = Af            */
	    } else {
	       combine |= (COLOR_COMB_ADD |		/* C = Cf+Ct         */
			   ALPHA_COMB_COPY_INPUT);	/* A = Af            */
	    }
	    break;
	 default:
	    combine |= (COLOR_COMB_MODULATE |		/* C = fallback      */
			ALPHA_COMB_COPY_INPUT);		/* A = fallback      */
	    mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
	    break;
	 }
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |		/* C = Cf            */
		     ALPHA_COMB_MODULATE);		/* A = AfAt          */
	 break;
      case GL_INTENSITY:
	 switch ( mmesa->env_color ) {
	 case 0x00000000:
	    combine |= (COLOR_COMB_MODULATE_NTEX |	/* C = Cf(1-Ct)      */
			ALPHA_COMB_MODULATE_NTEX);	/* A = Af(1-Ct)      */
	    break;
	 case 0x00ffffff:
	    if ( unit == 0 ) {
	       combine |= (COLOR_COMB_MODULATE_NTEX |	/* C = Cf(1-Ct)      */
			   ALPHA_COMB_MODULATE_NTEX);	/* A = Af(1-Ct)      */
	    } else {
	       combine |= (COLOR_COMB_ADD |		/* C = Cf+Ct         */
			   ALPHA_COMB_COPY_INPUT);	/* A = Af            */
	    }
	    break;
	 case 0xffffffff:
	    if ( unit == 0 ) {
	       combine |= (COLOR_COMB_MODULATE_NTEX |	/* C = Cf(1-Ct)      */
			   ALPHA_COMB_MODULATE_NTEX);	/* A = Af(1-Ct)      */
	    } else {
	       combine |= (COLOR_COMB_ADD |		/* C = Cf+Ct         */
			   ALPHA_COMB_ADD);		/* A = Af+At         */
	    }
	    break;
	 default:
	    combine |= (COLOR_COMB_MODULATE |		/* C = fallback      */
			ALPHA_COMB_MODULATE);		/* A = fallback      */
	    mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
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
	 combine |= (COLOR_COMB_ADD |			/* C = Cf+Ct         */
		     ALPHA_COMB_MODULATE);		/* A = AfAt          */
	 break;
      case GL_RGB:
      case GL_LUMINANCE:
	 combine |= (COLOR_COMB_ADD |			/* C = Cf+Ct         */
		     ALPHA_COMB_COPY_INPUT);		/* A = Af            */
	 break;
      case GL_ALPHA:
	 combine |= (COLOR_COMB_COPY_INPUT |		/* C = Cf            */
		     ALPHA_COMB_MODULATE);		/* A = AfAt          */
	 break;
      case GL_COLOR_INDEX:
      default:
	 return;
      }
      break;

   default:
      return;
   }

   t->setup.tex_combine_cntl = combine;
#endif
}

static void mach64UpdateTextureObject( GLcontext *ctx, int unit )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   int source = mmesa->tmu_source[unit];
   struct gl_texture_object *tObj;
   mach64TextureObjectPtr t;
   GLuint enabled;
   GLuint d = mmesa->setup.dp_pix_width;
   GLuint s = mmesa->setup.scale_3d_cntl;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p, %d ) really=0x%x\n",
	       __FUNCTION__, ctx, unit, ctx->Texture.ReallyEnabled );
   }

   /* Disable all texturing until it is known to be good */
   mmesa->setup.scale_3d_cntl	|=  MACH64_TEXTURE_DISABLE;
   mmesa->setup.tex_cntl	&= ~MACH64_TEXTURE_COMPOSITE;

   enabled = (ctx->Texture.ReallyEnabled >> (source * 4)) & TEXTURE0_ANY;
   if ( enabled != TEXTURE0_2D && enabled != TEXTURE0_1D ) {
      if ( enabled )
	 mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
      return;
   }

   /* Only update the hardware texture state if the texture is current,
    * complete and enabled.
    */
   tObj = ctx->Texture.Unit[source].Current;
   if ( !tObj || !tObj->Complete ) {
      mmesa->Fallback |= MACH64_FALLBACK_TEXTURE;
      return;
   }

   if ( ( tObj != ctx->Texture.Unit[source].CurrentD[2] ) &&
	( tObj != ctx->Texture.Unit[source].CurrentD[1] ) ) {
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

/* Update the hardware texture state */
void mach64UpdateTextureState( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   if ( MACH64_DEBUG & DEBUG_VERBOSE_API ) {
      fprintf( stderr, "%s( %p ) en=0x%x\n",
	       __FUNCTION__, ctx, ctx->Texture.ReallyEnabled );
   }

   /* Clear any texturing fallbacks */
   mmesa->Fallback &= ~MACH64_FALLBACK_TEXTURE;

   /* Unbind any currently bound textures */
   if ( mmesa->CurrentTexObj[0] ) mmesa->CurrentTexObj[0]->bound = 0;
   if ( mmesa->CurrentTexObj[1] ) mmesa->CurrentTexObj[1]->bound = 0;
   mmesa->CurrentTexObj[0] = NULL;
   mmesa->CurrentTexObj[1] = NULL;

   mmesa->setup.tex_size_pitch = 0x00000000;

   mach64UpdateTextureObject( ctx, 0 );
   mach64UpdateTextureStage( ctx, 0 );

   if ( mmesa->multitex ) {
      mach64UpdateTextureObject( ctx, 1 );
      mach64UpdateTextureStage( ctx, 1 );
   }

   mmesa->dirty |= (MACH64_UPLOAD_SCALE_3D_CNTL |
		    MACH64_UPLOAD_TEXTURE);
}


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
   ctx->Driver.TexImage			= mach64DDTexImage;
   ctx->Driver.TexSubImage		= mach64DDTexSubImage;
   ctx->Driver.TexParameter		= mach64DDTexParameter;
   ctx->Driver.BindTexture		= mach64DDBindTexture;
   ctx->Driver.DeleteTexture		= mach64DDDeleteTexture;
   ctx->Driver.UpdateTexturePalette	= NULL;
   ctx->Driver.ActiveTexture		= NULL;
   ctx->Driver.IsTextureResident	= mach64DDIsTextureResident;
   ctx->Driver.PrioritizeTexture	= NULL;
}
