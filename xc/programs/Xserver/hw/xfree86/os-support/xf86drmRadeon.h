/* xf86drm.h -- OS-independent header for DRM user-level library interface
 * Created: Sun Apr  9 18:16:28 2000 by kevin@precisioninsight.com
 *
 * Copyright 1999, 2000 Precision Insight, Inc., Cedar Park, Texas.
 * Copyright 2000 VA Linux Systems, Inc., Sunnyvale, California.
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

typedef struct _drmRadeonInit {
    int sarea_priv_offset;
    int is_pci;
    int cce_mode;
    int cce_fifo_size;
    int cce_secure;
    int ring_size;
    int usec_timeout;

    int fb_offset;
    int agp_ring_offset;
    int agp_read_ptr_offset;
    int agp_vertbufs_offset;
    int agp_indbufs_offset;
    int agp_textures_offset;
    int mmio_offset;
} drmRadeonInit;

typedef enum {
    DRM_RADEON_PRIM_NONE		= 0x0001,
    DRM_RADEON_PRIM_POINT		= 0x0002,
    DRM_RADEON_PRIM_LINE		= 0x0004,
    DRM_RADEON_PRIM_POLY_LINE	= 0x0008,
    DRM_RADEON_PRIM_TRI_LIST	= 0x0010,
    DRM_RADEON_PRIM_TRI_FAN	= 0x0020,
    DRM_RADEON_PRIM_TRI_STRIP	= 0x0040,
    DRM_RADEON_PRIM_TRI_TYPE2	= 0x0080
} drmRadeonPrimType;


extern int drmRadeonInitCCE(int fd, drmRadeonInit *info);
extern int drmRadeonCleanupCCE(int fd);
extern int drmRadeonEngineReset(int fd);
extern int drmRadeonEngineFlush(int fd);
extern int drmRadeonWaitForIdle(int fd);
extern int drmRadeonSubmitPacket(int fd, CARD32 *buffer, int *count,
				 int flags);
extern int drmRadeonGetVertexBuffers(int fd, int count, int *indices,
				     int *sizes);
extern int drmRadeonFlushVertexBuffers(int fd, int count, int *indices,
				       int *sizes, drmRadeonPrimType prim);

#endif
