/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 VA Linux Systems Inc., Fremont, California.
 *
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
 * VA LINUX SYSTEMS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
 * OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
/* $XFree86$ */

/*
 * Authors:
 *	Keith Whitwell <keithw@valinux.com>
 *
 */

#ifndef MGAVB_INC
#define MGAVB_INC

#include "mtypes.h"

#define MGA_TEX1_BIT       0x1
#define MGA_TEX0_BIT       0x2	
#define MGA_RGBA_BIT       0x4
#define MGA_SPEC_BIT       0x8
#define MGA_FOG_BIT	   0x10
#define MGA_WIN_BIT        0x20
#define MGA_PTEX_BIT       0x40
#define MGA_MAX_SETUP      0x80

#define _MGA_NEW_RASTERSETUP (_NEW_TEXTURE |			\
			       _DD_NEW_SEPERATE_SPECULAR |	\
			       _DD_NEW_TRI_UNFILLED |		\
			       _DD_NEW_TRI_LIGHT_TWOSIDE |	\
			       _NEW_FOG)


#define MGA_VFMT_T0    (MGA_A|MGA_S|MGA_F)
#define MGA_VFMT_T0T1  (MGA_A|MGA_S|MGA_F|MGA_T2)

extern void mgaValidateBuildProjVerts(GLcontext *ctx,
				      GLuint start, GLuint count,
				      GLuint newinputs );

extern void mgaPrintSetupFlags(char *msg, GLuint flags );

extern void mgaInitVB( GLcontext *ctx );
extern void mgaFreeVB( GLcontext *ctx );

extern void mga_emit_contiguous_verts( GLcontext *ctx,
					GLuint start,
					GLuint count );

#endif
