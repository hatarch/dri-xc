/* xf86drmMach64.h -- OS-independent header for Rage Pro DRM module
 * Created: Sun Dec 03 11:34:16 2000 by gareth@valinux.com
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
 *
 * Author:
 *	Gareth Hughes <gareth@valinux.com>
 *      Leif Delgass <ldelgass@retinalburn.net>
 */
/* $XFree86$ */

#ifndef __XF86DRM_MACH64_H__
#define __XF86DRM_MACH64_H__

/* WARNING: If you change any of these defines, make sure to change
 * the kernel include file as well (mach64_drm.h)
 */

#define DRM_MACH64_FRONT	0x1
#define DRM_MACH64_BACK		0x2
#define DRM_MACH64_DEPTH	0x4

typedef struct {
   unsigned int sarea_priv_offset;
   int is_pci;
   int pseudo_dma;

   unsigned int fb_bpp;
   unsigned int front_offset, front_pitch;
   unsigned int back_offset, back_pitch;

   unsigned int depth_bpp;
   unsigned int depth_offset, depth_pitch;

   unsigned int fb_offset;
   unsigned int mmio_offset;
   unsigned int buffers_offset;
   unsigned int agp_textures_offset;
} drmMach64Init;

extern int drmMach64InitDMA( int fd, drmMach64Init *info );

extern int drmMach64CleanupDMA( int fd );

extern int drmMach64FlushDMA( int fd );

extern int drmMach64WaitForIdle( int fd );

extern int drmMach64EngineReset( int fd );

extern int drmMach64Clear( int fd, unsigned int flags,
			   int x, int y, int w, int h,
			   unsigned int clear_color,
			   unsigned int clear_depth );

extern int drmMach64SwapBuffers( int fd );

extern int drmMach64FlushVertexBuffer( int fd, int prim, int indx,
				       int count, int discard );

extern int drmMach64TextureBlit( int fd, int indx,
				 int offset, int pitch, int format,
				 int x, int y, int width, int height );

#endif
