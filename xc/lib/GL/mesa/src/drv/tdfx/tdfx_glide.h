/* $XFree86$ */
/*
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
 *
 * Original rewrite:
 *    Gareth Hughes <gareth@valinux.com>, 29 Sep - 1 Oct 2000
 *
 * Authors:
 *    Gareth Hughes <gareth@valinux.com>
 */

#ifndef __TDFX_GLIDE_H__
#define __TDFX_GLIDE_H__

#ifdef GLX_DIRECT_RENDERING

#include <glide.h>
#include <g3ext.h>

extern FxI32 tdfxGlideGetInteger( FxU32 pname );
extern void tdfxGlideColorMask( GLcontext *ctx, GLboolean enable );

extern void tdfxInitGlideExtensions( void );


/* PIXEXT extension
 */
GrProc __grStencilFunc;
GrProc __grStencilMask;
GrProc __grStencilOp;
GrProc __grBufferClearExt;
GrProc __grColorMaskExt;

/* COMBINE extension
 */
GrProc __grColorCombineExt;
GrProc __grTexColorCombineExt;
GrProc __grAlphaCombineExt;
GrProc __grTexAlphaCombineExt;
GrProc __grAlphaBlendFunctionExt;
GrProc __grConstantColorValueExt;

/* Texus 2
 */
GrProc __txImgQuantize;
GrProc __txImgDequantizeFXT1;
GrProc __txErrorSetCallback;

#endif
#endif
