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

#include "types.h"

#include "mach64dd.h"
#include "mach64log.h"
#include "mach64span.h"
#include "mach64ioctl.h"


#define DBG 0

#define LOCAL_VARS							\
   __DRIdrawablePrivate *dPriv = mach64ctx->driDrawable;		\
   mach64ScreenPrivate *mach64Screen = mach64ctx->mach64Screen;		\
   GLuint pitch = mach64Screen->backPitch;				\
   GLuint height = dPriv->h;						\
   char *buf = (char *)(mach64ctx->drawMap +				\
			dPriv->x * 2 +					\
			dPriv->y * pitch);				\
   char *read_buf = (char *)(mach64ctx->readMap +			\
			     dPriv->x * 2 +				\
			     dPriv->y * pitch);				\
   GLushort p = mach64ctx->MonoColor;					\
   (void) read_buf; (void) buf; (void) p

#define LOCAL_DEPTH_VARS						\
   __DRIdrawablePrivate *dPriv = mach64ctx->driDrawable;		\
   mach64ScreenPrivate *mach64Screen = mach64ctx->mach64Screen;		\
   GLuint pitch = mach64Screen->backPitch;				\
   GLuint height = dPriv->h;						\
   char *buf = (char *)(mach64Screen->depth.map +			\
			dPriv->x * 2 +					\
			dPriv->y * pitch)

#define INIT_MONO_PIXEL( p )

#define CLIPPIXEL( _x, _y )	( _x >= minx && _x < maxx &&		\
				  _y >= miny && _y < maxy )


#define CLIPSPAN( _x, _y, _n, _x1, _n1, _i )				\
   if ( _y < miny || _y >= maxy ) {					\
      _n1 = 0;								\
      _x1 = x;								\
   } else {								\
      _n1 = _n;								\
      _x1 = _x;								\
      if ( _x1 < minx ) {						\
	 _i += (minx - _x1);						\
	 _x1 = minx;							\
      }									\
      if ( _x1 + _n1 >= maxx ) {					\
	 n1 -= (_x1 + n1 - maxx) + 1;					\
      }									\
   }

#define Y_FLIP( _y )		(height - _y - 1)


#define HW_LOCK()							\
   mach64ContextPtr mach64ctx = MACH64_CONTEXT( ctx );			\
   LOCK_HARDWARE_QUIESCENT( mach64ctx );

#define HW_CLIPLOOP()							\
   do {									\
      __DRIdrawablePrivate *dPriv = mach64ctx->driDrawable;		\
      int _nc = dPriv->numClipRects;					\
      while ( _nc-- ) {							\
	 int minx = dPriv->pClipRects[_nc].x1 - dPriv->x;		\
	 int miny = dPriv->pClipRects[_nc].y1 - dPriv->y;		\
	 int maxx = dPriv->pClipRects[_nc].x2 - dPriv->x;		\
	 int maxy = dPriv->pClipRects[_nc].y2 - dPriv->y;


#define HW_ENDCLIPLOOP()						\
      }									\
   } while ( 0 )

#define HW_UNLOCK()							\
   UNLOCK_HARDWARE( mach64ctx );




/* 16 bit, 565 rgb color spanline and pixel functions
 */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLushort *)(buf + _x*2 + _y*pitch)  = ( (((int)r & 0xf8) << 8) |	\
		                             (((int)g & 0xfc) << 3) |	\
		                             (((int)b & 0xf8) >> 3))
#define WRITE_PIXEL( _x, _y, p )  \
   *(GLushort *)(buf + _x*2 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )				\
do {								\
   GLushort p = *(GLushort *)(read_buf + _x*2 + _y*pitch);	\
   rgba[0] = (p >> 8) & 0xf8;					\
   rgba[1] = (p >> 3) & 0xfc;					\
   rgba[2] = (p << 3) & 0xf8;					\
   rgba[3] = 255;						\
} while(0)

#define TAG(x) mach64##x##_RGB565
#include "spantmp.h"




/* 15 bit, 555 rgb color spanline and pixel functions
 */
#define WRITE_RGBA( _x, _y, r, g, b, a )			\
   *(GLushort *)(buf + _x*2 + _y*pitch)  = (((r & 0xf8) << 7) |	\
		                            ((g & 0xf8) << 3) |	\
                         		    ((b & 0xf8) >> 3))

#define WRITE_PIXEL( _x, _y, p )  \
   *(GLushort *)(buf + _x*2 + _y*pitch)  = p

#define READ_RGBA( rgba, _x, _y )				\
do {								\
   GLushort p = *(GLushort *)(read_buf + _x*2 + _y*pitch);	\
   rgba[0] = (p >> 7) & 0xf8;					\
   rgba[1] = (p >> 3) & 0xf8;					\
   rgba[2] = (p << 3) & 0xf8;					\
   rgba[3] = 255;						\
} while(0)

#define TAG(x) mach64##x##_ARGB1555
#include "spantmp.h"




/* 16 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d ) \
   *(GLushort *)(buf + _x*2 + _y*pitch)  = d;

#define READ_DEPTH( d, _x, _y )	\
   d = *(GLushort *)(buf + _x*2 + _y*pitch);

/*     d = 0xffff; */

#define TAG(x) mach64##x##_16
#include "depthtmp.h"


/* GH: At the moment, the driver is limited to 16bpp only.  I might
 * enable 32bpp rendering later, but the offscreen memory management
 * will have to be fixed first so we're not forced to create a
 * fullscreen back and depth buffer.
 */
void mach64DDInitSpanFuncs( GLcontext *ctx )
{
   mach64ContextPtr mach64ctx = MACH64_CONTEXT( ctx );

   if ( mach64ctx->BufferSize == 16 ) {
      ctx->Driver.WriteRGBASpan		= mach64WriteRGBASpan_RGB565;
      ctx->Driver.WriteRGBSpan		= mach64WriteRGBSpan_RGB565;
      ctx->Driver.WriteMonoRGBASpan	= mach64WriteMonoRGBASpan_RGB565;
      ctx->Driver.WriteRGBAPixels	= mach64WriteRGBAPixels_RGB565;
      ctx->Driver.WriteMonoRGBAPixels	= mach64WriteMonoRGBAPixels_RGB565;
      ctx->Driver.ReadRGBASpan		= mach64ReadRGBASpan_RGB565;
      ctx->Driver.ReadRGBAPixels	= mach64ReadRGBAPixels_RGB565;
   } else {
      ctx->Driver.WriteRGBASpan		= mach64WriteRGBASpan_ARGB1555;
      ctx->Driver.WriteRGBSpan		= mach64WriteRGBSpan_ARGB1555;
      ctx->Driver.WriteMonoRGBASpan	= mach64WriteMonoRGBASpan_ARGB1555;
      ctx->Driver.WriteRGBAPixels	= mach64WriteRGBAPixels_ARGB1555;
      ctx->Driver.WriteMonoRGBAPixels	= mach64WriteMonoRGBAPixels_ARGB1555;
      ctx->Driver.ReadRGBASpan		= mach64ReadRGBASpan_ARGB1555;
      ctx->Driver.ReadRGBAPixels	= mach64ReadRGBAPixels_ARGB1555;
   }

   ctx->Driver.ReadDepthSpan		= mach64ReadDepthSpan_16;
   ctx->Driver.WriteDepthSpan		= mach64WriteDepthSpan_16;
   ctx->Driver.ReadDepthPixels		= mach64ReadDepthPixels_16;
   ctx->Driver.WriteDepthPixels		= mach64WriteDepthPixels_16;

   ctx->Driver.WriteCI8Span		= NULL;
   ctx->Driver.WriteCI32Span		= NULL;
   ctx->Driver.WriteMonoCISpan		= NULL;
   ctx->Driver.WriteCI32Pixels		= NULL;
   ctx->Driver.WriteMonoCIPixels	= NULL;
   ctx->Driver.ReadCI32Span		= NULL;
   ctx->Driver.ReadCI32Pixels		= NULL;
}
