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

#ifndef __MACH64_VB_H__
#define __MACH64_VB_H__

#ifdef GLX_DIRECT_RENDERING

/* premultiply texture coordinates by homogenous coordinate */
#define MACH64_PREMULT_TEXCOORDS

/* This is endian-specific.  PPC will need to change this.
 */
typedef struct {
   GLubyte blue;
   GLubyte green;
   GLubyte red;
   GLubyte alpha;
} mach64_color_t;

/* The vertex structure.  The final tu1/tv1 values are only used in
 * multitexture modes.
 *
 * NOTE: This is not the Rage Pro vertex format, but we use a D3D-format
 * vertex for all processing, fastpath assembly etc.  Conversion to the
 * Rage Pro setup engine format is done at primitive rendering time, and
 * can have its own assembly optimized versions.
 */
typedef struct {
   GLfloat x, y, z;		/* Coordinates in screen space */
   GLfloat rhw;			/* Reciprocal homogeneous w */
   mach64_color_t color;	/* Diffuse color */
   mach64_color_t specular;	/* Specular color (alpha is fog) */
   GLfloat tu0, tv0;		/* Texture 0 coordinates */
   GLfloat tu1, tv1;		/* Texture 1 coordinates */
   GLfloat rhw2;		/* Reciprocal homogeneous w2 */
} mach64_vertex;

/* The fastpath code still expects a 16-float stride vertex.
 */
union mach64_vertex_t {
   mach64_vertex v;
   GLfloat f[16];
   CARD32 ui[16];
};

typedef union mach64_vertex_t mach64Vertex;
typedef union mach64_vertex_t *mach64VertexPtr;

typedef struct {
   mach64VertexPtr verts;
   GLvector1ui clipped_elements;
   GLint last_vert;
   void *vert_store;
   GLuint size;
} *mach64VertexBufferPtr;

#define MACH64_DRIVER_DATA(vb) ((mach64VertexBufferPtr)((vb)->driver_data))

#define MACH64_WIN_BIT		0x01
#define MACH64_RGBA_BIT		0x02
#define MACH64_FOG_BIT		0x04
#define MACH64_SPEC_BIT		0x08
#define MACH64_TEX0_BIT		0x10
#define MACH64_TEX1_BIT		0x20
#define MACH64_MAX_SETUPFUNC	0x40

extern void mach64DDSetupInit( void );

extern void mach64DDChooseRasterSetupFunc( GLcontext *ctx );
extern void mach64PrintSetupFlags( char *msg, GLuint flags );

extern void mach64DDCheckPartialRasterSetup( GLcontext *ctx,
					     struct gl_pipeline_stage *s );
extern void mach64DDPartialRasterSetup( struct vertex_buffer *VB );
extern void mach64DDDoRasterSetup( struct vertex_buffer *VB );

extern void mach64DDResizeVB( struct vertex_buffer *VB, GLuint size );
extern void mach64DDRegisterVB( struct vertex_buffer *VB );
extern void mach64DDUnregisterVB( struct vertex_buffer *VB );

#endif
#endif /* __MACH64_VB_H__ */
