/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
               VA Linux Systems Inc., Fremont, California.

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
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *   Keith Whitwell <keithw@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "radeon_context.h"
#include "radeon_ioctl.h"
#include "radeon_state.h"
#include "radeon_span.h"

#define DBG 0

#define LOCAL_VARS							\
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );			\
   radeonScreenPtr radeon_scrn = radeon_ctx->radeonScreen;		\
   __DRIdrawablePrivate *dPriv = radeon_ctx->driDrawable;		\
   GLuint pitch = radeon_scrn->fbStride;				\
   GLuint height = dPriv->h;						\
   char *buf = (char *)(radeon_scrn->fb +				\
			radeon_ctx->drawOffset +			\
			(dPriv->x * radeon_scrn->bpp/8) +		\
			(dPriv->y * pitch));				\
   char *read_buf = (char *)(radeon_scrn->fb +				\
			     radeon_ctx->readOffset +			\
			     (dPriv->x * radeon_scrn->bpp/8) +		\
			     (dPriv->y * pitch));			\
   GLushort p;								\
   (void) read_buf; (void) buf; (void) p

#define LOCAL_DEPTH_VARS						\
   radeonContextPtr radeon_ctx = RADEON_CONTEXT(ctx);			\
   radeonScreenPtr radeon_scrn = radeon_ctx->radeonScreen;		\
   __DRIdrawablePrivate *dPriv = radeon_ctx->driDrawable;		\
   GLuint pitch = radeon_scrn->fbStride;				\
   GLuint height = dPriv->h;						\
   char *buf = (char *)(radeon_scrn->fb +				\
			radeon_scrn->depthOffset +			\
			(dPriv->x * radeon_scrn->bpp/8) +		\
			(dPriv->y * pitch));				\
   (void) buf

#define INIT_MONO_PIXEL( p )						\
   p = RADEON_CONTEXT(ctx)->Color

#define CLIPPIXEL( _x, _y )						\
   ((_x >= minx) && (_x < maxx) && (_y >= miny) && (_y < maxy))


#define CLIPSPAN( _x, _y, _n, _x1, _n1, _i )				\
   if (( _y < miny) || (_y >= maxy)) {					\
      _n1 = 0, _x1 = x;							\
   } else {								\
      _n1 = _n;								\
      _x1 = _x;								\
      if (_x1 < minx) _i += (minx - _x1), _x1 = minx;			\
      if (_x1 + _n1 >= maxx) n1 -= (_x1 + n1 - maxx) + 1;		\
   }

#define Y_FLIP( _y )	(height - _y - 1)


#define HW_LOCK()							\
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );			\
   FLUSH_BATCH( radeon_ctx );						\
   LOCK_HARDWARE( radeon_ctx );						\
   radeonWaitForIdleLocked( radeon_ctx );

#define HW_CLIPLOOP()							\
   do {									\
      __DRIdrawablePrivate *dPriv = radeon_ctx->driDrawable;		\
      int _nc = dPriv->numClipRects;					\
									\
      while ( _nc-- ) {							\
	 int minx = dPriv->pClipRects[_nc].x1 - dPriv->x;		\
	 int miny = dPriv->pClipRects[_nc].y1 - dPriv->y;		\
	 int maxx = dPriv->pClipRects[_nc].x2 - dPriv->x;		\
	 int maxy = dPriv->pClipRects[_nc].y2 - dPriv->y;

#define HW_ENDCLIPLOOP()						\
      }									\
   } while (0)

#define HW_UNLOCK()							\
   UNLOCK_HARDWARE( radeon_ctx )					\



/* 16 bit, RGB565 color spanline and pixel functions */			\
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLushort *)(buf + _x*2 + _y*pitch) = ((((int)r & 0xf8) << 8) |	\
					   (((int)g & 0xfc) << 3) |	\
					   (((int)b & 0xf8) >> 3))

#define WRITE_PIXEL( _x, _y, p )					\
    *(GLushort *)(buf + _x*2 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
    do {								\
	GLushort p = *(GLushort *)(read_buf + _x*2 + _y*pitch);		\
	rgba[0] = (p >> 8) & 0xf8;					\
	rgba[1] = (p >> 3) & 0xfc;					\
	rgba[2] = (p << 3) & 0xf8;					\
	rgba[3] = 0xff;							\
    } while (0)

#define TAG(x) radeon##x##_RGB565
#include "spantmp.h"



/* 15 bit, ARGB1555 color spanline and pixel functions */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLushort *)(buf + _x*2 + _y*pitch) = (((r & 0xf8) << 7) |		\
					   ((g & 0xf8) << 2) |		\
					   ((b & 0xf8) >> 3) |		\
					   ((a) ? 0x8000 : 0))

#define WRITE_PIXEL( _x, _y, p )					\
    *(GLushort *)(buf + _x*2 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
    do {								\
	GLushort p = *(GLushort *)(read_buf + _x*2 + _y*pitch);		\
	rgba[0] = (p >> 7) & 0xf8;					\
	rgba[1] = (p >> 2) & 0xf8;					\
	rgba[2] = (p << 3) & 0xf8;					\
	rgba[3] = (p & 0x8000) ? 0xff : 0;				\
    } while (0)

#define TAG(x) radeon##x##_ARGB1555
#include "spantmp.h"



/* 24 bit, RGB888 color spanline and pixel functions */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLuint *)(buf + _x*3 + _y*pitch) = ((b << 0) |			\
					 (g << 8) |			\
					 (r << 16))

#define WRITE_PIXEL( _x, _y, p )					\
   *(GLuint *)(buf + _x*3 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
do {									\
   GLuint p = *(GLuint *)(read_buf + _x*3 + _y*pitch);			\
   rgba[0] = (p >> 16) & 0xff;						\
   rgba[1] = (p >> 8)  & 0xff;						\
   rgba[2] = (p >> 0)  & 0xff;						\
   rgba[3] = 0xff;							\
} while (0)

#define TAG(x) radeon##x##_RGB888
#include "spantmp.h"



/* 32 bit, ARGB8888 color spanline and pixel functions */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLuint *)(buf + _x*4 + _y*pitch) = ((b <<  0) |			\
					 (g <<  8) |			\
					 (r << 16) |			\
					 (a << 24) )

#define WRITE_PIXEL( _x, _y, p )					\
   *(GLuint *)(buf + _x*4 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
do {									\
   GLuint p = *(GLuint *)(read_buf + _x*4 + _y*pitch);			\
   rgba[0] = (p >> 16) & 0xff;						\
   rgba[1] = (p >>  8) & 0xff;						\
   rgba[2] = (p >>  0) & 0xff;						\
   rgba[3] = (p >> 24) & 0xff;						\
} while (0)

#define TAG(x) radeon##x##_ARGB8888
#include "spantmp.h"



/* 16 bit depthbuffer functions */
#define WRITE_DEPTH( _x, _y, d )					\
    *(GLushort *)(buf + _x*2 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )						\
    d = *(GLushort *)(buf + _x*2 + _y*pitch)

#define TAG(x) radeon##x##_16
#include "depthtmp.h"



/* 24 bit depth, 8 bit stencil depthbuffer functions */
#define WRITE_DEPTH( _x, _y, d )					\
do {									\
   GLuint _d = *(GLuint *)(buf + _x*4 + _y*pitch);			\
   _d &= 0xff000000;							\
   _d |= (d & 0x00ffffff);						\
   *(GLuint *)(buf + _x*4 + _y*pitch) = _d;				\
} while (0)

#define READ_DEPTH( d, _x, _y )						\
    d = *(GLuint *)(buf + _x*4 + _y*pitch) & 0x00ffffff;

#define TAG(x) radeon##x##_24_8
#include "depthtmp.h"



/* 32 bit depthbuffer functions */
#define WRITE_DEPTH( _x, _y, d )					\
    *(GLuint *)(buf + _x*4 + _y*pitch) = d

#define READ_DEPTH( d, _x, _y )						\
    d = *(GLuint *)(buf + _x*4 + _y*pitch)

#define TAG(x) radeon##x##_32
#include "depthtmp.h"



void radeonDDInitSpanFuncs( GLcontext *ctx )
{
    radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );

    switch ( radeon_ctx->BufferSize ) {
    case 8: /* Color Index mode not supported */
	break;

    case 15:
	ctx->Driver.WriteRGBASpan       = radeonWriteRGBASpan_ARGB1555;
	ctx->Driver.WriteRGBSpan        = radeonWriteRGBSpan_ARGB1555;
	ctx->Driver.WriteMonoRGBASpan   = radeonWriteMonoRGBASpan_ARGB1555;
	ctx->Driver.WriteRGBAPixels     = radeonWriteRGBAPixels_ARGB1555;
	ctx->Driver.WriteMonoRGBAPixels = radeonWriteMonoRGBAPixels_ARGB1555;
	ctx->Driver.ReadRGBASpan        = radeonReadRGBASpan_ARGB1555;
	ctx->Driver.ReadRGBAPixels      = radeonReadRGBAPixels_ARGB1555;
	break;

    case 16:
	ctx->Driver.WriteRGBASpan       = radeonWriteRGBASpan_RGB565;
	ctx->Driver.WriteRGBSpan        = radeonWriteRGBSpan_RGB565;
	ctx->Driver.WriteMonoRGBASpan   = radeonWriteMonoRGBASpan_RGB565;
	ctx->Driver.WriteRGBAPixels     = radeonWriteRGBAPixels_RGB565;
	ctx->Driver.WriteMonoRGBAPixels = radeonWriteMonoRGBAPixels_RGB565;
	ctx->Driver.ReadRGBASpan        = radeonReadRGBASpan_RGB565;
	ctx->Driver.ReadRGBAPixels      = radeonReadRGBAPixels_RGB565;
	break;

    case 24:
	ctx->Driver.WriteRGBASpan       = radeonWriteRGBASpan_RGB888;
	ctx->Driver.WriteRGBSpan        = radeonWriteRGBSpan_RGB888;
	ctx->Driver.WriteMonoRGBASpan   = radeonWriteMonoRGBASpan_RGB888;
	ctx->Driver.WriteRGBAPixels     = radeonWriteRGBAPixels_RGB888;
	ctx->Driver.WriteMonoRGBAPixels = radeonWriteMonoRGBAPixels_RGB888;
	ctx->Driver.ReadRGBASpan        = radeonReadRGBASpan_RGB888;
	ctx->Driver.ReadRGBAPixels      = radeonReadRGBAPixels_RGB888;
	break;

    case 32:
	ctx->Driver.WriteRGBASpan       = radeonWriteRGBASpan_ARGB8888;
	ctx->Driver.WriteRGBSpan        = radeonWriteRGBSpan_ARGB8888;
	ctx->Driver.WriteMonoRGBASpan   = radeonWriteMonoRGBASpan_ARGB8888;
	ctx->Driver.WriteRGBAPixels     = radeonWriteRGBAPixels_ARGB8888;
	ctx->Driver.WriteMonoRGBAPixels = radeonWriteMonoRGBAPixels_ARGB8888;
	ctx->Driver.ReadRGBASpan        = radeonReadRGBASpan_ARGB8888;
	ctx->Driver.ReadRGBAPixels      = radeonReadRGBAPixels_ARGB8888;
	break;

    default:
	break;
    }

    switch ( radeon_ctx->DepthSize ) {
    case 16:
	ctx->Driver.ReadDepthSpan       = radeonReadDepthSpan_16;
	ctx->Driver.WriteDepthSpan      = radeonWriteDepthSpan_16;
	ctx->Driver.ReadDepthPixels     = radeonReadDepthPixels_16;
	ctx->Driver.WriteDepthPixels    = radeonWriteDepthPixels_16;
	break;

    case 24:
	ctx->Driver.ReadDepthSpan       = radeonReadDepthSpan_24_8;
	ctx->Driver.WriteDepthSpan      = radeonWriteDepthSpan_24_8;
	ctx->Driver.ReadDepthPixels     = radeonReadDepthPixels_24_8;
	ctx->Driver.WriteDepthPixels    = radeonWriteDepthPixels_24_8;
	break;

    case 32:
	ctx->Driver.ReadDepthSpan       = radeonReadDepthSpan_32;
	ctx->Driver.WriteDepthSpan      = radeonWriteDepthSpan_32;
	ctx->Driver.ReadDepthPixels     = radeonReadDepthPixels_32;
	ctx->Driver.WriteDepthPixels    = radeonWriteDepthPixels_32;
	break;

    default:
	break;
    }

    ctx->Driver.WriteCI8Span      = NULL;
    ctx->Driver.WriteCI32Span     = NULL;
    ctx->Driver.WriteMonoCISpan   = NULL;
    ctx->Driver.WriteCI32Pixels   = NULL;
    ctx->Driver.WriteMonoCIPixels = NULL;
    ctx->Driver.ReadCI32Span      = NULL;
    ctx->Driver.ReadCI32Pixels    = NULL;
}
