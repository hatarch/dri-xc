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

#ifndef __MACH64_SCREEN_H__
#define __MACH64_SCREEN_H__

#ifdef GLX_DIRECT_RENDERING

typedef struct {
   drmHandle handle;			/* Handle to the DRM region */
   drmSize size;			/* Size of the DRM region */
   unsigned char *map;			/* Mapping of the DRM region */
} mach64RegionRec, *mach64RegionPtr;

typedef struct {
   int chipset;
   int width;
   int height;
   int mem;
   int cpp;

   unsigned int	frontOffset;
   unsigned int frontPitch;
   unsigned int	backOffset;
   unsigned int backPitch;

   unsigned int	depthOffset;
   unsigned int depthPitch;

   int agpMode;

   int numTexHeaps;
   int textureOffset[MACH64_NR_TEX_HEAPS];
   int textureSize[MACH64_NR_TEX_HEAPS];
   int logTextureGranularity[MACH64_NR_TEX_HEAPS];

   mach64RegionRec mmio;
   mach64RegionRec buffers;
   mach64RegionRec agpTextures;

   __DRIscreenPrivate *sPriv;
   drmBufMapPtr bufs;

} mach64ScreenPrivate;

extern mach64ScreenPrivate *mach64CreateScreen( __DRIscreenPrivate *sPriv );
extern void mach64DestroyScreen( __DRIscreenPrivate *sPriv );

#endif
#endif /* __MACH64_SCREEN_H__ */
