/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "tdfx_context.h"
#include "tdfx_span.h"
#include "tdfx_render.h"


#define DBG 0


#define LOCAL_VARS							\
   __DRIdrawablePrivate *dPriv = fxMesa->driDrawable;			\
   tdfxScreenPrivate *fxPriv = fxMesa->fxScreen;			\
   GLuint pitch = (fxMesa->glCtx->Color.DrawBuffer == GL_FRONT)         \
               ? (fxMesa->screen_width * BYTESPERPIXEL) :               \
               (info.strideInBytes);                                    \
   GLuint height = fxMesa->height;					\
   char *buf = (char *)((char *)info.lfbPtr +				\
			 dPriv->x * fxPriv->cpp +			\
			 dPriv->y * pitch);				\
   GLuint p;								\
   (void) buf; (void) p;

#define LOCAL_DEPTH_VARS 						\
   __DRIdrawablePrivate *dPriv = fxMesa->driDrawable;			\
   tdfxScreenPrivate *fxPriv = fxMesa->fxScreen;			\
   GLuint pitch = info.strideInBytes;					\
   GLuint height = fxMesa->height;					\
   char *buf = (char *)((char *)info.lfbPtr +				\
			 dPriv->x * fxPriv->cpp +			\
			 dPriv->y * pitch);				\
   GLuint p;								\
   (void) buf; (void) p;

#define LOCAL_STENCIL_VARS LOCAL_DEPTH_VARS

#define INIT_MONO_PIXEL( p )	p = fxMesa->Color.MonoColor;

#define CLIPPIXEL( _x, _y )	( _x >= minx && _x < maxx &&		\
				  _y >= miny && _y < maxy )

#define CLIPSPAN( _x, _y, _n, _x1, _n1, _i )				\
   if ( _y < miny || _y >= maxy ) {					\
      _n1 = 0, _x1 = x;							\
   } else {								\
      _n1 = _n;								\
      _x1 = _x;								\
      if ( _x1 < minx ) _i += (minx-_x1), n1 -= (minx-_x1), _x1 = minx; \
      if ( _x1 + _n1 >= maxx ) n1 -= (_x1 + n1 - maxx);		        \
   }

#define Y_FLIP(_y)		(height - _y - 1)


#define HW_WRITE_LOCK()							\
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);				\
   GrLfbInfo_t info;							\
   FLUSH_BATCH( fxMesa );						\
   UNLOCK_HARDWARE( fxMesa );						\
   LOCK_HARDWARE( fxMesa );						\
   info.size = sizeof(GrLfbInfo_t);					\
   if ( grLfbLock( GR_LFB_WRITE_ONLY, fxMesa->DrawBuffer, LFB_MODE,	\
		   GR_ORIGIN_UPPER_LEFT, FXFALSE, &info ) )		\
   {

#define HW_READ_LOCK()							\
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);				\
   GrLfbInfo_t info;							\
   FLUSH_BATCH( fxMesa );						\
   UNLOCK_HARDWARE( fxMesa );						\
   LOCK_HARDWARE( fxMesa );						\
   info.size = sizeof(GrLfbInfo_t);					\
   if ( grLfbLock( GR_LFB_READ_ONLY, fxMesa->ReadBuffer, LFB_MODE,	\
		   GR_ORIGIN_UPPER_LEFT, FXFALSE, &info ) )		\
   {

#define HW_CLIPLOOP()							\
      do {								\
         int _nc = fxMesa->numClipRects;				\
         while (_nc--) {						\
            int minx = fxMesa->pClipRects[_nc].x1 - fxMesa->x_offset;	\
	    int miny = fxMesa->pClipRects[_nc].y1 - fxMesa->y_offset;	\
	    int maxx = fxMesa->pClipRects[_nc].x2 - fxMesa->x_offset;	\
	    int maxy = fxMesa->pClipRects[_nc].y2 - fxMesa->y_offset;

#define HW_ENDCLIPLOOP()						\
	 }								\
      } while (0)

#define HW_WRITE_UNLOCK()						\
      grLfbUnlock( GR_LFB_WRITE_ONLY, fxMesa->DrawBuffer );		\
   }	

#define HW_READ_UNLOCK()						\
      grLfbUnlock( GR_LFB_READ_ONLY, fxMesa->ReadBuffer );		\
   }	



#define LFB_MODE	GR_LFBWRITEMODE_565


/* 16 bit, RGB565 color spanline and pixel functions */			\

#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLushort *)(buf + _x*2 + _y*pitch) = ((((int)r & 0xf8) << 8) |	\
					   (((int)g & 0xfc) << 3) |	\
					   (((int)b & 0xf8) >> 3))

#define WRITE_PIXEL( _x, _y, p )					\
    *(GLushort *)(buf + _x*2 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
    do {								\
	GLushort p = *(GLushort *)(buf + _x*2 + _y*pitch);		\
	rgba[0] = (p >> 8) & 0xf8;					\
	rgba[1] = (p >> 3) & 0xfc;					\
	rgba[2] = (p << 3) & 0xf8;					\
	rgba[3] = 0xff;							\
    } while (0)

#define TAG(x) tdfx##x##_RGB565
#define BYTESPERPIXEL 2
#include "spantmp.h"
#undef BYTESPERPIXEL


/* 16 bit, BGR565 color spanline and pixel functions */			\
#if 0

#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLushort *)(buf + _x*2 + _y*pitch) = ((((int)b & 0xf8) << 8) |	\
					   (((int)g & 0xfc) << 3) |	\
					   (((int)r & 0xf8) >> 3))

#define WRITE_PIXEL( _x, _y, p )					\
    *(GLushort *)(buf + _x*2 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
    do {								\
	GLushort p = *(GLushort *)(buf + _x*2 + _y*pitch);		\
	rgba[0] = (p << 3) & 0xf8;					\
	rgba[1] = (p >> 3) & 0xfc;					\
	rgba[2] = (p >> 8) & 0xf8;					\
	rgba[3] = 0xff;							\
    } while (0)

#define TAG(x) tdfx##x##_BGR565
#define BYTESPERPIXEL 2
#include "spantmp.h"
#undef BYTESPERPIXEL
#endif


#undef LFB_MODE
#define LFB_MODE	GR_LFBWRITEMODE_888


/* 24 bit, RGB888 color spanline and pixel functions */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLuint *)(buf + _x*3 + _y*pitch) = ((b << 0) |			\
					 (g << 8) |			\
					 (r << 16))

#define WRITE_PIXEL( _x, _y, p )					\
   *(GLuint *)(buf + _x*3 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
do {									\
   GLuint p = *(GLuint *)(buf + _x*3 + _y*pitch);			\
   rgba[0] = (p >> 16) & 0xff;						\
   rgba[1] = (p >> 8)  & 0xff;						\
   rgba[2] = (p >> 0)  & 0xff;						\
   rgba[3] = 0xff;							\
} while (0)

#define TAG(x) tdfx##x##_RGB888
#define BYTESPERPIXEL 4
#include "spantmp.h"
#undef BYTESPERPIXEL


#undef LFB_MODE
#define LFB_MODE	GR_LFBWRITEMODE_8888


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
   GLuint p = *(GLuint *)(buf + _x*4 + _y*pitch);			\
   rgba[0] = (p >> 16) & 0xff;						\
   rgba[1] = (p >>  8) & 0xff;						\
   rgba[2] = (p >>  0) & 0xff;						\
   rgba[3] = (p >> 24) & 0xff;						\
} while (0)

#define TAG(x) tdfx##x##_ARGB8888
#define BYTESPERPIXEL 4
#include "spantmp.h"
#undef BYTESPERPIXEL

#undef HW_WRITE_LOCK
#undef HW_READ_LOCK
#undef HW_WRITE_UNLOCK
#undef HW_READ_UNLOCK

#define HW_WRITE_UNLOCK()						\
      grLfbUnlock( GR_LFB_WRITE_ONLY, GR_BUFFER_AUXBUFFER );		\
   }	

#define HW_READ_UNLOCK()						\
      grLfbUnlock( GR_LFB_READ_ONLY, GR_BUFFER_AUXBUFFER );		\
   }	

#define HW_WRITE_LOCK()							\
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);				\
   GrLfbInfo_t info;							\
   FLUSH_BATCH( fxMesa );						\
   UNLOCK_HARDWARE( fxMesa );						\
   LOCK_HARDWARE( fxMesa );						\
   info.size = sizeof(GrLfbInfo_t);					\
   if ( grLfbLock( GR_LFB_WRITE_ONLY, GR_BUFFER_AUXBUFFER, LFB_MODE,	\
		   GR_ORIGIN_UPPER_LEFT, FXFALSE, &info ) )		\
   {

#define HW_READ_LOCK()							\
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);				\
   GrLfbInfo_t info;							\
   FLUSH_BATCH( fxMesa );						\
   UNLOCK_HARDWARE( fxMesa );						\
   LOCK_HARDWARE( fxMesa );						\
   info.size = sizeof(GrLfbInfo_t);					\
   if ( grLfbLock( GR_LFB_READ_ONLY, GR_BUFFER_AUXBUFFER, LFB_MODE,	\
		   GR_ORIGIN_UPPER_LEFT, FXFALSE, &info ) )		\
   {


#undef LFB_MODE
#define LFB_MODE	GR_LFBWRITEMODE_ANY


/* 16 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d )	\
   *(GLushort *)(buf + _x*2 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )		\
   d = *(GLushort *)(buf + _x*2 + _y*pitch);	

#define TAG(x) tdfx##x##_16
#include "depthtmp.h"


/* 24 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d )	\
   *(GLushort *)(buf + _x*3 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )		\
   d = *(GLushort *)(buf + _x*3 + _y*pitch);	

#define TAG(x) tdfx##x##_24
#include "depthtmp.h"


/* 32 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d )	\
   *(GLuint *)(buf + _x*4 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )		\
   d = *(GLuint *)(buf + _x*4 + _y*pitch);	

#define TAG(x) tdfx##x##_32
#include "depthtmp.h"


/* 24/8 bit interleaved depth/stencil functions
 */
#define WRITE_DEPTH( _x, _y, d ) {			\
   GLuint tmp = *(GLuint *)(buf + _x*4 + _y*pitch);	\
   tmp &= 0xff;						\
   tmp |= (d) & 0xffffff00;				\
   *(GLuint *)(buf + _x*4 + _y*pitch) = tmp;		\
}

#define READ_DEPTH( d, _x, _y )		\
   d = *(GLuint *)(buf + _x*4 + _y*pitch) >> 8;	


#define TAG(x) tdfx##x##_24_8
#include "depthtmp.h"

#define WRITE_STENCIL( _x, _y, d ) {			\
   GLuint tmp = *(GLuint *)(buf + _x*4 + _y*pitch);	\
   tmp &= 0xffffff00;					\
   tmp |= d & 0xff;					\
   *(GLuint *)(buf + _x*4 + _y*pitch) = tmp;		\
}

#define READ_STENCIL( d, _x, _y )		\
   d = *(GLuint *)(buf + _x*4 + _y*pitch) & 0xff;	

#define TAG(x) tdfx##x##_24_8
#include "stenciltmp.h"


#define VISUAL_EQUALS_RGBA(vis, r, g, b, a)        \
   ((vis->RedBits == r) &&                         \
    (vis->GreenBits == g) &&                       \
    (vis->BlueBits == b) &&                        \
    (vis->AlphaBits == a))

void tdfxDDInitSpanFuncs( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   if ( VISUAL_EQUALS_RGBA(ctx->Visual, 5, 6, 5, 0) )
   {
      /* 16bpp mode */
      ctx->Driver.WriteRGBASpan		= tdfxWriteRGBASpan_RGB565;
      ctx->Driver.WriteRGBSpan		= tdfxWriteRGBSpan_RGB565;
      ctx->Driver.WriteMonoRGBASpan	= tdfxWriteMonoRGBASpan_RGB565;
      ctx->Driver.WriteRGBAPixels	= tdfxWriteRGBAPixels_RGB565;
      ctx->Driver.WriteMonoRGBAPixels	= tdfxWriteMonoRGBAPixels_RGB565;
      ctx->Driver.ReadRGBASpan		= tdfxReadRGBASpan_RGB565;
      ctx->Driver.ReadRGBAPixels	= tdfxReadRGBAPixels_RGB565;
      ctx->Driver.ReadDepthSpan         = tdfxReadDepthSpan_16;
      ctx->Driver.WriteDepthSpan        = tdfxWriteDepthSpan_16;
      ctx->Driver.ReadDepthPixels       = tdfxReadDepthPixels_16;
      ctx->Driver.WriteDepthPixels      = tdfxWriteDepthPixels_16;
   }
   else if ( VISUAL_EQUALS_RGBA(ctx->Visual, 8, 8, 8, 0) )
   {
      /* 24bpp mode */
      ctx->Driver.WriteRGBASpan		= tdfxWriteRGBASpan_RGB888;
      ctx->Driver.WriteRGBSpan		= tdfxWriteRGBSpan_RGB888;
      ctx->Driver.WriteMonoRGBASpan	= tdfxWriteMonoRGBASpan_RGB888;
      ctx->Driver.WriteRGBAPixels	= tdfxWriteRGBAPixels_RGB888;
      ctx->Driver.WriteMonoRGBAPixels	= tdfxWriteMonoRGBAPixels_RGB888;
      ctx->Driver.ReadRGBASpan		= tdfxReadRGBASpan_RGB888;
      ctx->Driver.ReadRGBAPixels	= tdfxReadRGBAPixels_RGB888;
      ctx->Driver.ReadDepthSpan         = tdfxReadDepthSpan_24;
      ctx->Driver.WriteDepthSpan        = tdfxWriteDepthSpan_24;
      ctx->Driver.ReadDepthPixels       = tdfxReadDepthPixels_24;
      ctx->Driver.WriteDepthPixels      = tdfxWriteDepthPixels_24;
   }
   else if ( VISUAL_EQUALS_RGBA(ctx->Visual, 8, 8, 8, 8) )
   {
      /* 32bpp mode */
      ctx->Driver.WriteRGBASpan		= tdfxWriteRGBASpan_ARGB8888;
      ctx->Driver.WriteRGBSpan		= tdfxWriteRGBSpan_ARGB8888;
      ctx->Driver.WriteMonoRGBASpan	= tdfxWriteMonoRGBASpan_ARGB8888;
      ctx->Driver.WriteRGBAPixels	= tdfxWriteRGBAPixels_ARGB8888;
      ctx->Driver.WriteMonoRGBAPixels	= tdfxWriteMonoRGBAPixels_ARGB8888;
      ctx->Driver.ReadRGBASpan		= tdfxReadRGBASpan_ARGB8888;
      ctx->Driver.ReadRGBAPixels	= tdfxReadRGBAPixels_ARGB8888;
      /* This is here for completeness, the Voodoo3 doesn't support
       * 32bpp 3D modes, therefore will never get here. 
       * So fxMesa->haveHwStencil always ends up being TRUE */
      if ( fxMesa->haveHwStencil ) {
	 ctx->Driver.ReadDepthSpan      = tdfxReadDepthSpan_32;
	 ctx->Driver.WriteDepthSpan     = tdfxWriteDepthSpan_32;
	 ctx->Driver.ReadDepthPixels    = tdfxReadDepthPixels_32;
	 ctx->Driver.WriteDepthPixels   = tdfxWriteDepthPixels_32;
      } else {
	 ctx->Driver.ReadDepthSpan      = tdfxReadDepthSpan_24_8;
	 ctx->Driver.WriteDepthSpan     = tdfxWriteDepthSpan_24_8;
	 ctx->Driver.ReadDepthPixels    = tdfxReadDepthPixels_24_8;
	 ctx->Driver.WriteDepthPixels   = tdfxWriteDepthPixels_24_8;

	 ctx->Driver.ReadStencilSpan    = tdfxReadStencilSpan_24_8;
	 ctx->Driver.WriteStencilSpan   = tdfxWriteStencilSpan_24_8;
	 ctx->Driver.ReadStencilPixels  = tdfxReadStencilPixels_24_8;
	 ctx->Driver.WriteStencilPixels = tdfxWriteStencilPixels_24_8;
      }
   }
   else
   {
      abort();
   }

   ctx->Driver.WriteCI8Span		= NULL;
   ctx->Driver.WriteCI32Span		= NULL;
   ctx->Driver.WriteMonoCISpan		= NULL;
   ctx->Driver.WriteCI32Pixels		= NULL;
   ctx->Driver.WriteMonoCIPixels	= NULL;
   ctx->Driver.ReadCI32Span		= NULL;
   ctx->Driver.ReadCI32Pixels		= NULL;
}
