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

#ifndef _R128_CCEVB_H_
#define _R128_CCEVB_H_

#ifdef GLX_DIRECT_RENDERING

#include "xf86drmR128.h"

typedef struct {
    CARD32          *buf;   /* Pointer to current VB */
    int              index; /* Index of current VB */
    int              start; /* in bytes from the beginning of the VB map */
    int              size;  /* in vertices */
    int              count; /* in vertices */
    drmR128PrimType  prim;  /* Primitive type for vertices in VB */
    int              done;  /* VB has been sent to ring */
} r128CCEVertBuf, *r128CCEVertBufPtr;



/* Flush the CPU's write-combining cache */
/* FIXME: This code is both processor and compiler specific */
#define R128_FLUSH_WC_MEMORY()                                               \
    do {                                                                     \
	int xchangeDummy;                                                    \
                                                                             \
	__asm__ volatile("push %%eax ;"                                      \
			 "xchg %%eax, %0 ;"                                  \
			 "pop %%eax" : : "m" (xchangeDummy));                \
	__asm__ volatile("push %%eax ;"                                      \
			 "push %%ebx ;"                                      \
			 "push %%ecx ;"                                      \
			 "push %%edx ;"                                      \
			 "movl $0,%%eax ;"                                   \
			 "cpuid ;"                                           \
			 "pop %%edx ;"                                       \
			 "pop %%ecx ;"                                       \
			 "pop %%ebx ;"                                       \
			 "pop %%eax" : /* no outputs */ : /* no inputs */);  \
    } while (0)


/* Get a new VB from the pool of vertex buffers in AGP space */
/* NOTE: By default the primitive type for a VB is set to individual tris */
#define R128CCE_GET_NEW_VB(r128ctx)                                          \
    do {                                                                     \
	r128CCEVertBufPtr  vb    = &r128ctx->vb;                             \
	int                to    = 0;                                        \
	int                fd    = r128ctx->r128Screen->driScreen->fd;       \
	int                num;                                              \
	int                index;                                            \
	int                size;                                             \
                                                                             \
	vb->buf = NULL;                                                      \
                                                                             \
	LOCK_HARDWARE(r128ctx);                                              \
	while (!vb->buf && to++ < r128ctx->CCEtimeout) {                     \
	    /* Ask the kernel a new vertex buffer */                         \
	    num = drmR128GetVertexBuffers(fd, 1, &index, &size);             \
                                                                             \
	    if (num > 0) {                                                   \
		vb->buf   = (CARD32 *)(r128ctx->r128Screen->                 \
				       vbBufs->list[index].address);         \
		vb->index = index;                                           \
		vb->start = index*r128ctx->r128Screen->vbBufSize;            \
		vb->size  = size/sizeof(r128_vertex);                        \
		vb->count = 0;                                               \
		vb->prim  = DRM_R128_PRIM_TRI_LIST;                          \
		vb->done  = GL_FALSE;                                        \
	    }                                                                \
	}                                                                    \
	UNLOCK_HARDWARE(r128ctx);                                            \
                                                                             \
	if (!vb->buf) {                                                      \
	    (void)drmR128EngineReset(fd);                                    \
	    fprintf(stderr, "Error: Could not get new VB... exiting\n");     \
	    exit(-1);                                                        \
	}                                                                    \
    } while (0)

/* Submit a VB to the hardware for processing */
/* NOTE: This macro is only called while holding the hardware lock */
#define R128CCE_SUBMIT_VB(r128ctx)                                           \
    do {                                                                     \
	int       index = r128ctx->vb.index;                                 \
	int       size  = r128ctx->vb.count;                                 \
	int       fd    = r128ctx->r128Screen->driScreen->fd;                \
	int       to    = 0;                                                 \
	int       ret;                                                       \
	CARD32    prim;                                                      \
                                                                             \
	switch (r128ctx->vb.prim) {                                          \
	case DRM_R128_PRIM_NONE:                                             \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_NONE;                          \
	    break;                                                           \
	case DRM_R128_PRIM_POINT:                                            \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_POINT;                         \
	    break;                                                           \
	case DRM_R128_PRIM_LINE:                                             \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_LINE;                          \
	    break;                                                           \
	case DRM_R128_PRIM_POLY_LINE:                                        \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_POLY_LINE;                     \
	    break;                                                           \
	case DRM_R128_PRIM_TRI_LIST:                                         \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_TRI_LIST;                      \
	    break;                                                           \
	case DRM_R128_PRIM_TRI_FAN:                                          \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_TRI_FAN;                       \
	    break;                                                           \
	case DRM_R128_PRIM_TRI_STRIP:                                        \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_TRI_STRIP;                     \
	    break;                                                           \
	case DRM_R128_PRIM_TRI_TYPE2:                                        \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_TRI_TYPE2;                     \
	    break;                                                           \
	default:                                                             \
	    prim = R128_CCE_VC_CNTL_PRIM_TYPE_NONE;                          \
	    break;                                                           \
	}                                                                    \
                                                                             \
	/* Send the vertex buffer to the hardware */                         \
	BEGIN_CLIP_LOOP(r128ctx);                                            \
                                                                             \
	R128CCE3(R128_CCE_PACKET3_3D_RNDR_GEN_INDX_PRIM, 3);                 \
	R128CCE(r128ctx->r128Screen->vbOffset + r128ctx->vb.start);          \
	R128CCE(r128ctx->vb.count);                                          \
	R128CCE(R128_FULL_VERTEX_FORMAT);                                    \
	R128CCE(prim | R128_CCE_VC_CNTL_PRIM_WALK_LIST |                     \
		(r128ctx->vb.count << R128_CCE_VC_CNTL_NUM_SHIFT));          \
	R128CCE_SUBMIT_PACKETS();                                            \
                                                                             \
	END_CLIP_LOOP(r128ctx);                                              \
                                                                             \
	/* Tell the kernel to release the vertex buffer */                   \
	do {                                                                 \
	    ret = drmR128FlushVertexBuffers(fd, 1, &index, &size,            \
					    r128ctx->vb.prim);               \
	} while (ret < 0 && ret == -EBUSY && to++ < r128ctx->CCEtimeout);    \
	if (ret < 0) {                                                       \
	    (void)drmR128EngineReset(fd);                                    \
	    fprintf(stderr, "Error: Could not flush VB... exiting\n");       \
	    exit(-1);                                                        \
	}                                                                    \
                                                                             \
	r128ctx->vb.done = GL_TRUE;                                          \
    } while (0)

/* Flush the vertex buffer */
#define R128CCE_FLUSH_VB_LOCK(r128ctx)                                       \
    do {                                                                     \
	if (r128ctx->vb.count && !r128ctx->vb.done) {                        \
	    /* FIXME: The textures used in this VB must not be changed       \
	       until after this buffer has been processed.  ATI suggests     \
	       loading new textures via HOSTDATA command packets to          \
	       solve this problem. */                                        \
                                                                             \
	    /* FIXME: Is this _really_ needed? */                            \
	    if (!R128CCE_USE_RING_BUFFER(r128ctx->r128Screen->CCEMode))      \
		R128CCE_WAIT_FOR_IDLE_LOCK(r128ctx);                         \
                                                                             \
	    LOCK_HARDWARE(r128ctx);                                          \
	    R128CCE_SUBMIT_VB(r128ctx);                                      \
	    UNLOCK_HARDWARE(r128ctx);                                        \
	}                                                                    \
    } while (0)

/* Flush the vertex buffer (assuming we already hold the lock) */
#define R128CCE_FLUSH_VB(r128ctx)                                            \
    do {                                                                     \
	if (r128ctx->vb.count && !r128ctx->vb.done) {                        \
	    /* FIXME: The textures used in this VB must not be changed       \
	       until after this buffer has been processed.  ATI suggests     \
	       loading new textures via HOSTDATA command packets to          \
	       solve this problem. */                                        \
                                                                             \
	    /* FIXME: Is this _really_ needed? */                            \
	    if (!R128CCE_USE_RING_BUFFER(r128ctx->r128Screen->CCEMode))      \
		R128CCE_WAIT_FOR_IDLE(r128ctx);                              \
                                                                             \
	    R128CCE_SUBMIT_VB(r128ctx);                                      \
	}                                                                    \
    } while (0)

/* Reserve space in a VB to store `n' vertices, and set the pointer `p'
   to point to the next vertex in the current VB.  If adding these
   vertices to the VB would exceed the size of the VB, then flush the
   current VB, get a new one from the pool of VBs, reserve space in the
   new VB for the `n' vertices, and set the pointer `p' to point to the
   first vertex in the new VB. */
#define R128CCE_ALLOC_VB_SPACE(r128ctx, p, n)                                \
    do {                                                                     \
	r128CCEVertBufPtr  vb = &r128ctx->vb;                                \
                                                                             \
	if (vb->done) R128CCE_GET_NEW_VB(r128ctx);                           \
                                                                             \
	if (vb->count + (n) > vb->size) {                                    \
	    R128CCE_FLUSH_VB_LOCK(r128ctx);                                  \
	    R128CCE_GET_NEW_VB(r128ctx);                                     \
	}                                                                    \
                                                                             \
	(p)        = (r128_vertex *)vb->buf + vb->count;                     \
	vb->count += (n);                                                    \
    } while (0)

#endif
#endif /* _R128_CCEVB_H_ */
