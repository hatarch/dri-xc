#include "types.h"
#include "mgabuf.h"
#include "mgadd.h"
#include "mgalib.h"
#include "mgadma.h"
#include "mgalog.h"


#define LOCAL_VARS \
   __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;	\
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;			\
   mgaScreenPrivate *mgaScreen = (mgaScreenPrivate *)sPriv->private;	\
   GLuint pitch = mgaScreen->backStride;				\
   GLuint height = dPriv->h;    					\
   GLushort *buf = (GLushort *)(sPriv->pFB + mgaScreen->fbOffset)

#define INIT_MONO_PIXEL(p) \
   GLushort p = MGA_CONTEXT( ctx )->MonoColor;

#define HW_LOCK BEGIN_BOARD_LOCK()
#define HW_UNLOCK END_BOARD_LOCK()
#define Y_FLIP(y) height - y

#define WRITE_RGBA( x, y, r, g, b, a ) 		\
   buf[x+y*pitch] = ( ((r & 0x1f) << 11) |	\
		      ((g & 0x3f) << 5) |	\
		      ((b & 0x1f)))

#define WRITE_PIXEL( x, y, p )  \
   buf[x+y*pitch] = p

#define READ_RGBA( rgba, x, y ) 		\
do {						\
   GLushort p = buf[ x + y*pitch ];		\
   rgba[0] = (p >> 11) & 0x1f;			\
   rgba[1] = (p >> 5) & 0x3f;			\
   rgba[2] = (p >> 0) & 0x1f;			\
   rgba[3] = 0;			/* or 255? */	\
} while(0)

#define TAG(x) mga##x##_565
#include "spantmp.h"





#define LOCAL_VARS \
   __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;	\
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;			\
   mgaScreenPrivate *mgaScreen = (mgaScreenPrivate *)sPriv->private;	\
   GLuint pitch = mgaScreen->backStride;				\
   GLuint height = dPriv->h;    					\
   GLushort *buf = (GLushort *)(sPriv->pFB + mgaScreen->fbOffset)

#define INIT_MONO_PIXEL(p) \
   GLushort p = MGA_CONTEXT( ctx )->MonoColor;

#define HW_LOCK BEGIN_BOARD_LOCK()
#define HW_UNLOCK END_BOARD_LOCK()
#define Y_FLIP(y) height - y

#define WRITE_RGBA( x, y, r, g, b, a ) 		\
   buf[x+y*pitch] = ( ((r & 0x1f) << 10) |	\
		      ((g & 0x1f) << 5) |	\
		      ((b & 0x1f)))

#define WRITE_PIXEL( x, y, p )  \
   buf[x+y*pitch] = p

#define READ_RGBA( rgba, x, y ) 		\
do {						\
   GLushort p = buf[ x + y*pitch ];		\
   rgba[0] = (p >> 10) & 0x1f;			\
   rgba[1] = (p >> 5) & 0x1f;			\
   rgba[2] = (p >> 0) & 0x1f;			\
   rgba[3] = 0;			/* or 255? */	\
} while(0)

#define TAG(x) mga##x##_555
#include "spantmp.h"



#define LOCAL_VARS \
   __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;	\
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;			\
   mgaScreenPrivate *mgaScreen = (mgaScreenPrivate *)sPriv->private;	\
   GLuint pitch = mgaScreen->backStride;				\
   GLuint height = dPriv->h;    					\
   GLushort *buf = (GLushort *)(sPriv->pFB + mgaScreen->fbOffset)


#define INIT_MONO_PIXEL(p) \
   GLuint p = MGA_CONTEXT( ctx )->MonoColor;

#define HW_LOCK BEGIN_BOARD_LOCK()
#define HW_UNLOCK END_BOARD_LOCK()
#define Y_FLIP(y) height - y

#define WRITE_RGBA( x, y, r, g, b, a ) 		\
   buf[x+y*pitch] = ( (r << 24) |	\
		      (g << 16) |	\
		      (b <<  8) |
                      (a <<  0))

#define WRITE_PIXEL( x, y, p )  \
   buf[x+y*pitch] = p

#define READ_RGBA( rgba, x, y ) 		\
do {						\
   GLushort p = buf[ x + y*pitch ];		\
   rgba[0] = (p >> 24) & 0xff;			\
   rgba[1] = (p >> 16) & 0xff;			\
   rgba[2] = (p >> 8) & 0xff;			\
   rgba[3] = (p >> 0) & 0xff;			\
} while(0)

#define TAG(x) mga##x##_8888
#include "spantmp.h"


void mgaDDInitSpans( GLcontext *ctx )
{
   if (1) {
      ctx->Driver.WriteRGBASpan = mgaWriteRGBASpan_565;
      ctx->Driver.WriteRGBSpan = mgaWriteRGBSpan_565;
      ctx->Driver.WriteMonoRGBASpan = mgaWriteMonoRGBASpan_565;
      ctx->Driver.WriteRGBAPixels = mgaWriteRGBAPixels_565;
      ctx->Driver.WriteMonoRGBAPixels = mgaWriteMonoRGBAPixels_565;
      ctx->Driver.ReadRGBASpan = mgaReadRGBASpan_565;
      ctx->Driver.ReadRGBAPixels = mgaReadRGBAPixels_565;
   } else {
      ctx->Driver.WriteRGBASpan = mgaWriteRGBASpan_555;
      ctx->Driver.WriteRGBSpan = mgaWriteRGBSpan_555;
      ctx->Driver.WriteMonoRGBASpan = mgaWriteMonoRGBASpan_555;
      ctx->Driver.WriteRGBAPixels = mgaWriteRGBAPixels_555;
      ctx->Driver.WriteMonoRGBAPixels = mgaWriteMonoRGBAPixels_555;
      ctx->Driver.ReadRGBASpan = mgaReadRGBASpan_555;
      ctx->Driver.ReadRGBAPixels = mgaReadRGBAPixels_555;
   }

   ctx->Driver.WriteCI8Span        =NULL;
   ctx->Driver.WriteCI32Span       =NULL;
   ctx->Driver.WriteMonoCISpan     =NULL;
   ctx->Driver.WriteCI32Pixels     =NULL;
   ctx->Driver.WriteMonoCIPixels   =NULL;
   ctx->Driver.ReadCI32Span        =NULL;
   ctx->Driver.ReadCI32Pixels      =NULL;
}
