/* xf86drmRadeon.h -- OS-independent header for Radeon DRM user-level
 *                    library interface
 *
 * Copyright 2000 VA Linux Systems, Inc., Fremont, California.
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
 * PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 *
 * Author: Kevin E. Martin <martin@valinux.com>
 *
 * $XFree86$
 *
 */

#ifndef _XF86DRI_RADEON_H_
#define _XF86DRI_RADEON_H_

/* WARNING: If you change any of these defines, make sure to change
 * the kernel include file as well (radeon_drm.h)
 */

#define DRM_RADEON_FRONT	0x1
#define DRM_RADEON_BACK		0x2
#define DRM_RADEON_DEPTH	0x4

typedef struct {
    int sarea_priv_offset;
    int is_pci;
    int cp_mode;
    int cp_secure;
    int agp_size;
    int ring_size;
    int usec_timeout;

    unsigned int fb_bpp;
    unsigned int front_offset, front_pitch;
    unsigned int front_x, front_y;
    unsigned int back_offset, back_pitch;
    unsigned int back_x, back_y;
    unsigned int depth_bpp;
    unsigned int depth_offset, depth_pitch;
    unsigned int depth_x, depth_y;

    unsigned int fb_offset;
    unsigned int mmio_offset;
    unsigned int ring_offset;
    unsigned int ring_rptr_offset;
    unsigned int buffers_offset;
    unsigned int agp_textures_offset;

    unsigned int agp_vm_start;
} drmRadeonInit;

typedef struct {
    int index;
    unsigned short x, y;
    unsigned short width, height;
    int padding;
} drmRadeonBlitRectRec, *drmRadeonBlitRectPtr;

extern int drmRadeonInitCP( int fd, drmRadeonInit *info );
extern int drmRadeonCleanupCP( int fd );

extern int drmRadeonStartCP( int fd );
extern int drmRadeonStopCP( int fd );
extern int drmRadeonResetCP( int fd );
extern int drmRadeonWaitForIdleCP( int fd );

extern int drmRadeonEngineReset( int fd );

extern int drmRadeonSwapBuffers( int fd );
extern int drmRadeonClear( int fd, unsigned int flags,
			   int x, int y, int w, int h,
			   unsigned int clear_color, unsigned int clear_depth,
			   unsigned int color_mask, unsigned int depth_mask );

extern int drmRadeonFlushVertexBuffer( int fd, int prim, int index,
				       int count, int discard );
extern int drmRadeonFlushIndices( int fd, int prim, int index,
				  int start, int end, int discard );

extern int drmRadeonTextureBlit( int fd, int offset, int pitch, int format,
				 drmRadeonBlitRectPtr rects, int count );

extern int drmRadeonSubmitPacket( int fd, void *buffer,
				  int *count, int flags );

#endif
