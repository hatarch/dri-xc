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

#ifndef _RADEON_CONTEXT_H_
#define _RADEON_CONTEXT_H_

#ifdef GLX_DIRECT_RENDERING

#include <X11/Xlibint.h>

#include "dri_mesaint.h"
#include "dri_tmm.h"

#include "xf86drm.h"
#include "xf86drmRadeon.h"

#include "types.h"

#include "radeon_sarea.h"
#include "radeon_reg.h"

struct radeon_context;
typedef struct radeon_context radeonContextRec;
typedef struct radeon_context *radeonContextPtr;

#include "radeon_lock.h"
#include "radeon_texobj.h"
#include "radeon_screen.h"

/* Flags for what context state needs to be updated */
#define RADEON_NEW_ALPHA	0x0001
#define RADEON_NEW_DEPTH	0x0002
#define RADEON_NEW_FOG		0x0004
#define RADEON_NEW_CLIP		0x0008
#define RADEON_NEW_CULL		0x0010
#define RADEON_NEW_MASKS	0x0020
#define RADEON_NEW_RENDER	0x0040
#define RADEON_NEW_WINDOW	0x0080
#define RADEON_NEW_TEXTURE	0x0100
#define RADEON_NEW_CONTEXT	0x0200
#define RADEON_NEW_ALL		0x03ff

/* Flags for software fallback cases */
#define RADEON_FALLBACK_TEXTURE		0x0001
#define RADEON_FALLBACK_DRAW_BUFFER	0x0002
#define RADEON_FALLBACK_READ_BUFFER	0x0004
#define RADEON_FALLBACK_STENCIL		0x0008
#define RADEON_FALLBACK_RENDER_MODE	0x0010
#define RADEON_FALLBACK_MULTIDRAW	0x0020
#define RADEON_FALLBACK_LOGICOP		0x0040

/* Subpixel offsets for window coordinates: */
#define SUBPIXEL_X		(-0.125F)
#define SUBPIXEL_Y		( 0.375F)

typedef void (*radeon_interp_func)( GLfloat t,
				    GLfloat *result,
				    const GLfloat *in,
				    const GLfloat *out );

struct radeon_elt_tab {
   void (*emit_unclipped_verts)( struct vertex_buffer *VB );

   void (*build_tri_verts)( radeonContextPtr radeon_ctx,
			    struct vertex_buffer *VB,
			    GLfloat *O, GLuint *elt );

   void (*interp)( GLfloat t, GLfloat *O,
		   const GLfloat *I, const GLfloat *J );

   void (*project_and_emit_verts)( radeonContextPtr radeon_ctx,
				   const GLfloat *verts,
				   GLuint *elts,
				   int nr );
};

struct radeon_context {
   GLcontext		*glCtx;		/* Mesa context */

   /* Driver and hardware state management */
   GLuint		new_state;
   GLuint		dirty;		/* Hardware state to be updated */
   radeon_context_regs_t setup;

   GLuint		vertsize;
   CARD32		vc_format;
   GLfloat		depth_scale;

   CARD32		Color;		/* Current draw color */
   CARD32		ClearColor;	/* Color used to clear color buffer */
   CARD32		ClearDepth;	/* Value used to clear depth buffer */
   CARD32		ClearStencil;	/* Value used to clear stencil */

   /* Map GL texture units onto hardware */
   GLint		multitex;
   GLint		tmu_source[2];
   GLint		tex_dest[2];
   GLuint		blend_flags;
   GLuint		envcolor;
   GLint		lod_bias;

   /* Texture object bookkeeping */
   radeonTexObjPtr	CurrentTexObj[2];
   radeonTexObj		TexObjList[RADEON_NR_TEX_HEAPS];
   radeonTexObj		SwappedOut;
   memHeap_t		*texHeap[RADEON_NR_TEX_HEAPS];
   GLint		lastTexAge[RADEON_NR_TEX_HEAPS];
   GLint		lastTexHeap;

   /* Current rendering state, fallbacks */
   points_func		PointsFunc;
   line_func		LineFunc;
   triangle_func	TriangleFunc;
   quad_func		QuadFunc;

   CARD32		IndirectTriangles;
   CARD32		Fallback;

   /* Fast path */
   GLuint		useFastPath;
   GLuint		SetupIndex;
   GLuint		SetupDone;
   GLuint		RenderIndex;
   radeon_interp_func	interp;

   /* Vertex buffers */
   GLuint		num_verts;
   drmBufPtr		vert_buf;

   /* Elt path */
   drmBufPtr		elt_buf, retained_buf;
   GLushort		*first_elt, *next_elt;
   GLfloat		*next_vert;
   GLushort		next_vert_index;
   GLushort		first_vert_index;
   struct radeon_elt_tab *elt_tab;
   GLfloat		device_matrix[16];

   /* Texture blit buffers */
   drmRadeonBlitRectPtr	BlitRects;
   drmBufPtr		*BlitBuffers;
   GLint		numBlitBuffers;

   /* CP command packets */
   CARD32		*CPbuf;		/* buffer to submit to CP */
   GLuint		CPcount;	/* number of dwords in CPbuf */
   GLint		CPtimeout;	/* number of times to loop
					   before exiting */

   /* Visual, drawable, cliprect and scissor information */
   GLint		BufferSize;	/* Bits in color buffer */
   GLint		DepthSize;	/* Bits in depth buffer */
   GLint		StencilSize;	/* Bits in stencil buffer */

   GLenum		DrawBuffer;	/* Optimize draw buffer update */
   GLint		drawOffset, drawPitch;
   GLint		drawX, drawY;
   GLint		readOffset, readPitch;
   GLint		readX, readY;

   GLuint		numClipRects;	/* Cliprects for the draw buffer */
   XF86DRIClipRectPtr	pClipRects;

   GLuint		scissor;
   XF86DRIClipRectRec	ScissorRect;	/* Current software scissor */

   /* Mirrors of some DRI state */
   Display		*display;	/* X server display */

   __DRIcontextPrivate	*driContext;	/* DRI context */
   __DRIscreenPrivate	*driScreen;	/* DRI screen */
   __DRIdrawablePrivate	*driDrawable;	/* DRI drawable bound to this ctx */

   drmContext		hHWContext;
   drmLock		*driHwLock;
   int			driFd;

   radeonScreenPtr	radeonScreen;	/* Screen private DRI data */
   RADEONSAREAPriv	*sarea;		/* Private SAREA data */

   /* Performance counters */
   GLuint		boxes;		/* Draw performance boxes */
   GLuint		hardwareWentIdle;
   GLuint		c_clears;
   GLuint		c_drawWaits;
   GLuint		c_textureSwaps;
   GLuint		c_textureBytes;
   GLuint		c_vertexBuffers;
};

#define RADEON_CONTEXT(ctx)		((radeonContextPtr)(ctx->DriverCtx))

#define RADEON_MESACTX(radeon_ctx)	((radeon_ctx)->glCtx)
#define RADEON_DRIDRAWABLE(radeon_ctx)	((radeon_ctx)->driDrawable)
#define RADEON_DRISCREEN(radeon_ctx)	((radeon_ctx)->radeonScreen->driScreen)


extern GLboolean        radeonCreateContext(Display *dpy, GLvisual *glVisual,
					    __DRIcontextPrivate *driContextPriv);
extern void             radeonDestroyContext(radeonContextPtr radeon_ctx);
extern radeonContextPtr radeonMakeCurrent(radeonContextPtr oldCtx,
					  radeonContextPtr newCtx,
					  __DRIdrawablePrivate *dPriv);


/* ================================================================
 * Debugging:
 */
#define DEBUG			0
#define DEBUG_LOCKING		0
#define ENABLE_PERF_BOXES	0

#if DEBUG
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
#endif /* _RADEON_CONTEXT_H_ */
