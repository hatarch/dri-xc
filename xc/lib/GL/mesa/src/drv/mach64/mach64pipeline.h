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

#ifndef __MACH64_PIPELINE_H__
#define __MACH64_PIPELINE_H__

#ifdef GLX_DIRECT_RENDERING

extern GLuint mach64DDRegisterPipelineStages( struct gl_pipeline_stage *out,
					const struct gl_pipeline_stage *in,
					      GLuint nr );

extern GLboolean mach64DDBuildPrecalcPipeline( GLcontext *ctx );

extern void mach64DDFastPathInit( void );
extern void mach64DDFastPath( struct vertex_buffer *VB );

#endif
#endif /* __MACH64_PIPELINE_H__ */
