/* $XFree86: xc/lib/GL/mesa/src/drv/r128/r128_tex.h,v 1.1 2000/06/17 00:03:08 martin Exp $ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas. 
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *   Gareth Hughes <gareth@precisioninsight.com>
 *   Michel Daenzer <daenzerm@student.ethz.ch>
 *
 */

#ifndef _R128_TEX_H_
#define _R128_TEX_H_

#ifdef GLX_DIRECT_RENDERING

extern void r128AgeTextures(r128ContextPtr r128ctx, int heap);
extern int  r128UploadTexImages(r128ContextPtr r128ctx, r128TexObjPtr t);
extern void r128UpdateTextureState(r128ContextPtr r128ctx);
extern void r128DestroyTexObj(r128ContextPtr r128ctx, r128TexObjPtr t);

extern void r128DDInitTextureFuncs(GLcontext *ctx);


/* non-swapping macros */

#define R128PACKCOLOR1555NOSWAP(r, g, b, a)                                   \
    ((((r) & 0xf8) << 7) | (((g) & 0xf8) << 2) | (((b) & 0xf8) >> 3) |        \
     ((a) ? 0x8000 : 0))

#define R128PACKCOLOR565NOSWAP(r, g, b)                                       \
    ((((r) & 0xf8) << 8) | (((g) & 0xfc) << 3) | (((b) & 0xf8) >> 3))

#define R128PACKCOLOR4444NOSWAP(r, g, b, a)                                   \
    ((((a) & 0xf0) << 8) | (((r) & 0xf0) << 4) | ((g) & 0xf0) | ((b) >> 4))

#define R128PACKCOLOR8888NOSWAP(r, g, b, a)                                   \
    (((a) << 24) | ((r) << 16) | ((g) << 8) | (b))

#define R128PACKCOLOR332(r, g, b)                                             \
    (((r) & 0xe0) | (((g) & 0xe0) >> 3) | (((b) & 0xc0) >> 6))

#define R128PACKCOLOR888(r, g, b)                                             \
    (((r) << 16) | ((g) << 8) | (b))


/* byte-swapping where necessary */

#include "r128_arch.h"

#if R128_BYTE_ORDER == R128_BIG_ENDIAN

#define R128PACKCOLOR1555(r, g, b, a)                                         \
    ((((r) & 0xf8) >> 1) | ((g) >> 6) | (((g) & 0x38) << 10) |                \
     (((b) & 0xf8) << 5) | ((a) ? 0x80 : 0))

#define R128PACKCOLOR565(r, g, b)                                             \
    ((((r) & 0xf8)) | ((g) >> 5) | (((g) & 0x1c) << 11 | (((b) & 0xf8) << 5)))

#define R128PACKCOLOR4444(r, g, b, a)                                         \
    ((((g) & 0xf0) << 8) | (((b) & 0xf0) << 4) | ((a) & 0xf0) | ((r) >> 4))

#define R128PACKCOLOR8888(r, g, b, a)                                         \
    (((b) << 24) | ((g) << 16) | ((r) << 8) | (a))

#else	/* little endian */

#define R128PACKCOLOR1555(r, g, b, a)	R128PACKCOLOR1555NOSWAP(r, g, b, a)

#define R128PACKCOLOR565(r, g, b)	R128PACKCOLOR565NOSWAP(r, g, b)

#define R128PACKCOLOR4444(r, g, b, a)	R128PACKCOLOR4444NOSWAP(r, g, b, a)

#define R128PACKCOLOR8888(r, g, b, a)	R128PACKCOLOR8888NOSWAP(r, g, b, a)

#endif	/* R128_BYTE_ORDER */


/*
 * I currently assume that this doesn't need byte-swapping as it seems to be
 * used for register writes only, and the kernel module handles those.
 * -- Michel
 *
 */

static __inline__ CARD32 r128PackColor(GLuint depth,
				       GLubyte r, GLubyte g,
				       GLubyte b, GLubyte a)
{
    switch (depth) {
    case  8: return R128PACKCOLOR332(r, g, b);
    case 15: return R128PACKCOLOR1555NOSWAP(r, g, b, a);
    case 16: return R128PACKCOLOR565NOSWAP(r, g, b);
    case 24: return R128PACKCOLOR888(r, g, b);
    case 32: return R128PACKCOLOR8888NOSWAP(r, g, b, a);
    default: return 0;
    }
}

#endif
#endif /* _R128_TEX_H_ */
