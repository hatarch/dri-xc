/* $XFree86$ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas. 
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
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#include "r128_init.h"
#include "r128_mesa.h"
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_state.h"
#include "r128_reg.h"
#include "r128_cce.h"
#include "r128_vb.h"
#include "r128_tex.h"

#include "mmath.h"
#include "simple_list.h"

static void r128SetTexWrap(r128TexObjPtr t, GLenum srwap, GLenum twrap);
static void r128SetTexFilter(r128TexObjPtr t, GLenum minf, GLenum magf);
static void r128SetTexBorderColor(r128TexObjPtr t, GLubyte c[4]);

/* Allocate and initialize hardware state associated with texture `t' */
/* NOTE: This function is only called while holding the hardware lock */
static r128TexObjPtr r128CreateTexObj(r128ContextPtr r128ctx,
				      struct gl_texture_object *tObj)
{
    r128TexObjPtr            t;
    struct gl_texture_image *image;
    CARD32                   texFormat;
    int                      log2Pitch, log2Height, log2Size, log2MinSize;
    int                      pitch, totalSize, width;
    int                      i;

    image = tObj->Image[0];
    if (!image) return NULL; /* ERROR!!! */

    t = (r128TexObjPtr)calloc(1,sizeof(*t));
    if (!t) return NULL;     /* ERROR!!! */

    for (i = 1, log2Height = 0; i < image->Height; i *= 2) log2Height++;
    for (i = 1, log2Pitch = 0;  i < image->Width;  i *= 2) log2Pitch++;
    if (image->Width > image->Height) log2Size = log2Pitch;
    else                              log2Size = log2Height;

    pitch           = image->Width;
    t->internFormat = image->IntFormat;

    switch (image->Format) {
    case GL_LUMINANCE:
    case GL_ALPHA:
    case GL_RGB:
	if (r128ctx->r128Screen->bpp == 16 &&
	    (t->internFormat == GL_RGB || t->internFormat == 3))
	    t->internFormat = GL_RGB5;

	switch (t->internFormat) {
	case GL_RGB5: pitch *= 2; texFormat = R128_DATATYPE_RGB565;   break;
	case 3:
	case GL_RGB:
#if USE_RGB8_TEXTURES
	case GL_RGB8: pitch *= 3; texFormat = R128_DATATYPE_RGB888;   break;
#else
	case GL_RGB8: pitch *= 4; texFormat = R128_DATATYPE_ARGB8888; break;
#endif
	default:
	    /* Format not supported */
	    free(t);
	    return NULL;
	}
	break;
    case GL_LUMINANCE_ALPHA:
    case GL_INTENSITY:
    case GL_RGBA:
	if (r128ctx->r128Screen->bpp == 16 &&
	    (t->internFormat == GL_RGBA || t->internFormat == 4))
	    t->internFormat = GL_RGBA4;

	switch (t->internFormat) {
	case GL_RGB5_A1: pitch *= 2; texFormat = R128_DATATYPE_ARGB1555; break;
	case GL_RGBA4:   pitch *= 2; texFormat = R128_DATATYPE_ARGB4444; break;
	case 4:
	case GL_RGBA:
	case GL_RGBA8:   pitch *= 4; texFormat = R128_DATATYPE_ARGB8888; break;
	default:
	    /* Format not supported */
	    free(t);
	    return NULL;
	}
	break;
    case GL_COLOR_INDEX:
	switch (t->internFormat) {
	case 1:
	case GL_COLOR_INDEX:
	case GL_COLOR_INDEX8_EXT: texFormat = R128_DATATYPE_CI8; break;
	default:
	    /* Format not supported */
	    free(t);
	    return NULL;
	}
	break;
    default:
	/* ERROR!!! */
	free(t);
	return NULL;
    }

    t->dirty_images = 0;
    t->bound        = 0;
    t->tObj         = tObj;

    t->memBlock     = NULL;
    t->bufAddr      = NULL;

    totalSize = 0;
    width     = image->Width;
    for (i = 0; i <= log2Size && tObj->Image[i]; i++) {
	t->image[i].offset  = totalSize;
	t->image[i].width   = width;
	t->dirty_images    |= 1 << i;
	totalSize          += tObj->Image[i]->Height * pitch;
	pitch              /= 2;
	width              /= 2;
    }
    log2MinSize = log2Size - i + 1;

    t->totalSize    = totalSize;

    t->regs.tex_cntl         = texFormat;
    t->regs.size_pitch       = ((log2Pitch   << R128_TEX_PITCH_SHIFT)  |
				(log2Size    << R128_TEX_SIZE_SHIFT)   |
				(log2Height  << R128_TEX_HEIGHT_SHIFT) |
				(log2MinSize << R128_TEX_MIN_SIZE_SHIFT));
    t->regs.border_color     = 0x00000000;

    if (log2MinSize == log2Size ||
	log2MinSize != 0)
	t->regs.tex_cntl |= R128_MIP_MAP_DISABLE;

    r128SetTexWrap(t, tObj->WrapS, tObj->WrapT);
    r128SetTexFilter(t, tObj->MinFilter, tObj->MagFilter);
    r128SetTexBorderColor(t, tObj->BorderColor);

    tObj->DriverData = t;
    /* r128ctx->dirty |= R128_UPDATE_CONTEXT; */

    make_empty_list(t);

    return t;
}

/* Destroy hardware state associated with texture `t' */
/* NOTE: This function can be called while holding the hardware lock and
   while not holding the lock*/
void r128DestroyTexObj(r128ContextPtr r128ctx, r128TexObjPtr t)
{
    if (!t) return;

    if (t->memBlock) {
	mmFreeMem(t->memBlock);
	t->memBlock = NULL;
    }

    if (t->tObj)  t->tObj->DriverData                = NULL;
    if (t->bound) r128ctx->CurrentTexObj[t->bound-1] = NULL;

    remove_from_list(t);
    free(t);
}

/* Keep track of swapped out texture objects */
/* NOTE: This function is only called while holding the hardware lock */
static void r128SwapOutTexObj(r128ContextPtr r128ctx, r128TexObjPtr t)
{
    if (t->memBlock) {
	mmFreeMem(t->memBlock);
	t->memBlock = NULL;
    }

    t->dirty_images = ~0;
    move_to_tail(&r128ctx->SwappedOut, t);
}

/* Upload the texture image associated with texture `t' at level `level'
   at the address relative to `start'. */
/* NOTE: This function is only called while holding the hardware lock */
static void r128UploadTexLevel(r128TexObjPtr t, int level, int start)
{
    struct gl_texture_image *image;
    int                      i, j, width;

    if (level < 0 || level > R128_TEX_MAXLEVELS) return;
    if (!(image = t->tObj->Image[level]))        return;

    width = t->image[level].width;

    /* FIXME: Use HOSTDATA_BLT (type 3 packet) for texture uploads */
    /* FIXME: Add the other texture formats that we support here */
    switch (t->internFormat) {
    case GL_RGB5:
    {
	CARD16 *dst = (CARD16 *)(t->image[level].offset + t->bufAddr + start);
	CARD8  *src = (CARD8  *)image->Data;

	for (j = 0; j < image->Height; j++) {
	    for (i = 0; i < width; i++) {
		dst[i] = (((src[0] & 0xf8) << 8) |
			  ((src[1] & 0xfc) << 3) |
			  ((src[2] & 0xf8) >> 3));
		src += 3;
	    }
	    dst += width;
	}
	break;
    }
    case 3:
    case GL_RGB:
    case GL_RGB8:
    {
#if USE_RGB8_TEXTURES
	CARD8 *dst = (CARD8 *)(t->image[level].offset + t->bufAddr + start);
	CARD8 *src = (CARD8 *)image->Data;

	for (j = 0; j < image->Height; j++) {
	    for (i = 0; i < width; i++) {
		*dst++ = src[0];
		*dst++ = src[1];
		*dst++ = src[2];
		src += 3;
	    }
	}
#else
	CARD32 *dst = (CARD32 *)(t->image[level].offset + t->bufAddr + start);
	CARD8  *src = (CARD8  *)image->Data;

	for (j = 0; j < image->Height; j++) {
	    for (i = 0; i < width; i++) {
		dst[i] = ((src[0] << 16) |
			  (src[1] <<  8) |
			  (src[2] <<  0) |
			  (0xff   << 24));
		src += 3;
	    }
	    dst += width;
	}
#endif
	break;
    }
    case GL_RGB5_A1:
    {
	CARD16 *dst = (CARD16 *)(t->image[level].offset + t->bufAddr + start);
	CARD8  *src = (CARD8  *)image->Data;

	for (j = 0; j < image->Height; j++) {
	    for (i = 0; i < width; i++) {
		dst[i] = (((src[0] & 0xf8) << 7) |
			  ((src[1] & 0xf8) << 2) |
			  ((src[2] & 0xf8) >> 3) |
			  ((src[3] & 0x80) << 8));
		src += 4;
	    }
	    dst += width;
	}
	break;
    }
    case GL_RGBA4:
    {
	CARD16 *dst = (CARD16 *)(t->image[level].offset + t->bufAddr + start);
	CARD8  *src = (CARD8  *)image->Data;

	for (j = 0; j < image->Height; j++) {
	    for (i = 0; i < width; i++) {
		dst[i] = (((src[0] & 0xf0) << 4) |
			  ((src[1] & 0xf0) << 0) |
			  ((src[2] & 0xf0) >> 4) |
			  ((src[3] & 0xf0) << 8));
		src += 4;
	    }
	    dst += width;
	}
	break;
    }
    case 4:
    case GL_RGBA:
    case GL_RGBA8:
    {
	CARD32 *dst = (CARD32 *)(t->image[level].offset + t->bufAddr + start);
	CARD8  *src = (CARD8  *)image->Data;

	for (j = 0; j < image->Height; j++) {
	    for (i = 0; i < width; i++) {
		dst[i] = ((src[0] << 16) |
			  (src[1] <<  8) |
			  (src[2] <<  0) |
			  (src[3] << 24));
		src += 4;
	    }
	    dst += width;
	}
	break;
    }
    default:
	return;
    }
}

/* Reset the global texture LRU */
/* NOTE: This function is only called while holding the hardware lock */
void r128ResetGlobalLRU(r128ContextPtr r128ctx)
{
    R128TexRegion *list = r128ctx->SAREA->texList;
#if USE_AGP_TEXTURES
    int            sz   = 1 << r128ctx->r128Screen->log2AGPTexGran;
#else
    int            sz   = 1 << r128ctx->r128Screen->log2TexGran;
#endif
    int            i;

    /*
     * (Re)initialize the global circular LRU list.  The last element in
     * the array (R128_NR_TEX_REGIONS) is the sentinal.  Keeping it at
     * the end of the array allows it to be addressed rationally when
     * looking up objects at a particular location in texture memory.
     */

#if USE_AGP_TEXTURES
    for (i = 0; (i+1) * sz <= r128ctx->r128Screen->agpTexSize; i++) {
#else
    for (i = 0; (i+1) * sz <= r128ctx->r128Screen->textureSize; i++) {
#endif
	list[i].prev = i-1;
	list[i].next = i+1;
	list[i].age = 0;
    }

    i--;
    list[0].prev = R128_NR_TEX_REGIONS;
    list[i].prev = i-1;
    list[i].next = R128_NR_TEX_REGIONS;
    list[R128_NR_TEX_REGIONS].prev = i;
    list[R128_NR_TEX_REGIONS].next = 0;
    r128ctx->SAREA->texAge = 0;
}

/* Update the local and glock texture LRUs */
/* NOTE: This function is only called while holding the hardware lock */
static void r128UpdateTexLRU(r128ContextPtr r128ctx, r128TexObjPtr t)
{
    R128TexRegion *list = r128ctx->SAREA->texList;
#if USE_AGP_TEXTURES
    int   log2sz = r128ctx->r128Screen->log2AGPTexGran;
#else
    int   log2sz = r128ctx->r128Screen->log2TexGran;
#endif

    int   start  = t->memBlock->ofs >> log2sz;
    int   end    = (t->memBlock->ofs + t->memBlock->size - 1) >> log2sz;
    int   i;

    r128ctx->lastTexAge = ++r128ctx->SAREA->texAge;

    /* Update our local LRU */
    move_to_head(&r128ctx->TexObjList, t);

    /* Update the global LRU */
    for (i = start ; i <= end ; i++) {
	list[i].in_use = 1;
	list[i].age = r128ctx->lastTexAge;

	/* remove_from_list(i) */
	list[(CARD32)list[i].next].prev = list[i].prev;
	list[(CARD32)list[i].prev].next = list[i].next;

	/* insert_at_head(list, i) */
	list[i].prev = R128_NR_TEX_REGIONS;
	list[i].next = list[R128_NR_TEX_REGIONS].next;
	list[(CARD32)list[R128_NR_TEX_REGIONS].next].prev = i;
	list[R128_NR_TEX_REGIONS].next = i;
    }
}

/* Update our notion of what textures have been changed since we last
   held the lock.  This pertains to both our local textures and the
   textures belonging to other clients.  Keep track of other client's
   textures by pushing a placeholder texture onto the LRU list -- these
   are denoted by (tObj == NULL). */
/* NOTE: This function is only called while holding the hardware lock */
void r128TexturesGone(r128ContextPtr r128ctx,
		      int offset, int size, int in_use)
{
    r128TexObjPtr t, tmp;
   
    foreach_s (t, tmp, &r128ctx->TexObjList) {
	if (t->memBlock->ofs >= offset + size ||
	    t->memBlock->ofs + t->memBlock->size <= offset)
	    continue;

	/* It overlaps - kick it out.  Need to hold onto the currently
	   bound objects, however. */
	if (t->bound) r128SwapOutTexObj(r128ctx, t);
	else          r128DestroyTexObj(r128ctx, t);
    }

    if (in_use) {
	t = (r128TexObjPtr) calloc(1,sizeof(*t));
	if (!t) return;

	t->memBlock = mmAllocMem(r128ctx->texHeap, size, 0, offset);
	insert_at_head(&r128ctx->TexObjList, t);
    }
}

/* Upload the texture images associated with texture `t'.  This might
   require removing our own and/or other client's texture objects to
   make room for these images. */
/* NOTE: This function is only called while holding the hardware lock */
int r128UploadTexImages(r128ContextPtr r128ctx, r128TexObjPtr t)
{
    int i;
    int minLevel;
    int maxLevel;

    if (!t) return 0;

    /* Do we need to eject LRU texture objects? */
    if (!t->memBlock) {
	while (1) {
	    /* Allocate a memory block on a 4k boundary (1<<12 == 4096) */
	    t->memBlock = mmAllocMem(r128ctx->texHeap, t->totalSize, 12, 0);
	    if (t->memBlock) break;

	    if (r128ctx->TexObjList.prev->bound) {
		fprintf(stderr,
			"r128UploadTexImages: ran into bound texture\n");
		return -1;
	    }
	    if (r128ctx->TexObjList.prev == &(r128ctx->TexObjList)) {
		fprintf(stderr,
			"r128UploadTexImages: upload texture failure, sz=%d\n",
			t->totalSize);
		return -1;
	    }

	    r128DestroyTexObj(r128ctx, r128ctx->TexObjList.prev);
	}

	/* FIXME: Allow both local and AGP textures to co-exist. */
#if USE_AGP_TEXTURES
	t->bufAddr = (unsigned char *)r128ctx->r128Screen->agpTexStart;
#else
	t->bufAddr = (unsigned char *)(r128ctx->r128Screen->textureY *
				       r128ctx->r128Screen->fbStride +
				       r128ctx->r128Screen->textureX *
				       (r128ctx->r128Screen->bpp/8));
#endif
	t->bufAddr += t->memBlock->ofs;

	maxLevel = ((t->regs.size_pitch & R128_TEX_SIZE_MASK) >>
		    R128_TEX_SIZE_SHIFT);
	minLevel = ((t->regs.size_pitch & R128_TEX_MIN_SIZE_MASK) >>
		    R128_TEX_MIN_SIZE_SHIFT);

	/* Update the hardware's texture image addresses */
	switch (t->bound) {
	case 1:
	    if (t->regs.tex_cntl & R128_MIP_MAP_DISABLE) {
		for (i = 0; i < R128_TEX_MAXLEVELS; i++)
		    r128ctx->regs.prim_tex_offset[i] = (CARD32)t->bufAddr;
	    } else {
		for (i = maxLevel; i >= minLevel; i--)
		    r128ctx->regs.prim_tex_offset[i] =
			t->image[maxLevel-i].offset + (CARD32)t->bufAddr;
	    }
#if USE_AGP_TEXTURES
	    for (i = 0; i < R128_TEX_MAXLEVELS; i++)
		r128ctx->regs.prim_tex_offset[i] |= 0x02000000;
#endif
	    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	    r128ctx->dirty_context |= R128_CTX_TEX0STATE;
	    break;
	case 2:
	    if (t->regs.tex_cntl & R128_MIP_MAP_DISABLE) {
		for (i = 0; i < R128_TEX_MAXLEVELS; i++)
		    r128ctx->regs.sec_tex_offset[i] = (CARD32)t->bufAddr;
	    } else {
		for (i = maxLevel; i >= minLevel; i--)
		    r128ctx->regs.sec_tex_offset[i] = 
			t->image[maxLevel-i].offset + (CARD32)t->bufAddr;
	    }
#if USE_AGP_TEXTURES
	    for (i = 0; i < R128_TEX_MAXLEVELS; i++)
		r128ctx->regs.sec_tex_offset[i] |= 0x02000000;
#endif
	    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	    r128ctx->dirty_context |= R128_CTX_TEX1STATE;
	    break;
	default:
	    return -1;
	}
    }

    /* Let the world know we've used this memory recently */
    r128UpdateTexLRU(r128ctx, t);

    /* Wait for texturing to complete */
    R128CCEWaitForIdle(r128ctx->r128Screen);

    /* Upload any images that are new */
    if (t->dirty_images) {
	int num_levels = (((t->regs.size_pitch & R128_TEX_SIZE_MASK) >>
			   R128_TEX_SIZE_SHIFT) -
			  ((t->regs.size_pitch & R128_TEX_MIN_SIZE_MASK) >>
			   R128_TEX_MIN_SIZE_SHIFT));

	for (i = 0; i <= num_levels; i++)
	    if (t->dirty_images & (1<<i)) {
#if USE_AGP_TEXTURES
		r128UploadTexLevel(t, i, (int)r128ctx->r128Screen->agp);
#else
		r128UploadTexLevel(t, i, (int)r128ctx->r128Screen->fb);
#endif
	    }

	r128ctx->regs.tex_cntl_c |= R128_TEX_CACHE_FLUSH;

	r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	r128ctx->dirty_context |= R128_CTX_ENGINESTATE;

	/* FIXME: r128ctx->regs.pc_gui_ctlstat = R128_PC_FLUSH_GUI; */
	/* FIXME: r128ctx->dirty_context |= R128_CTX_FLUSH_PIX_CACHE; */
    }

    t->dirty_images = 0;
    return 0;
}

/* Update the hardware state for texture unit 0 */
/* NOTE: This function is only called while holding the hardware lock */
static void r128UpdateTex0State(r128ContextPtr r128ctx)
{
    GLcontext                *ctx = r128ctx->glCtx;
    r128TexObjPtr             t;
    struct gl_texture_object *tObj;
    int                       i;
    CARD32                    tex_size_pitch, tex_combine_cntl;

    /* Only update the hardware texture state if the texture is current,
       complete and enabled. */
    if (!(tObj = ctx->Texture.Unit[0].Current))   return;
    if (tObj != ctx->Texture.Unit[0].CurrentD[2]) return;
    if (!tObj->Complete)                          return;
    if (!(ctx->Texture.Enabled & 0x0f))           return;

    /* If this is the first time the texture has been used, then create
       a new texture object for it. */
    t = tObj->DriverData;
    if (!t) t = r128CreateTexObj(r128ctx, tObj);
    if (!t) return;

    /* Force any texture images to be loaded into the hardware */
    if (t->dirty_images) r128ctx->dirty |= R128_UPDATE_TEX0IMAGES;

    /* Bind texture to texture 0 unit */
    r128ctx->CurrentTexObj[0] = t;
    t->bound = 1;

    if (t->memBlock) r128UpdateTexLRU(r128ctx, t);

    /* Set the texture environment state */
    /* FIXME: This only works for GL_RGB and GL_RGBA right now */
    /* FIXME: Handle GL_ALPHA, GL_LIMINANCE{_ALPHA} and GL_INTENSITY */
    switch (ctx->Texture.Unit[0].EnvMode) {
    case GL_REPLACE:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_DIS                |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_DIS                |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_DIS          |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    case GL_MODULATE:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_MODULATE           |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_MODULATE           |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_MODULATE     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    case GL_DECAL:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_DIS                |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_BLEND_TEXTURE      |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    case GL_BLEND:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_BLEND_PREV         |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_BLEND_PREV         |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_INT_COLOR  |
				R128_COMB_ALPHA_MODULATE     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_INT_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    default:
	return;
    }

    tex_size_pitch  = r128ctx->regs.tex_size_pitch_c;
    tex_size_pitch &= ~R128_TEX_SIZE_PITCH_MASK;
    tex_size_pitch |= t->regs.size_pitch << R128_TEX_SIZE_PITCH_SHIFT;

    /* Set the primary texture state in r128ctx->regs */
    r128ctx->regs.prim_tex_cntl_c             = t->regs.tex_cntl;
    r128ctx->regs.prim_texture_combine_cntl_c = tex_combine_cntl;
    r128ctx->regs.tex_size_pitch_c            = tex_size_pitch;
    r128ctx->regs.prim_texture_border_color_c = t->regs.border_color;
    if (t->regs.tex_cntl & R128_MIP_MAP_DISABLE) {
	for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	    r128ctx->regs.prim_tex_offset[i] = (CARD32)t->bufAddr;
    } else {
	int maxLevel = ((t->regs.size_pitch & R128_TEX_SIZE_MASK) >>
			R128_TEX_SIZE_SHIFT);
	int minLevel = ((t->regs.size_pitch & R128_TEX_MIN_SIZE_MASK) >>
			R128_TEX_MIN_SIZE_SHIFT);
	for (i = maxLevel; i >= minLevel; i--)
	    r128ctx->regs.prim_tex_offset[i] = 
		t->image[maxLevel-i].offset + (CARD32)t->bufAddr;
    }
#if USE_AGP_TEXTURES
    for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	r128ctx->regs.prim_tex_offset[i] |= 0x02000000;
#endif

    /* Force loading the new state into the hardware */
    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
    r128ctx->dirty_context |= R128_CTX_TEX0STATE;
}

/* Update the hardware state for texture unit 1 */
/* NOTE: This function is only called while holding the hardware lock */
static void r128UpdateTex1State(r128ContextPtr r128ctx)
{
    GLcontext                *ctx = r128ctx->glCtx;
    r128TexObjPtr             t;
    struct gl_texture_object *tObj;
    int                       i;
    CARD32                    tex_size_pitch, tex_combine_cntl, tex_cntl;

    /* Only update the hardware texture state if the texture is current,
       complete and enabled. */
    if (!(tObj = ctx->Texture.Unit[1].Current))   return;
    if (tObj != ctx->Texture.Unit[1].CurrentD[2]) return;
    if (!tObj->Complete)                          return;
    if (!(ctx->Texture.Enabled & 0xf0))           return;

    /* If this is the first time the texture has been used, then create
       a new texture object for it. */
    t = tObj->DriverData;
    if (!t) t = r128CreateTexObj(r128ctx, tObj);
    if (!t) return;

    /* Force any texture images to be loaded into the hardware */
    if (t->dirty_images) r128ctx->dirty |= R128_UPDATE_TEX1IMAGES;

    /* Bind texture to texture 1 unit */
    r128ctx->CurrentTexObj[1] = t;
    t->bound = 2;

    if (t->memBlock) r128UpdateTexLRU(r128ctx, t);

    /* Set the texture environment state */
    /* FIXME: This only works for GL_RBG and GL_RGBA right now */
    /* FIXME: Handle GL_ALPHA, GL_LIMINANCE{_ALPHA} and GL_INTENSITY */
    /* FIXME: Handle when no Tex0: i.e., !(ctx->Texture.Enabled & 0x0f) */
    switch (ctx->Texture.Unit[1].EnvMode) {
    case GL_REPLACE:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_DIS                |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_DIS                |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_DIS          |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    case GL_MODULATE:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_MODULATE           |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_MODULATE           |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_MODULATE     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    case GL_DECAL:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_DIS                |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_BLEND_TEXTURE      |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    case GL_BLEND:
	switch (tObj->Image[0]->Format) {
	case GL_RGB:
	    tex_combine_cntl = (R128_COMB_BLEND_PREV         |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_COPY_INP     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_RGBA:
	    tex_combine_cntl = (R128_COMB_BLEND_PREV         |
				R128_COLOR_FACTOR_TEX        |
				R128_INPUT_FACTOR_PREV_COLOR |
				R128_COMB_ALPHA_MODULATE     |
				R128_ALPHA_FACTOR_TEX_ALPHA  |
				R128_INP_FACTOR_A_PREV_ALPHA);
	    break;
	case GL_LUMINANCE:
	case GL_ALPHA:
	case GL_LUMINANCE_ALPHA:
	case GL_INTENSITY:
	case GL_COLOR_INDEX:
	default:
	    return;
	}
	break;
    default:
	return;
    }

    tex_size_pitch  = r128ctx->regs.tex_size_pitch_c;
    tex_size_pitch &= ~R128_SEC_TEX_SIZE_PITCH_MASK;
    tex_size_pitch |= t->regs.size_pitch << R128_SEC_TEX_SIZE_PITCH_SHIFT;

    tex_cntl        = t->regs.tex_cntl | R128_SEC_SELECT_SEC_ST;

    /* Set the secondary texture state in r128ctx->regs */
    r128ctx->regs.sec_tex_cntl_c              = tex_cntl;
    r128ctx->regs.sec_tex_combine_cntl_c      = tex_combine_cntl;
    r128ctx->regs.tex_size_pitch_c            = tex_size_pitch;
    r128ctx->regs.sec_texture_border_color_c  = t->regs.border_color;
    if (t->regs.tex_cntl & R128_MIP_MAP_DISABLE) {
	for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	    r128ctx->regs.sec_tex_offset[i] = (CARD32)t->bufAddr;
    } else {
	int maxLevel = ((t->regs.size_pitch & R128_TEX_SIZE_MASK) >>
			R128_TEX_SIZE_SHIFT);
	int minLevel = ((t->regs.size_pitch & R128_TEX_MIN_SIZE_MASK) >>
			R128_TEX_MIN_SIZE_SHIFT);
	for (i = maxLevel; i >= minLevel; i--)
	    r128ctx->regs.sec_tex_offset[i] = 
		t->image[maxLevel-i].offset + (CARD32)t->bufAddr;
    }
#if USE_AGP_TEXTURES
    for (i = 0; i < R128_TEX_MAXLEVELS; i++)
	r128ctx->regs.sec_tex_offset[i] |= 0x02000000;
#endif

    /* Force loading the new state into the hardware */
    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
    r128ctx->dirty_context |= R128_CTX_TEX1STATE;
}

/* Update the hardware texture state */
/* NOTE: This function is only called while holding the hardware lock */
void r128UpdateTextureState(r128ContextPtr r128ctx)
{
    /* Unbind any currently bound textures */
    if (r128ctx->CurrentTexObj[0]) r128ctx->CurrentTexObj[0]->bound = 0;
    if (r128ctx->CurrentTexObj[1]) r128ctx->CurrentTexObj[1]->bound = 0;
    r128ctx->CurrentTexObj[0] = NULL;
    r128ctx->CurrentTexObj[1] = NULL;

    /* Update the texture unit 0/1 state */
    r128UpdateTex0State(r128ctx);
    r128UpdateTex1State(r128ctx);
}

/* Set the texture wrap mode */
static void r128SetTexWrap(r128TexObjPtr t, GLenum swrap, GLenum twrap)
{
    t->regs.tex_cntl &= ~(R128_TEX_CLAMP_S_MASK | R128_TEX_CLAMP_T_MASK);

    switch (swrap) {
    case GL_CLAMP:  t->regs.tex_cntl |= R128_TEX_CLAMP_S_CLAMP; break;
    case GL_REPEAT: t->regs.tex_cntl |= R128_TEX_CLAMP_S_WRAP;  break;
    default: /* ERROR!! */ return;
    }

    switch (twrap) {
    case GL_CLAMP:  t->regs.tex_cntl |= R128_TEX_CLAMP_T_CLAMP; break;
    case GL_REPEAT: t->regs.tex_cntl |= R128_TEX_CLAMP_T_WRAP;  break;
    default: /* ERROR!! */ return;
    }
}

/* Set the texture filter mode */
static void r128SetTexFilter(r128TexObjPtr t, GLenum minf, GLenum magf)
{
    t->regs.tex_cntl &= ~(R128_MIN_BLEND_MASK | R128_MAG_BLEND_MASK);

    switch (minf) {
    case GL_NEAREST:
	t->regs.tex_cntl |= R128_MIN_BLEND_NEAREST;
	break;
    case GL_LINEAR:
	t->regs.tex_cntl |= R128_MIN_BLEND_LINEAR;
	break;
    case GL_NEAREST_MIPMAP_NEAREST:
	t->regs.tex_cntl |= R128_MIN_BLEND_MIPNEAREST;
	break;
    case GL_LINEAR_MIPMAP_NEAREST:
	t->regs.tex_cntl |= R128_MIN_BLEND_LINEARMIPNEAREST;
	break;
    case GL_NEAREST_MIPMAP_LINEAR:
	t->regs.tex_cntl |= R128_MIN_BLEND_MIPLINEAR;
	break;
    case GL_LINEAR_MIPMAP_LINEAR:
	t->regs.tex_cntl |= R128_MIN_BLEND_LINEARMIPLINEAR;
	break;
    default: /* ERROR!! */ return;
    }

    switch (magf) {
    case GL_NEAREST:
	t->regs.tex_cntl |= R128_MAG_BLEND_NEAREST;
	break;
    case GL_LINEAR:
	t->regs.tex_cntl |= R128_MAG_BLEND_LINEAR;
	break;
    }
}

/* Set the texture border color */
static void r128SetTexBorderColor(r128TexObjPtr t, GLubyte c[4])
{
    t->regs.border_color = r128PackColor(32, c[0], c[1], c[2], c[3]);
}

/* Set the texture environment state */
static void r128DDTexEnv(GLcontext *ctx, GLenum pname, const GLfloat *param)
{
    r128ContextPtr          r128ctx = R128_CONTEXT(ctx);
    struct gl_texture_unit *texUnit;
    GLubyte                 c[4];
    CARD32                  col;
    
    switch (pname) {
    case GL_TEXTURE_ENV_MODE:
	/* TexEnv modes are handled in UpdateTextureState */
	R128_FLUSH_VB(r128ctx);
	r128ctx->dirty |= R128_UPDATE_TEXSTATE;
	break;
    case GL_TEXTURE_ENV_COLOR:
	texUnit = &ctx->Texture.Unit[ctx->Texture.CurrentUnit];
	FLOAT_RGBA_TO_UBYTE_RGBA(texUnit->EnvColor, c);
	col = r128PackColor(32, c[0], c[1], c[2], c[3]);
	if (r128ctx->regs.constant_color_c != col) {
	    R128_FLUSH_VB(r128ctx);
	    r128ctx->regs.constant_color_c = col;
	    r128ctx->dirty         |= R128_UPDATE_CONTEXT;
	    r128ctx->dirty_context |= R128_CTX_TEXENVSTATE;
	}
	break;
    default:
	return;
    }
}

/* Upload a new texture image */
static void r128DDTexImage(GLcontext *ctx, GLenum target,
			   struct gl_texture_object *tObj, GLint level,
			   GLint internalFormat,
			   const struct gl_texture_image *image)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    r128TexObjPtr  t;

    if (target != GL_TEXTURE_2D) return;
    if (level >= R128_TEX_MAXLEVELS) return;

    t = (r128TexObjPtr)tObj->DriverData;
    if (t) {
	if (t->bound) R128_FLUSH_VB(r128ctx);

	/* Destroy the old texture, and upload a new one.  The actual
           uploading of the texture image occurs in the UploadTexLevel
           function. */
	r128DestroyTexObj(r128ctx, t);
	r128ctx->dirty |= R128_UPDATE_TEXSTATE;
    }
}

/* Upload a new texture sub-image */
static void r128DDTexSubImage(GLcontext *ctx, GLenum target,
			      struct gl_texture_object *tObj, GLint level,
			      GLint xoffset, GLint yoffset,
			      GLsizei width, GLsizei height,
			      GLint internalFormat,
			      const struct gl_texture_image *image)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    r128TexObjPtr  t;

    if (target != GL_TEXTURE_2D) return;
    if (level >= R128_TEX_MAXLEVELS) return;

    t = (r128TexObjPtr)tObj->DriverData;
    if (t) {
	if (t->bound) R128_FLUSH_VB(r128ctx);

	/* Destroy the old texture, and upload a new one.  The actual
           uploading of the texture image occurs in the UploadTexLevel
           function. */
	r128DestroyTexObj(r128ctx, t);
	tObj->DriverData = NULL;
	r128ctx->dirty |= R128_UPDATE_TEXSTATE;
    }
}

/* Set the texture parameter state */
static void r128DDTexParameter(GLcontext *ctx, GLenum target,
			       struct gl_texture_object *tObj,
			       GLenum pname, const GLfloat *params)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    r128TexObjPtr  t       = (r128TexObjPtr)tObj->DriverData;

    if (!t) return;
    if (target != GL_TEXTURE_2D) return;

    switch (pname) {
    case GL_TEXTURE_MIN_FILTER:
    case GL_TEXTURE_MAG_FILTER:
	if (t->bound) R128_FLUSH_VB(r128ctx);

	r128SetTexFilter(t, tObj->MinFilter, tObj->MagFilter);
	break;

    case GL_TEXTURE_WRAP_S:
    case GL_TEXTURE_WRAP_T:
	if (t->bound) R128_FLUSH_VB(r128ctx);

	r128SetTexWrap(t, tObj->WrapS, tObj->WrapT);
	break;
  
    case GL_TEXTURE_BORDER_COLOR:
	if (t->bound) R128_FLUSH_VB(r128ctx);

	r128SetTexBorderColor(t, tObj->BorderColor);
	break;

    default:
	return;
    }

    r128ctx->dirty |= R128_UPDATE_TEXSTATE;
}

/* Bind a texture to the currently active texture unit */
static void r128DDBindTexture(GLcontext *ctx, GLenum target,
			      struct gl_texture_object *tObj)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    R128_FLUSH_VB(r128ctx);

    /* Unbind the old texture */
    if (r128ctx->CurrentTexObj[ctx->Texture.CurrentUnit]) {
	r128ctx->CurrentTexObj[ctx->Texture.CurrentUnit]->bound = 0;
	r128ctx->CurrentTexObj[ctx->Texture.CurrentUnit] = NULL;
    }

    /* The actualy binding occurs in the Tex[01]UpdateState function */
    r128ctx->dirty |= R128_UPDATE_TEXSTATE;
}

/* Remove texture from AGP/local texture memory */
static void r128DDDeleteTexture(GLcontext *ctx,
				struct gl_texture_object *tObj)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    r128TexObjPtr  t       = (r128TexObjPtr)tObj->DriverData;

    if (t) {
	if (t->bound) {
	    R128_FLUSH_VB(r128ctx);

	    r128ctx->CurrentTexObj[t->bound-1] = 0;
	    r128ctx->dirty |= R128_UPDATE_TEXSTATE;
	}

	r128DestroyTexObj(r128ctx, t);
	tObj->DriverData = NULL;
    }
}

/* Determine if a texture is currently residing in either AGP/local
   texture memory */
static GLboolean r128DDIsTextureResident(GLcontext *ctx, 
					 struct gl_texture_object *tObj)
{
    r128TexObjPtr t = (r128TexObjPtr)tObj->DriverData;

    return t && t->memBlock;
}

/* Initialize the driver's texture functions */
void r128DDInitTextureFuncs(GLcontext *ctx)
{
    ctx->Driver.TexEnv                  = r128DDTexEnv;
    ctx->Driver.TexImage                = r128DDTexImage;
    ctx->Driver.TexSubImage             = r128DDTexSubImage;
    ctx->Driver.TexParameter            = r128DDTexParameter;
    ctx->Driver.BindTexture             = r128DDBindTexture;
    ctx->Driver.DeleteTexture           = r128DDDeleteTexture;
    ctx->Driver.UpdateTexturePalette    = NULL;
    ctx->Driver.UseGlobalTexturePalette = NULL;
    ctx->Driver.ActiveTexture           = NULL;
    ctx->Driver.IsTextureResident       = r128DDIsTextureResident;
    ctx->Driver.PrioritizeTexture       = NULL;
}
