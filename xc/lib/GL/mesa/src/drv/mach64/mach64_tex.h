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

#ifndef __MACH64_TEX_H__
#define __MACH64_TEX_H__

#ifdef GLX_DIRECT_RENDERING

extern void mach64UpdateTextureState( GLcontext *ctx );

extern void mach64SwapOutTexObj( mach64ContextPtr mach64ctx,
				 mach64TextureObjectPtr t );

extern int mach64UploadTexImage( mach64ContextPtr mach64ctx,
				 mach64TextureObjectPtr t );

extern void mach64AgeTextures( mach64ContextPtr mach64ctx, int heap );
extern void mach64DestroyTexObj( mach64ContextPtr mach64ctx,
				 mach64TextureObjectPtr t );

extern void mach64UpdateTexLRU( mach64ContextPtr mach64ctx,
				mach64TextureObjectPtr t );

extern void mach64PrintLocalLRU( mach64ContextPtr mach64ctx, int heap );
extern void mach64PrintGlobalLRU( mach64ContextPtr mach64ctx, int heap );

extern void mach64EmitTexStateLocked( mach64ContextPtr mmesa,
				      mach64TextureObjectPtr t0,
				      mach64TextureObjectPtr t1 );

extern void mach64DDInitTextureFuncs( GLcontext *ctx );

#endif
#endif
