/* $XFree86: xc/programs/Xserver/hw/xfree86/drivers/ati/radeon_sarea.h,v 1.2 2001/03/21 17:02:22 dawes Exp $ */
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
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef _RADEON_SAREA_H_
#define _RADEON_SAREA_H_

/* WARNING: If you change any of these defines, make sure to change the
 * defines in the kernel file (radeon_drm.h)
 */
#ifndef __RADEON_SAREA_DEFINES__
#define __RADEON_SAREA_DEFINES__

/* What needs to be changed for the current vertex buffer?
 */
#define RADEON_UPLOAD_CONTEXT		0x00000001
#define RADEON_UPLOAD_MISC		0x00000002
#define RADEON_UPLOAD_LINE		0x00000004
#define RADEON_UPLOAD_BUMPMAP		0x00000008
#define RADEON_UPLOAD_MASKS		0x00000010
#define RADEON_UPLOAD_VIEWPORT		0x00000020
#define RADEON_UPLOAD_SETUP		0x00000040
#define RADEON_UPLOAD_TCL		0x00000080
#define RADEON_UPLOAD_TEX0		0x00000100
#define RADEON_UPLOAD_TEX1		0x00000200
#define RADEON_UPLOAD_TEX2		0x00000400
#define RADEON_UPLOAD_CONTEXT_ALL	0x000000ff
#define RADEON_UPLOAD_ALL		0x000007ff

#define RADEON_FRONT			0x1
#define RADEON_BACK			0x2
#define RADEON_DEPTH			0x4
#define RADEON_STENCIL			0x8

/* Vertex/indirect buffer size
 */
#define RADEON_BUFFER_SIZE		65536

/* Byte offsets for indirect buffer data
 */
#define RADEON_INDEX_PRIM_OFFSET	20
#define RADEON_HOSTDATA_BLIT_OFFSET	32

#define RADEON_SCRATCH_REG_OFFSET	32

/* Keep these small for testing
 */
#define RADEON_NR_SAREA_CLIPRECTS	12

/* There are 2 heaps (local/AGP).  Each region within a heap is a
 * minimum of 64k, and there are at most 32 of them per heap.
 */
#define RADEON_CARD_HEAP		0
#define RADEON_AGP_HEAP			1
#define RADEON_NR_TEX_HEAPS		2
#define RADEON_NR_TEX_REGIONS		32
#define RADEON_LOG_TEX_GRANULARITY	16

#define RADEON_MAX_TEXTURE_LEVELS	12
#define RADEON_MAX_TEXTURE_UNITS	3

/* Blits have strict offset rules.  All blit offset must be aligned on
 * a 1K-byte boundary.
 */
#define RADEON_OFFSET_SHIFT		10
#define RADEON_OFFSET_ALIGN		(1 << RADEON_OFFSET_SHIFT)
#define RADEON_OFFSET_MASK		(RADEON_OFFSET_ALIGN - 1)

#endif /* __RADEON_SAREA_DEFINES__ */



struct radeon_color_regs {
   unsigned int red;
   unsigned int green;
   unsigned int blue;
   unsigned int alpha;
};

struct radeon_context_state {
   unsigned int pp_misc;				/* 0x1c14 */
   unsigned int pp_fog_color;
   unsigned int re_solid_color;
   unsigned int rb3d_blendcntl;
   unsigned int rb3d_depthoffset;
   unsigned int rb3d_depthpitch;
   unsigned int rb3d_zstencilcntl;
   unsigned int pp_cntl;				/* 0x1c38 */
   unsigned int rb3d_cntl;
   unsigned int rb3d_coloroffset;
   unsigned int re_width_height;
   unsigned int rb3d_colorpitch;
};

struct radeon_line_state {
   unsigned int re_line_pattern;			/* 0x1cd0 */
   unsigned int re_line_state;
   unsigned int se_line_width;				/* 0x1db8 */
};

struct radeon_bumpmap_state {
   unsigned int pp_lum_matrix;				/* 0x1d00 */
   unsigned int pp_rot_matrix_0;			/* 0x1d58 */
   unsigned int pp_rot_matrix_1;
};

struct radeon_mask_state {
   unsigned int rb3d_stencilrefmask;			/* 0x1d7c */
   unsigned int rb3d_ropcntl;
   unsigned int rb3d_planemask;
};

struct radeon_viewport_state {
   unsigned int se_vport_xscale;			/* 0x1d98 */
   unsigned int se_vport_xoffset;
   unsigned int se_vport_yscale;
   unsigned int se_vport_yoffset;
   unsigned int se_vport_zscale;
   unsigned int se_vport_zoffset;
   unsigned int se_zbias_factor;
   unsigned int se_zbias_constant;
};

struct radeon_setup_state {
   unsigned int se_cntl;
   unsigned int se_cntl_status;				/* 0x2140 */
   unsigned int se_coord_fmt;				/* 0x1c50 */
};

#ifdef TCL_ENABLE
struct radeon_tcl_state {
   struct radeon_color_regs se_tcl_material_emmissive;	/* 0x2210 */
   struct radeon_color_regs se_tcl_material_ambient;
   struct radeon_color_regs se_tcl_material_diffuse;
   struct radeon_color_regs se_tcl_material_specular;
   unsigned int se_tcl_shininess;
   unsigned int se_tcl_output_vtx_fmt;
   unsigned int se_tcl_output_vtx_sel;
   unsigned int se_tcl_matrix_select_0;
   unsigned int se_tcl_matrix_select_1;
   unsigned int se_tcl_ucp_vert_blend_ctl;
   unsigned int se_tcl_texture_proc_ctl;
   unsigned int se_tcl_light_model_ctl;
   unsigned int se_tcl_per_light_ctl[4];
};
#endif

struct radeon_misc_state {
   unsigned int re_misc;
};

/* Setup registers for each texture unit
 */
struct radeon_texture_unit_state {
   unsigned int pp_txfilter;
   unsigned int pp_txformat;
   unsigned int pp_txoffset;
   unsigned int pp_txcblend;
   unsigned int pp_txablend;
   unsigned int pp_tfactor;
   unsigned int pp_border_color;
#ifdef CUBIC_ENABLE
   unsigned int pp_cubic_faces;
   unsigned int pp_cubic_offset[5];
#endif
};

typedef struct {
   unsigned char next, prev;
   unsigned char in_use;
   int age;
} radeon_tex_region_t;


typedef struct {
   struct radeon_context_state context;
   struct radeon_line_state line;
   struct radeon_bumpmap_state bumpmap;
   struct radeon_mask_state mask;
   struct radeon_viewport_state viewport;
   struct radeon_setup_state setup;
   struct radeon_misc_state misc;
   struct radeon_texture_unit_state texunit[RADEON_MAX_TEXTURE_UNITS];
   unsigned int dirty;
} radeon_state_t;

/* Space is crucial:
 */
typedef struct {
   unsigned int start;
   unsigned int finish;
   unsigned int prim:8;
   unsigned int stateidx:8;
   unsigned int numverts:16;
   unsigned int vc_format;		/* ouch */
} radeon_prim_t;

/* Really need a bigger area to hold the primitive and state data:
 */
#define RADEON_MAX_PRIMS  30
#define RADEON_MAX_STATES 2


typedef struct {
    /* The channel for communication of state information to the kernel
     * on firing a vertex buffer.
     */
    radeon_state_t state[RADEON_MAX_STATES];
    radeon_prim_t prim[RADEON_MAX_PRIMS];
    unsigned int primnr;


    /* The current cliprects, or a subset thereof
     */
    XF86DRIClipRectRec boxes[RADEON_NR_SAREA_CLIPRECTS];
    unsigned int nbox;

    /* Counters for throttling of rendering clients
     */
    unsigned int last_frame;
    unsigned int last_dispatch;
    unsigned int last_clear;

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
    radeon_tex_region_t texList[RADEON_NR_TEX_HEAPS][RADEON_NR_TEX_REGIONS+1];
				/* last time texture was uploaded */
    int texAge[RADEON_NR_TEX_HEAPS];

    int ctxOwner;		/* last context to upload state */
} RADEONSAREAPriv, *RADEONSAREAPrivPtr;

#endif
