/*
 * Copyright 1998-2003 VIA Technologies, Inc. All Rights Reserved.
 * Copyright 2001-2003 S3 Graphics, Inc. All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sub license,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the
 * next paragraph) shall be included in all copies or substantial portions
 * of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
 * VIA, S3 GRAPHICS, AND/OR ITS SUPPLIERS BE LIABLE FOR ANY CLAIM, DAMAGES OR
 * OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE,
 * ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
 * DEALINGS IN THE SOFTWARE.
 */

#include "types.h"
#include "savagedd.h"
#include "savagelog.h"
#include "savagespan.h"
#include "savageioctl.h"
#include "savage_bci.h"

#define DBG 0

#define LOCAL_VARS					\
   __DRIdrawablePrivate *dPriv = imesa->driDrawable;	\
   savageScreenPrivate *savageScreen = imesa->savageScreen;	\
   GLuint cpp   = savageScreen->cpp;			\
   GLuint pitch = imesa->aperturePitch;			\
   GLuint height = dPriv->h;				\
   char *buf = (char *)(imesa->drawMap +		\
			dPriv->x * cpp +		\
			dPriv->y * pitch);		\
   char *read_buf = (char *)(imesa->readMap +		\
			     dPriv->x * cpp +		\
			     dPriv->y * pitch); 	\
   GLuint p = SAVAGE_CONTEXT( ctx )->MonoColor;         \
   (void) read_buf; (void) buf; (void) p

#define LOCAL_DEPTH_VARS				\
   __DRIdrawablePrivate *dPriv = imesa->driDrawable;	\
   savageScreenPrivate *savageScreen = imesa->savageScreen;	\
   GLuint zpp   = savageScreen->zpp;			\
   GLuint pitch = imesa->aperturePitch;			\
   GLuint height = dPriv->h;				\
   char *buf = (char *)(imesa->apertureBase[TARGET_DEPTH] +	\
			dPriv->x * zpp +			\
			dPriv->y * pitch)

#define LOCAL_STENCIL_VARS LOCAL_DEPTH_VARS

#define INIT_MONO_PIXEL(p)

#define CLIPPIXEL(_x,_y) (_x >= minx && _x < maxx && \
			  _y >= miny && _y < maxy)


#define CLIPSPAN( _x, _y, _n, _x1, _n1, _i )				\
   if ( _y < miny || _y >= maxy ) {					\
      _n1 = 0, _x1 = x;							\
   } else {								\
      _n1 = _n;								\
      _x1 = _x;								\
      if ( _x1 < minx ) _i += (minx-_x1), n1 -= (minx-_x1), _x1 = minx; \
      if ( _x1 + _n1 >= maxx ) n1 -= (_x1 + n1 - maxx);		        \
   }

#define Y_FLIP(_y) (height - _y - 1)

#define HW_LOCK() savageContextPtr imesa = SAVAGE_CONTEXT(ctx); \
                  WAIT_IDLE_EMPTY;\

#define HW_CLIPLOOP()						\
  do {								\
    __DRIdrawablePrivate *dPriv = imesa->driDrawable;		\
    int _nc = dPriv->numClipRects;				\
    while (_nc--) {						\
       int minx = dPriv->pClipRects[_nc].x1 - dPriv->x;		\
       int miny = dPriv->pClipRects[_nc].y1 - dPriv->y; 	\
       int maxx = dPriv->pClipRects[_nc].x2 - dPriv->x;		\
       int maxy = dPriv->pClipRects[_nc].y2 - dPriv->y;


#define HW_ENDCLIPLOOP()			\
    }						\
  } while (0)

#if 0
#define HW_UNLOCK()				\
    UNLOCK_HARDWARE(imesa);
#endif
#define HW_UNLOCK()	{ }


/* 16 bit, 565 rgb color spanline and pixel functions
 */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
do{									\
   *(GLushort *)(buf + (_x<<1) + _y*pitch)  = ( (((int)r & 0xf8) << 8) |\
		                             (((int)g & 0xfc) << 3) |	\
		                             (((int)b & 0xf8) >> 3));	\
}while(0)
#define WRITE_PIXEL( _x, _y, p )  \
do{								\
   *(GLushort *)(buf + (_x<<1) + _y*pitch) = p;			\
}while(0)

#define READ_RGBA( rgba, _x, _y )				\
do {								\
   GLushort p = *(GLushort *)(read_buf + (_x<<1) + _y*pitch);	\
   rgba[0] = (((p >> 11) & 0x1f) * 255) >>5;			\
   rgba[1] = (((p >>  5) & 0x3f) * 255) >>6;			\
   rgba[2] = (((p >>  0) & 0x1f) * 255) >>5;			\
   rgba[3] = 255;						\
} while(0)

#define TAG(x) savage##x##_565
#include "spantmp.h"


/* 32 bit, 8888 ARGB color spanline and pixel functions
 */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLuint *)(buf + (_x<<2) + _y*pitch)  = ( ((GLuint)a << 24) |	\
		                            ((GLuint)r << 16) |	\
		                            ((GLuint)g << 8) |	\
		                            ((GLuint)b ))
#define WRITE_PIXEL( _x, _y, p )  \
   *(GLuint *)(buf + (_x<<2) + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )				\
do {								\
   GLuint p = *(GLuint *)(read_buf + (_x<<2) + _y*pitch);	\
   rgba[0] = (p >> 16) & 0xFF;			\
   rgba[1] = (p >>  8) & 0xFF;			\
   rgba[2] = (p >>  0) & 0xFF;			\
   rgba[3] = 0xFF;				\
} while(0)

#define TAG(x) savage##x##_8888
#include "spantmp.h"




/* 16 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d ) \
do{							\
    *(GLushort *)(buf + (_x<<1) + _y*pitch)  = d;	\
}while(0)
    
#define READ_DEPTH( d, _x, _y ) \
do{							\
    d = *(GLushort *)(buf + (_x<<1) + _y*pitch);	\
}while(0)
       
/*     d = 0xffff; */
       
#define TAG(x) savage##x##_16
#include "depthtmp.h"
       




/* 8-bit stencil /24-bit depth depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d ) {			\
   GLuint tmp = *(GLuint *)(buf + (_x<<2) + _y*pitch);	\
   tmp &= 0xFF000000;					\
   tmp |= d;						\
   *(GLuint *)(buf + (_x<<2) + _y*pitch)  = tmp;		\
}

#define READ_DEPTH( d, _x, _y )	\
   d = *(GLuint *)(buf + (_x<<2) + _y*pitch) & 0x00FFFFFF;

/*     d = 0x00ffffff; */

#define TAG(x) savage##x##_8_24
#include "depthtmp.h"


#define WRITE_STENCIL( _x, _y, d ) {                    \
   GLuint tmp = *(GLuint *)(buf + (_x<<2) + _y*pitch);     \
   tmp &= 0x00FFFFFF;                                   \
   tmp |= (((GLuint)d)<<24) & 0xFF000000;               \
   *(GLuint *)(buf + (_x<<2) + _y*pitch) = tmp;            \
}
            
#define READ_STENCIL( d, _x, _y )               \
   d = (GLstencil)((*(GLuint *)(buf + (_x<<2) + _y*pitch) & 0xFF000000) >> 24);
                
#define TAG(x) savage##x##_8_24
#include "stenciltmp.h"
                


void savageDDInitSpanFuncs( GLcontext *ctx )
{
   savageContextPtr imesa = SAVAGE_CONTEXT(ctx);
   
   switch (imesa->savageScreen->cpp) 
   {
   case 2:
      ctx->Driver.WriteRGBASpan = savageWriteRGBASpan_565;
      ctx->Driver.WriteRGBSpan = savageWriteRGBSpan_565;
      ctx->Driver.WriteMonoRGBASpan = savageWriteMonoRGBASpan_565;
      ctx->Driver.WriteRGBAPixels = savageWriteRGBAPixels_565;
      ctx->Driver.WriteMonoRGBAPixels = savageWriteMonoRGBAPixels_565;
      ctx->Driver.ReadRGBASpan = savageReadRGBASpan_565;
      ctx->Driver.ReadRGBAPixels = savageReadRGBAPixels_565;
   
      break;

   case 4:
      ctx->Driver.WriteRGBASpan = savageWriteRGBASpan_8888;
      ctx->Driver.WriteRGBSpan = savageWriteRGBSpan_8888;
      ctx->Driver.WriteMonoRGBASpan = savageWriteMonoRGBASpan_8888;
      ctx->Driver.WriteRGBAPixels = savageWriteRGBAPixels_8888;
      ctx->Driver.WriteMonoRGBAPixels = savageWriteMonoRGBAPixels_8888;
      ctx->Driver.ReadRGBASpan = savageReadRGBASpan_8888;
      ctx->Driver.ReadRGBAPixels = savageReadRGBAPixels_8888;
   }

   switch (imesa->savageScreen->zpp)
   {
   case 2: 
       ctx->Driver.ReadDepthSpan = savageReadDepthSpan_16;
       ctx->Driver.WriteDepthSpan = savageWriteDepthSpan_16;
       ctx->Driver.ReadDepthPixels = savageReadDepthPixels_16;
       ctx->Driver.WriteDepthPixels = savageWriteDepthPixels_16;
       
       break;
   case 4: 
       ctx->Driver.ReadDepthSpan = savageReadDepthSpan_8_24;
       ctx->Driver.WriteDepthSpan = savageWriteDepthSpan_8_24;
       ctx->Driver.ReadDepthPixels = savageReadDepthPixels_8_24;
       ctx->Driver.WriteDepthPixels = savageWriteDepthPixels_8_24;    
#if HW_STENCIL
       ctx->Driver.ReadStencilSpan = savageReadStencilSpan_8_24;
       ctx->Driver.WriteStencilSpan = savageWriteStencilSpan_8_24;
       ctx->Driver.ReadStencilPixels = savageReadStencilPixels_8_24;
       ctx->Driver.WriteStencilPixels = savageWriteStencilPixels_8_24;
#endif       
       break;   
   
   }
   /*ctx->Driver.Bitmap = savageDDBitmap;*/
   ctx->Driver.WriteCI8Span        =NULL;
   ctx->Driver.WriteCI32Span       =NULL;
   ctx->Driver.WriteMonoCISpan     =NULL;
   ctx->Driver.WriteCI32Pixels     =NULL;
   ctx->Driver.WriteMonoCIPixels   =NULL;
   ctx->Driver.ReadCI32Span        =NULL;
   ctx->Driver.ReadCI32Pixels      =NULL;
}
