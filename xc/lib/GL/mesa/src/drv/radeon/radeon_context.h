/* $XFree86$ */
/**************************************************************************

Copyright 2000, 2001 ATI Technologies Inc., Ontario, Canada, and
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

#ifndef __RADEON_CONTEXT_H__
#define __RADEON_CONTEXT_H__

#ifdef GLX_DIRECT_RENDERING

#include <X11/Xlibint.h>

#include "dri_mesaint.h"
#include "dri_tmm.h"

#include "xf86drm.h"
#include "xf86drmRadeon.h"

#include "mtypes.h"

#include "radeon_sarea.h"
#include "radeon_reg.h"

struct radeon_context;
typedef struct radeon_context radeonContextRec;
typedef struct radeon_context *radeonContextPtr;

#include "radeon_lock.h"
#include "radeon_texobj.h"
#include "radeon_screen.h"

/* Flags for software fallback cases */
#define RADEON_FALLBACK_TEXTURE		0x0001
#define RADEON_FALLBACK_DRAW_BUFFER	0x0002
#define RADEON_FALLBACK_READ_BUFFER	0x0004
#define RADEON_FALLBACK_STENCIL		0x0008
#define RADEON_FALLBACK_RENDER_MODE	0x0010
#define RADEON_FALLBACK_MULTIDRAW	0x0020
#define RADEON_FALLBACK_LOGICOP		0x0040


/* FIXME: This is endian-specific */
typedef struct {
   GLubyte	red;
   GLubyte	green;
   GLubyte	blue;
   GLubyte	alpha;
} radeon_color_t;

/* The vertex structure.  The final tu1/tv1 values are only used in
 * multitexture modes, and the rhw2 value is currently never used.
 */
typedef struct {
   GLfloat x, y, z;			/* Coordinates in screen space */
   GLfloat rhw;				/* Reciprocal homogeneous w */
   radeon_color_t color;		/* Diffuse color */
   radeon_color_t specular;		/* Specular color (alpha is fog) */
   GLfloat tu0, tv0;			/* Texture 0 coordinates */
   GLfloat tu1, tv1;			/* Texture 1 coordinates */
} radeon_vertex;


typedef struct {
   GLfloat x, y, z;			/* Coordinates in screen space */
   GLfloat rhw;				/* Reciprocal homogeneous w */
   radeon_color_t color;		/* Diffuse color */
   radeon_color_t specular;		/* Specular color (alpha is fog) */
   GLfloat tu0, tv0, tq0;		/* Texture 0 coordinates */
   GLfloat tu1, tv1, tq1;		/* Texture 1 coordinates */
} radeon_ptex_vertex;


typedef struct {
   GLfloat x, y, z;			/* Coordinates in screen space */
   radeon_color_t color;		/* Diffuse color */
} radeon_tiny_vertex;

/* The size of this union is no longer of relevence:
 */
union radeon_vertex_t {
   radeon_vertex v;
   radeon_tiny_vertex tv;
   radeon_ptex_vertex pv;
   GLfloat f[16];
   GLuint ui[16];
   GLubyte ub4[16][4];
};


typedef union radeon_vertex_t radeonVertex;
typedef union radeon_vertex_t *radeonVertexPtr;


typedef void (*radeon_tri_func)( radeonContextPtr, 
				 radeonVertex *,
				 radeonVertex *,
				 radeonVertex * );

typedef void (*radeon_line_func)( radeonContextPtr, 
				  radeonVertex *,
				  radeonVertex * );

typedef void (*radeon_point_func)( radeonContextPtr,
				   radeonVertex * );


struct radeon_texunit {
   radeonTexObjPtr texobj;
   GLenum last_image_fmt;
   GLenum last_env_mode;
   GLuint pp_txcblend;
   GLuint pp_txablend;
   GLuint pp_tfactor;
   GLuint pp_txfilter;
};



struct radeon_context {
   GLcontext *glCtx;			/* Mesa context */

   /* Driver and hardware state management
    */
   GLuint dirty;			/* Hardware state to be updated */
   radeon_context_state_t s_context;
   radeon_line_state_t s_line;
   radeon_bumpmap_state_t s_bumpmap;
   radeon_mask_state_t s_mask;
   radeon_viewport_state_t s_viewport;
   radeon_setup_state_t s_setup;
   radeon_misc_state_t s_misc;

   /* Map GL texture units onto hardware
    */
   struct radeon_texunit texunit[RADEON_MAX_TEXTURE_UNITS];

   CARD32 ClearColor;			/* Color used to clear color buffer */
   CARD32 ClearDepth;			/* Value used to clear depth buffer */
   CARD32 ClearStencil;			/* Value used to clear stencil */
   GLfloat depth_scale;


   /* Texture object bookkeeping
    */
   radeonTexObj TexObjList[RADEON_NR_TEX_HEAPS];
   radeonTexObj SwappedOut;
   memHeap_t *texHeap[RADEON_NR_TEX_HEAPS];
   GLint lastTexAge[RADEON_NR_TEX_HEAPS];
   GLint lastTexHeap;

   /* Fallback rasterization functions 
    */
   radeon_point_func draw_point;
   radeon_line_func draw_line;
   radeon_tri_func draw_tri;

   /* Rasterization and vertex state:
    */ 
   GLuint NewGLState;
   GLuint Fallback;
   GLuint SetupIndex;
   GLuint SetupNewInputs;
   GLuint RenderIndex;
   GLuint vertsize;
   GLuint vertex_stride_shift;
   GLuint vc_format;
   GLuint num_verts;
   radeonVertex *verts;		

   /* Vertex buffers
    */
   drmBufPtr  vertex_buffer;
   drmBufPtr  retained_buffer;
   char *vertex_addr;
   GLuint vertex_low;
   GLuint vertex_high;
   GLuint vertex_last_prim;
   GLuint vb_offset;
   

   /* This will become a per-client shared mapping.  For now it just
    * lives here.
    */
   radeonTexObjPtr state_tex[2][RADEON_MAX_STATES];
   radeon_state_t state[RADEON_MAX_STATES];
   radeon_prim_t prim[RADEON_MAX_PRIMS];
   GLuint primnr;
   GLuint statenr;
   GLboolean upload_cliprects;

   GLuint hw_primitive;
   GLenum render_primitive;

   /* Page flipping
    */
   GLuint doPageFlip;
   GLuint currentPage;

   /* Drawable, cliprect and scissor information
    */
   GLenum DrawBuffer;			/* Optimize draw buffer update */
   GLint drawOffset, drawPitch;
   GLint readOffset, readPitch;

   GLuint numClipRects;			/* Cliprects for the draw buffer */
   XF86DRIClipRectPtr pClipRects;
   GLuint lastStamp;

   GLuint scissor;
   XF86DRIClipRectRec scissor_rect;	/* Current software scissor */

   /* Mirrors of some DRI state
    */
   Display *display;			/* X server display */

   __DRIcontextPrivate	*driContext;	/* DRI context */
   __DRIscreenPrivate	*driScreen;	/* DRI screen */
   __DRIdrawablePrivate	*driDrawable;	/* DRI drawable bound to this ctx */

   drmContext hHWContext;
   drmLock *driHwLock;
   int driFd;

   radeonScreenPtr radeonScreen;	/* Screen private DRI data */
   RADEONSAREAPrivPtr sarea;		/* Private SAREA data */

   /* Performance counters
    */
   GLuint boxes;			/* Draw performance boxes */
   GLuint hardwareWentIdle;
   GLuint c_clears;
   GLuint c_drawWaits;
   GLuint c_textureSwaps;
   GLuint c_textureBytes;
   GLuint c_vertexBuffers;
};

#define RADEON_CONTEXT(ctx)		((radeonContextPtr)(ctx->DriverCtx))

extern GLboolean radeonCreateContext( Display *dpy, GLvisual *glVisual,
				      __DRIcontextPrivate *driContextPriv );
extern void radeonDestroyContext( radeonContextPtr rmesa );
extern radeonContextPtr radeonMakeCurrent( radeonContextPtr oldCtx,
					   radeonContextPtr newCtx,
					   __DRIdrawablePrivate *dPriv );

extern void radeon_print_vertex( GLcontext *ctx, const radeonVertex *v );


/* ================================================================
 * Debugging:
 */
#define DO_DEBUG		0

#if DO_DEBUG
extern int RADEON_DEBUG;
#else
#define RADEON_DEBUG		0
#endif

#define DEBUG_ALWAYS_SYNC	0x01
#define DEBUG_VERBOSE_API	0x02
#define DEBUG_VERBOSE_MSG	0x04
#define DEBUG_VERBOSE_LRU	0x08
#define DEBUG_VERBOSE_DRI	0x10
#define DEBUG_VERBOSE_IOCTL	0x20
#define DEBUG_VERBOSE_2D	0x40

#endif
#endif /* __RADEON_CONTEXT_H__ */
