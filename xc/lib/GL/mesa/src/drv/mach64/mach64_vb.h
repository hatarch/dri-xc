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

#include "mtypes.h"
#include "swrast/swrast.h"
#include "mach64_context.h"

/* premultiply texture coordinates by homogenous coordinate */
#define MACH64_PREMULT_TEXCOORDS

#define MACH64_DRIVER_DATA(vb) ((mach64VertexBufferPtr)((vb)->driver_data))

#define MACH64_WIN_BIT		0x01
#define MACH64_RGBA_BIT		0x02
#define MACH64_FOG_BIT		0x04
#define MACH64_SPEC_BIT		0x08
#define MACH64_TEX0_BIT		0x10
#define MACH64_TEX1_BIT		0x20
#define MACH64_MAX_SETUPFUNC	0x40

extern void mach64CheckTexSizes( GLcontext *ctx );
extern void mach64ChooseVertexState( GLcontext *ctx );

extern void mach64BuildVertices( GLcontext *ctx, GLuint start, GLuint count,
				   GLuint newinputs );

extern void mach64PrintSetupFlags(char *msg, GLuint flags );

extern void mach64InitVB( GLcontext *ctx );
extern void mach64FreeVB( GLcontext *ctx );

extern void mach64_emit_contiguous_verts( GLcontext *ctx,
					    GLuint start,
					    GLuint count );

extern void mach64_emit_indexed_verts( GLcontext *ctx,
					 GLuint start,
					 GLuint count );

extern void mach64_translate_vertex( GLcontext *ctx,
				       const mach64Vertex *src,
				       SWvertex *dst );

extern void mach64_print_vertex( GLcontext *ctx, const mach64Vertex *v );


#endif /* __MACH64_VB_H__ */
