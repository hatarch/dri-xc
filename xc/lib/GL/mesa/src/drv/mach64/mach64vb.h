/* $XFree86$ */ /* -*- mode: c; c-basic-offset: 3 -*- */
/*
 * DRI/Mesa Hardware Device Driver for ATI 3D Rage Pro
 * Copyright (C) 2000 Gareth Hughes
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * WITTAWAT YAMWONG, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*
 * Authors:
 *   Gareth Hughes <gareth@valinux.com>
 *
 * Based on code by:
 *   Keith Whitwell <keithw@valinux.com>
 */

#ifndef __MACH64_DD_H__
#define __MACH64_DD_H__

#ifdef GLX_DIRECT_RENDERING

#include "vb.h"
#include "types.h"

/* Color type for the vertex data.
 */
typedef struct {
   GLubyte	blue;
   GLubyte	green;
   GLubyte	red;
   GLubyte	alpha;
} mach64_color;

/* These formats DO NOT correspond to the actual hardware formats, but
 * allow us to use the fastpath assembly.  The kernel module will
 * translate the vertex buffer data to the hardware-specific format on
 * each vertex buffer flush, taking care of the conversion of x, y
 * coordinates to fixed-point integers and so on.
 */

/* Multitextured vertex type.
 */
struct mach64_vertex {
   GLfloat		x, y, z;	/* coordinates in screen space */
   GLfloat		rhw;	        /* reciprocal homogeneous w */
   mach64_color		color;		/* vertex color */
   mach64_color		specular;	/* specular color, alpha is fog */
   GLfloat		tu0, tv0;	/* texture 0 coordinates */
   GLfloat		tu1, tv1;	/* texture 1 coordinates */
   GLfloat		rhw2;	        /* reciprocal homogeneous w2 */
};

/* The fastpath code still expects a 16-float stride vertex.
 */
union mach64_vertex_t {
   struct mach64_vertex v;
   float		f[16];
   CARD32		ui[16];
};

typedef union mach64_vertex_t mach64Vertex;
typedef union mach64_vertex_t *mach64VertexPtr;


struct mach64_vertex_buffer {
   GLvector1ui		clipped_elements;
   mach64VertexPtr	verts;
   int			last_vert;
   GLuint		*primitive;
   GLuint		*next_primitive;
   void			*vert_store;
   GLuint		size;
};

typedef struct mach64_vertex_buffer *mach64VertexBufferPtr;


#define MACH64_CONTEXT( ctx )    ((mach64ContextPtr)(ctx->DriverCtx))
#define MACH64_DRIVER_DATA( vb ) ((mach64VertexBufferPtr)((vb)->driver_data))


#define MACH64_WIN_BIT		0x01
#define MACH64_RGBA_BIT		0x02
#define MACH64_FOG_BIT		0x04
#define MACH64_SPEC_BIT		0x08
#define MACH64_TEX0_BIT		0x10
#define MACH64_TEX1_BIT		0x20


extern void mach64ChooseRasterSetupFunc( GLcontext *ctx );
extern void mach64PrintSetupFlags( char *msg, GLuint flags );

extern void mach64DDDoRasterSetup( struct vertex_buffer *VB );
extern void mach64DDPartialRasterSetup( struct vertex_buffer *VB );
extern void mach64DDCheckPartialRasterSetup( GLcontext *ctx,
					     struct gl_pipeline_stage *d );

extern void mach64DDViewport( GLcontext *ctx,
			      GLint x, GLint y,
			      GLsizei width, GLsizei height );

extern void mach64DDDepthRange( GLcontext *ctx,
				GLclampd nearval, GLclampd farval );


extern void mach64DDUnregisterVB( struct vertex_buffer *VB );
extern void mach64DDRegisterVB( struct vertex_buffer *VB );
extern void mach64DDResizeVB( struct vertex_buffer *VB, GLuint size );

extern void mach64DDInitRasterSetup( void );

#endif
#endif /* __MACH64_VB_H__ */
