/* $XFree86$ */ /* -*- mode: c; c-basic-offset: 4 -*- */
/*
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

/*
 * Authors:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __MACH64_SAREA_H__
#define __MACH64_SAREA_H__

/* WARNING: If you change any of these defines, make sure to change the
 * defines in the kernel file (mach64_drm.h)
 */
#ifndef __MACH64_SAREA_DEFINES__
#define __MACH64_SAREA_DEFINES__

/* What needs to be changed for the current vertex buffer?
 */
#define MACH64_UPLOAD_CONTEXT		0x001
#define MACH64_UPLOAD_SETUP		0x002
#define MACH64_UPLOAD_TEX0		0x004
#define MACH64_UPLOAD_TEX1		0x008
#define MACH64_UPLOAD_TEX0IMAGES	0x010
#define MACH64_UPLOAD_TEX1IMAGES	0x020
#define MACH64_UPLOAD_CORE		0x040
#define MACH64_UPLOAD_MASKS		0x080
#define MACH64_UPLOAD_WINDOW		0x100
#define MACH64_UPLOAD_CLIPRECTS		0x200	/* handled client-side */
#define MACH64_REQUIRE_QUIESCENCE	0x400
#define MACH64_UPLOAD_ALL		0x7ff

#define MACH64_FRONT			0x1
#define MACH64_BACK			0x2
#define MACH64_DEPTH			0x4

/* DMA buffer size
 */
#define MACH64_BUFFER_SIZE		65536
#define MACH64_BUFFER_COUNT		32

/* Keep these small for testing.
 */
#define MACH64_NR_SAREA_CLIPRECTS	8

/* WARNING: If you change any of these defines, make sure to change the
 * defines in the Xserver file (mach64_sarea.h)
 */
#define MACH64_CARD_HEAP		0
#define MACH64_AGP_HEAP			1
#define MACH64_NR_TEX_HEAPS		2
#define MACH64_NR_TEX_REGIONS		64
#define MACH64_LOG_TEX_GRANULARITY	16

#endif

typedef struct {
   unsigned char next, prev;	/* indices to form a circular LRU  */
   unsigned char in_use;	/* owned by a client, or free? */
   int age;			/* tracked by clients to update local LRU's */
} mach64TexRegion;

typedef struct {


    /* The current cliprects, or a subset thereof.
     */
    XF86DRIClipRectRec boxes[MACH64_NR_SAREA_CLIPRECTS];
    unsigned int nbox;

    /* Counters for throttling of rendering clients.
     */
    unsigned int last_frame;
    unsigned int last_dispatch;

    /* Maintain an LRU of contiguous regions of texture space.  If you
     * think you own a region of texture memory, and it has an age
     * different to the one you set, then you are mistaken and it has
     * been stolen by another client.  If global texAge hasn't changed,
     * there is no need to walk the list.
     *
     * These regions can be used as a proxy for the fine-grained texture
     * information of other clients - by maintaining them in the same
     * lru which is used to age their own textures, clients have an
     * approximate lru for the whole of global texture space, and can
     * make informed decisions as to which areas to kick out.  There is
     * no need to choose whether to kick out your own texture or someone
     * else's - simply eject them all in LRU order.
     */
    mach64TexRegion texList[MACH64_NR_TEX_HEAPS][MACH64_NR_TEX_REGIONS+1];
    int texAge[MACH64_NR_TEX_HEAPS];

    int ctxOwner;     /* last context to upload state */
} ATISAREAPrivRec, *ATISAREAPrivPtr;

#endif /* __MACH64_SAREA_H__ */
