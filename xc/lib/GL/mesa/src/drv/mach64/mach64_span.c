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

#include "mach64_context.h"
#include "mach64_ioctl.h"
#include "mach64_span.h"
#include "mach64_state.h"

#include "pb.h"

#define DBG 0

#define LOCAL_VARS							\
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);			\
   mach64ScreenPrivate *mach64Screen = mmesa->mach64Screen;		\
   __DRIscreenPrivate *sPriv = mmesa->driScreen;			\
   __DRIdrawablePrivate *dPriv = mmesa->driDrawable;			\
   GLuint pitch = mmesa->drawPitch * mach64Screen->cpp;			\
   GLuint height = dPriv->h;						\
   char *buf = (char *)(sPriv->pFB +					\
			mmesa->drawOffset +				\
			(dPriv->x * mach64Screen->cpp) +		\
			(dPriv->y * pitch));				\
   char *read_buf = (char *)(sPriv->pFB +				\
			     mmesa->readOffset +			\
			     (dPriv->x * mach64Screen->cpp) +		\
			     (dPriv->y * pitch));			\
   GLushort p;								\
   (void) read_buf; (void) buf; (void) p

#define LOCAL_DEPTH_VARS						\
   mach64ScreenPrivate *mach64Screen = mmesa->mach64Screen;		\
   __DRIdrawablePrivate *dPriv = mmesa->driDrawable;			\
   __DRIscreenPrivate *sPriv = mmesa->driScreen;			\
   GLuint pitch = mach64Screen->depthPitch * 2;				\
   GLuint height = dPriv->h;						\
   char *buf = (char *)(sPriv->pFB +					\
			mach64Screen->depthOffset +			\
			dPriv->x * 2 +					\
			dPriv->y * pitch)

#define LOCAL_STENCIL_VARS	LOCAL_DEPTH_VARS

#define INIT_MONO_PIXEL( p )	p = mmesa->Color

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
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);			\
   FLUSH_BATCH( mmesa );						\
   LOCK_HARDWARE( mmesa );						\
   mach64WaitForIdleLocked( mmesa );

#define HW_CLIPLOOP()							\
   do {									\
      __DRIdrawablePrivate *dPriv = mmesa->driDrawable;			\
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
   UNLOCK_HARDWARE( mmesa )						\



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

#define TAG(x) mach64##x##_RGB565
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

#define TAG(x) mach64##x##_ARGB8888
#include "spantmp.h"



/* 16 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d )					\
   *(GLushort *)(buf + _x*2 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )						\
   d = *(GLushort *)(buf + _x*2 + _y*pitch);

#define TAG(x) mach64##x##_16
#include "depthtmp.h"



/* 32 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d )					\
   *(GLuint *)(buf + _x*4 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )						\
   d = *(GLuint *)(buf + _x*4 + _y*pitch);

#define TAG(x) mach64##x##_32
#include "depthtmp.h"



/* 24/8 bit interleaved depth/stencil functions.
 */
#define WRITE_DEPTH( _x, _y, d ) {					\
   GLuint tmp = *(GLuint *)(buf + _x*4 + _y*pitch);			\
   tmp &= 0xff;								\
   tmp |= (d) & 0xffffff00;						\
   *(GLuint *)(buf + _x*4 + _y*pitch) = tmp;				\
}

#define READ_DEPTH( d, _x, _y )						\
   d = *(GLuint *)(buf + _x*4 + _y*pitch) >> 8;


#define TAG(x) mach64##x##_24_8
#include "depthtmp.h"

#define WRITE_STENCIL( _x, _y, d ) {					\
   GLuint tmp = *(GLuint *)(buf + _x*4 + _y*pitch);			\
   tmp &= 0xffffff00;							\
   tmp |= d & 0xff;							\
   *(GLuint *)(buf + _x*4 + _y*pitch) = tmp;				\
}

#define READ_STENCIL( d, _x, _y )					\
   d = *(GLuint *)(buf + _x*4 + _y*pitch) & 0xff;

#define TAG(x) mach64##x##_24_8
#include "stenciltmp.h"




void mach64DDInitSpanFuncs( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   switch ( mmesa->mach64Screen->cpp ) {
   case 2:
      ctx->Driver.WriteRGBASpan		= mach64WriteRGBASpan_RGB565;
      ctx->Driver.WriteRGBSpan		= mach64WriteRGBSpan_RGB565;
      ctx->Driver.WriteMonoRGBASpan	= mach64WriteMonoRGBASpan_RGB565;
      ctx->Driver.WriteRGBAPixels	= mach64WriteRGBAPixels_RGB565;
      ctx->Driver.WriteMonoRGBAPixels	= mach64WriteMonoRGBAPixels_RGB565;
      ctx->Driver.ReadRGBASpan		= mach64ReadRGBASpan_RGB565;
      ctx->Driver.ReadRGBAPixels	= mach64ReadRGBAPixels_RGB565;
      break;

   case 4:
      ctx->Driver.WriteRGBASpan		= mach64WriteRGBASpan_ARGB8888;
      ctx->Driver.WriteRGBSpan		= mach64WriteRGBSpan_ARGB8888;
      ctx->Driver.WriteMonoRGBASpan	= mach64WriteMonoRGBASpan_ARGB8888;
      ctx->Driver.WriteRGBAPixels	= mach64WriteRGBAPixels_ARGB8888;
      ctx->Driver.WriteMonoRGBAPixels	= mach64WriteMonoRGBAPixels_ARGB8888;
      ctx->Driver.ReadRGBASpan		= mach64ReadRGBASpan_ARGB8888;
      ctx->Driver.ReadRGBAPixels	= mach64ReadRGBAPixels_ARGB8888;

      break;

   default:
      break;
   }

   switch ( mmesa->glCtx->Visual->DepthBits ) {
   case 16:
      ctx->Driver.ReadDepthSpan		= mach64ReadDepthSpan_16;
      ctx->Driver.WriteDepthSpan	= mach64WriteDepthSpan_16;
      ctx->Driver.ReadDepthPixels	= mach64ReadDepthPixels_16;
      ctx->Driver.WriteDepthPixels	= mach64WriteDepthPixels_16;
      break;

   case 24:
      ctx->Driver.ReadDepthSpan		= mach64ReadDepthSpan_24_8;
      ctx->Driver.WriteDepthSpan	= mach64WriteDepthSpan_24_8;
      ctx->Driver.ReadDepthPixels	= mach64ReadDepthPixels_24_8;
      ctx->Driver.WriteDepthPixels	= mach64WriteDepthPixels_24_8;
      break;

   case 32:
      ctx->Driver.ReadDepthSpan		= mach64ReadDepthSpan_32;
      ctx->Driver.WriteDepthSpan	= mach64WriteDepthSpan_32;
      ctx->Driver.ReadDepthPixels	= mach64ReadDepthPixels_32;
      ctx->Driver.WriteDepthPixels	= mach64WriteDepthPixels_32;
      break;

   default:
      break;
   }

   switch ( mmesa->glCtx->Visual->StencilBits ) {
   case 8:
      ctx->Driver.ReadStencilSpan	= mach64ReadStencilSpan_24_8;
      ctx->Driver.WriteStencilSpan	= mach64WriteStencilSpan_24_8;
      ctx->Driver.ReadStencilPixels	= mach64ReadStencilPixels_24_8;
      ctx->Driver.WriteStencilPixels	= mach64WriteStencilPixels_24_8;
      break;

   default:
      break;
   }

   ctx->Driver.WriteCI8Span		= NULL;
   ctx->Driver.WriteCI32Span		= NULL;
   ctx->Driver.WriteMonoCISpan		= NULL;
   ctx->Driver.WriteCI32Pixels		= NULL;
   ctx->Driver.WriteMonoCIPixels	= NULL;
   ctx->Driver.ReadCI32Span		= NULL;
   ctx->Driver.ReadCI32Pixels		= NULL;
}
