/* $XFree86$ */
/*
 * Copyright 2000 ATI Technologies Inc., Markham, Ontario, 
 *                VA Linux Systems Inc., Fremont, California.
 *
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining
 * a copy of this software and associated documentation files (the
 * "Software"), to deal in the Software without restriction, including
 * without limitation on the rights to use, copy, modify, merge,
 * publish, distribute, sublicense, and/or sell copies of the Software,
 * and to permit persons to whom the Software is furnished to do so,
 * subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the
 * next paragraph) shall be included in all copies or substantial
 * portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NON-INFRINGEMENT. IN NO EVENT SHALL ATI, VA LINUX SYSTEMS AND/OR
 * THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 * OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *
 */

#ifndef _RADEON_SAREA_H_
#define _RADEON_SAREA_H_

/* WARNING: If you change any of these defines, make sure to change the
 * defines in the kernel file (radeon_drm.h) */
#ifndef __RADEON_SAREA_DEFINES__
#define __RADEON_SAREA_DEFINES__

/* What needs to be changed for the current vertex buffer?  */
#define RADEON_UPLOAD_CONTEXT		0x001
#define RADEON_UPLOAD_SETUP		0x002
#define RADEON_UPLOAD_TEX0		0x004
#define RADEON_UPLOAD_TEX1		0x008
#define RADEON_UPLOAD_TEX0IMAGES	0x010
#define RADEON_UPLOAD_TEX1IMAGES	0x020
#define RADEON_UPLOAD_CORE		0x040
#define RADEON_UPLOAD_MASKS		0x080
#define RADEON_UPLOAD_WINDOW		0x100
#define RADEON_UPLOAD_CLIPRECTS		0x200	/* handled client-side */
#define RADEON_REQUIRE_QUIESCENCE	0x400
#define RADEON_UPLOAD_ALL		0x7ff

#define RADEON_FRONT			0x1
#define RADEON_BACK			0x2
#define RADEON_DEPTH			0x4

/* Primitive types */
#define RADEON_POINTS			0x1
#define RADEON_LINES			0x2
#define RADEON_LINE_STRIP		0x3
#define RADEON_TRIANGLES		0x4
#define RADEON_TRIANGLE_FAN		0x5
#define RADEON_TRIANGLE_STRIP		0x6

/* Vertex/indirect buffer size */
#if 1
#define RADEON_BUFFER_SIZE		16384
#else
#define RADEON_BUFFER_SIZE		(128 * 1024)
#endif

/* Byte offsets for indirect buffer data */
#define RADEON_INDEX_PRIM_OFFSET	20
#define RADEON_HOSTDATA_BLIT_OFFSET	32

/* Keep these small for testing */
#define RADEON_NR_SAREA_CLIPRECTS	12

/* There are 2 heaps (local/AGP).  Each region within a heap is a
   minimum of 64k, and there are at most 64 of them per heap. */
#define RADEON_LOCAL_TEX_HEAP		0
#define RADEON_AGP_TEX_HEAP		1
#define RADEON_NR_TEX_HEAPS		2
#define RADEON_NR_TEX_REGIONS		16
#define RADEON_LOG_TEX_GRANULARITY	16

#define RADEON_NR_CONTEXT_REGS		12
#define RADEON_TEX_MAXLEVELS		11

#endif /* __RADEON_SAREA_DEFINES__ */

typedef struct {
    /* Context state - can be written in one large chunk */
    unsigned long dst_pitch_offset_c;
    unsigned long dp_gui_master_cntl_c;
    unsigned long sc_top_left_c;
    unsigned long sc_bottom_right_c;
    unsigned long z_offset_c;
    unsigned long z_pitch_c;
    unsigned long z_sten_cntl_c;
    unsigned long tex_cntl_c;
    unsigned long misc_3d_state_cntl_reg;
    unsigned long texture_clr_cmp_clr_c;
    unsigned long texture_clr_cmp_msk_c;
    unsigned long fog_color_c;

    /* Texture state */
    unsigned long tex_size_pitch_c;
    unsigned long constant_color_c;

    /* Setup state */
    unsigned long pm4_vc_fpu_setup;
    unsigned long setup_cntl;

    /* Mask state */
    unsigned long dp_write_mask;
    unsigned long sten_ref_mask_c;
    unsigned long plane_3d_mask_c;

    /* Window state */
    unsigned long window_xy_offset;

    /* Core state */
    unsigned long scale_3d_cntl;
} radeon_context_regs_t;

/* Setup registers for each texture unit */
typedef struct {
    unsigned long tex_cntl;
    unsigned long tex_combine_cntl;
    unsigned long tex_size_pitch;
    unsigned long tex_offset[RADEON_TEX_MAXLEVELS];
    unsigned long tex_border_color;
} radeon_texture_regs_t;

typedef struct {
    unsigned char next, prev;	/* indices to form a circular LRU  */
    unsigned char in_use;	/* owned by a client, or free? */
    int           age;		/* tracked by clients to update local LRU's */
} radeon_tex_region_t;

typedef struct {
    /* The channel for communication of state information to the kernel
     * on firing a vertex buffer.
     */
    radeon_context_regs_t ContextState;
    radeon_texture_regs_t TexState[RADEON_NR_TEX_HEAPS];
    unsigned int	dirty;
    unsigned int	vertsize;
    unsigned int	vc_format;

    /* The current cliprects, or a subset thereof */
    XF86DRIClipRectRec	boxes[RADEON_NR_SAREA_CLIPRECTS];
    unsigned int	nbox;

    /* Counters for throttling of rendering clients */
    unsigned int	last_frame;
    unsigned int	last_dispatch;

    /* Maintain an LRU of contiguous regions of texture space.  If you
     * think you own a region of texture memory, and it has an age
     * different to the one you set, then you are mistaken and it has
     * been stolen by another client.  If global texAge hasn't changed,
     * there is no need to walk the list.
     *
     * These regions can be used as a proxy for the fine-grained texture
     * information of other clients - by maintaining them in the same
     * lru which is used to age their own textures, clients have an
     * approximate lru for the whole of global texture space, and can
     * make informed decisions as to which areas to kick out.  There is
     * no need to choose whether to kick out your own texture or someone
     * else's - simply eject them all in LRU order.
     */
				/* Last elt is sentinal */
    radeon_tex_region_t	texList[RADEON_NR_TEX_HEAPS][RADEON_NR_TEX_REGIONS+1];
				/* last time texture was uploaded */
    int			texAge[RADEON_NR_TEX_HEAPS];

    int			ctxOwner;	/* last context to upload state */
} RADEONSAREAPriv, *RADEONSAREAPrivPtr;

#endif
