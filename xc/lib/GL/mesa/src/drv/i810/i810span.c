#include "types.h"
#include "i810dd.h"
#include "i810lib.h"
#include "i810dma.h"
#include "i810log.h"
#include "i810span.h"


#define LOCAL_VARS							\
   i810ContextPtr imesa = I810_CONTEXT(ctx);				\
   __DRIdrawablePrivate *dPriv = imesa->driDrawable;			\
   __DRIscreenPrivate *sPriv = imesa->driScreen;			\
   i810ScreenPrivate *i810Screen = imesa->i810Screen;			\
   GLuint pitch = i810Screen->auxPitch;				\
   GLuint height = dPriv->h;    					\
   GLushort *buf = (GLushort *)(sPriv->pFB + i810Screen->fbOffset)

#define INIT_MONO_PIXEL(p) \
   GLushort p = I810_CONTEXT( ctx )->MonoColor;

#define HW_LOCK BEGIN_BOARD_LOCK(0)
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

#define TAG(x) i810##x##_565
#include "spantmp.h"




#define LOCAL_VARS							\
   i810ContextPtr imesa = I810_CONTEXT(ctx);				\
   __DRIdrawablePrivate *dPriv = imesa->driDrawable;			\
   __DRIscreenPrivate *sPriv = imesa->driScreen;			\
   i810ScreenPrivate *i810Screen = imesa->i810Screen;			\
   GLuint pitch = i810Screen->auxPitch;				\
   GLuint height = dPriv->h;    					\
   GLushort *buf = (GLushort *)(sPriv->pFB + i810Screen->fbOffset)

#define INIT_MONO_PIXEL(p) \
   GLushort p = I810_CONTEXT( ctx )->MonoColor;

#define HW_LOCK BEGIN_BOARD_LOCK(0)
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

#define TAG(x) i810##x##_555
#include "spantmp.h"


void i810DDInitSpanFuncs( GLcontext *ctx )
{
   if (1) {
      ctx->Driver.WriteRGBASpan = i810WriteRGBASpan_565;
      ctx->Driver.WriteRGBSpan = i810WriteRGBSpan_565;
      ctx->Driver.WriteMonoRGBASpan = i810WriteMonoRGBASpan_565;
      ctx->Driver.WriteRGBAPixels = i810WriteRGBAPixels_565;
      ctx->Driver.WriteMonoRGBAPixels = i810WriteMonoRGBAPixels_565;
      ctx->Driver.ReadRGBASpan = i810ReadRGBASpan_565;
      ctx->Driver.ReadRGBAPixels = i810ReadRGBAPixels_565;
   } else {
      ctx->Driver.WriteRGBASpan = i810WriteRGBASpan_555;
      ctx->Driver.WriteRGBSpan = i810WriteRGBSpan_555;
      ctx->Driver.WriteMonoRGBASpan = i810WriteMonoRGBASpan_555;
      ctx->Driver.WriteRGBAPixels = i810WriteRGBAPixels_555;
      ctx->Driver.WriteMonoRGBAPixels = i810WriteMonoRGBAPixels_555;
      ctx->Driver.ReadRGBASpan = i810ReadRGBASpan_555;
      ctx->Driver.ReadRGBAPixels = i810ReadRGBAPixels_555;
   }

   ctx->Driver.WriteCI8Span        =NULL;
   ctx->Driver.WriteCI32Span       =NULL;
   ctx->Driver.WriteMonoCISpan     =NULL;
   ctx->Driver.WriteCI32Pixels     =NULL;
   ctx->Driver.WriteMonoCIPixels   =NULL;
   ctx->Driver.ReadCI32Span        =NULL;
   ctx->Driver.ReadCI32Pixels      =NULL;
}
