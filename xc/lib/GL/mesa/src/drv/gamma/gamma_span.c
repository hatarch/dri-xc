#include "gamma_context.h"
#include "pb.h"

#define DBG 0

#define LOCAL_VARS							\
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);				\
   gammaScreenPtr gammascrn = gmesa->gammaScreen;			\
   __DRIscreenPrivate *sPriv = gmesa->driScreen;			\
   __DRIdrawablePrivate *dPriv = gmesa->driDrawable;			\
   GLuint pitch = sPriv->fbWidth * gammascrn->cpp;		\
   GLuint height = dPriv->h;						\
   char *buf = (char *)(sPriv->pFB +					\
			gmesa->drawOffset +				\
			(dPriv->x * gammascrn->cpp) +			\
			(dPriv->y * pitch));				\
   char *read_buf = (char *)(sPriv->pFB +				\
			     gmesa->readOffset +			\
			     (dPriv->x * gammascrn->cpp) +		\
			     (dPriv->y * pitch));			\
   GLuint p;								\
   (void) read_buf; (void) buf; (void) p

#define LOCAL_DEPTH_VARS				\
   gammaScreenPtr gammascrn = gmesa->gammaScreen;	\
   __DRIdrawablePrivate *dPriv = gmesa->driDrawable;	\
   __DRIscreenPrivate *sPriv = gmesa->driScreen;	\
   GLuint pitch = gammascrn->depthPitch;		\
   GLuint height = dPriv->h;				\
   char *buf = (char *)(sPriv->pFB +			\
			gammascrn->depthOffset +	\
			dPriv->x * gammascrn->cpp +	\
			dPriv->y * pitch)

#define LOCAL_STENCIL_VARS	LOCAL_DEPTH_VARS

#define INIT_MONO_PIXEL( p )	p = gmesa->Color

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

#define Y_FLIP( _y )		(height - _y - 1)


#define HW_LOCK()							\
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);

#define HW_CLIPLOOP()							\
   do {									\
      __DRIdrawablePrivate *dPriv = gmesa->driDrawable;			\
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

#define HW_UNLOCK()


/* ================================================================
 * Color buffer
 */

/* 16 bit, RGB565 color spanline and pixel functions
 */
#define WRITE_RGBA( _x, _y, r, g, b, a )				\
   *(GLushort *)(buf + _x*2 + _y*pitch) = ((((int)r & 0xf8) << 8) |	\
					   (((int)g & 0xfc) << 3) |	\
					   (((int)b & 0xf8) >> 3))

#define WRITE_PIXEL( _x, _y, p )					\
   *(GLushort *)(buf + _x*2 + _y*pitch) = p

#define READ_RGBA( rgba, _x, _y )					\
   do {									\
      GLushort p = *(GLushort *)(read_buf + _x*2 + _y*pitch);		\
      rgba[0] = (p >> 8) & 0xf8;					\
      rgba[1] = (p >> 3) & 0xfc;					\
      rgba[2] = (p << 3) & 0xf8;					\
      rgba[3] = 0xff;							\
      if ( rgba[0] & 0x08 ) rgba[0] |= 0x07;				\
      if ( rgba[1] & 0x04 ) rgba[1] |= 0x03;				\
      if ( rgba[2] & 0x08 ) rgba[2] |= 0x07;				\
   } while (0)

#define TAG(x) gamma##x##_RGB565
#include "spantmp.h"


/* 32 bit, ARGB8888 color spanline and pixel functions
 */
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

#define TAG(x) gamma##x##_ARGB8888
#include "spantmp.h"


/* 16 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d )	\
   *(GLushort *)(buf + _x*2 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )		\
   d = *(GLushort *)(buf + _x*2 + _y*pitch);	

#define TAG(x) gamma##x##_16
#include "depthtmp.h"




/* 32 bit depthbuffer functions.
 */
#define WRITE_DEPTH( _x, _y, d )	\
   *(GLuint *)(buf + _x*4 + _y*pitch) = d;

#define READ_DEPTH( d, _x, _y )		\
   d = *(GLuint *)(buf + _x*4 + _y*pitch);	

#define TAG(x) gamma##x##_32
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
   d = *(GLuint *)(buf + _x*4 + _y*pitch) & ~0xff;	


#define TAG(x) gamma##x##_24_8
#include "depthtmp.h"

#define WRITE_STENCIL( _x, _y, d ) {			\
   GLuint tmp = *(GLuint *)(buf + _x*4 + _y*pitch);	\
   tmp &= 0xffffff00;					\
   tmp |= d & 0xff;					\
   *(GLuint *)(buf + _x*4 + _y*pitch) = tmp;		\
}

#define READ_STENCIL( d, _x, _y )		\
   d = *(GLuint *)(buf + _x*4 + _y*pitch) & 0xff;	

#define TAG(x) gamma##x##_24_8
#include "stenciltmp.h"


static void gammaReadRGBASpan8888( const GLcontext *ctx,
			       GLuint n, GLint x, GLint y,
			       GLubyte rgba[][4])
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
   gammaScreenPtr gammascrn = gmesa->gammaScreen;
   CARD32 dwords1, dwords2, i = 0;
   GLint read = (GLint)n;
   CARD32 data;

   CHECK_DMA_BUFFER(gmesa, 14);
   WRITE(gmesa->buf, LBReadMode, gmesa->LBReadMode & ~(LBReadSrcEnable | LBReadDstEnable));
   WRITE(gmesa->buf, LBWriteMode, LBWriteModeDisable);
   WRITE(gmesa->buf, FBReadMode, (gmesa->FBReadMode & ~FBReadSrcEnable) | FBReadDstEnable | FBDataTypeColor);
   WRITE(gmesa->buf, FilterMode, 0x200); /* Pass FBColorData */
   WRITE(gmesa->buf, FBWriteMode, FBW_UploadColorData | FBWriteModeDisable);
   WRITE(gmesa->buf, StartXSub, (x+n)<<16);
   WRITE(gmesa->buf, StartXDom, x<<16);
   WRITE(gmesa->buf, StartY, y<<16);
   WRITE(gmesa->buf, GLINTCount, 1);
   WRITE(gmesa->buf, dXDom, 0<<16);
   WRITE(gmesa->buf, dY, 1<<16);
   WRITE(gmesa->buf, Render, 1<<18 | 1<<3 | PrimitiveTrapezoid);
   FLUSH_DMA_BUFFER(gmesa);

moredata:

   dwords1 = *(volatile CARD32*)(void *)(((CARD8*)gammascrn->regions[0].map) + (GlintOutFIFOWords));
   dwords2 = *(volatile CARD32*)(void *)(((CARD8*)gammascrn->regions[2].map) + (GlintOutFIFOWords));

#if 0
printf("dwords1 %d dwords2 %d n %d x %d y %d\n",dwords1,dwords2,read,x,y);
#endif

if ((dwords1 == 0) && (dwords2 == 0) && (read < 0)) goto done;

if (dwords1) memcpy((char*)rgba[0], (char*)gammascrn->regions[1].map + 0x1000, dwords1 << 2);
if (dwords2) memcpy((char*)rgba[0], (char*)gammascrn->regions[3].map + 0x1000, dwords2 << 2);

#if 0
   while (dwords1--) {
	data = *(volatile CARD32*)(void *)(((CARD8*)gammascrn->regions[1].map) + (0x1000));
	read--;
#if 1
	rgba[i][0] = (GLubyte)(data & 0xff);
	rgba[i][1] = (GLubyte)((data & 0xff00)>>8);
	rgba[i][2] = (GLubyte)((data & 0xff0000)>>16);
	rgba[i][3] = (GLubyte)((data & 0xff000000)>>24);
#endif
        i++;
   }

   while (dwords2--) {
	data = *(volatile CARD32*)(void *)(((CARD8*)gammascrn->regions[3].map) + (0x1000));
	read--;
#if 1
	rgba[i][0] = (GLubyte)(data & 0xff);
	rgba[i][1] = (GLubyte)((data & 0xff00)>>8);
	rgba[i][2] = (GLubyte)((data & 0xff0000)>>16);
	rgba[i][3] = (GLubyte)((data & 0xff000000)>>24);
#endif
        i++;
   }
#endif

   if (read)
	goto moredata;

done:

   CHECK_DMA_BUFFER(gmesa, 5);
   WRITE(gmesa->buf, LBWriteMode, LBWriteModeEnable);
   WRITE(gmesa->buf, LBReadMode, gmesa->LBReadMode);
   WRITE(gmesa->buf, FBReadMode, gmesa->FBReadMode);
   WRITE(gmesa->buf, FBWriteMode, FBWriteModeEnable);
   WRITE(gmesa->buf, FilterMode, 0x400);
}

void gammaDDInitSpanFuncs( GLcontext *ctx )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);

   switch ( gmesa->gammaScreen->cpp ) {
   case 2:
      ctx->Driver.WriteRGBASpan		= gammaWriteRGBASpan_RGB565;
      ctx->Driver.WriteRGBSpan		= gammaWriteRGBSpan_RGB565;
      ctx->Driver.WriteMonoRGBASpan	= gammaWriteMonoRGBASpan_RGB565;
      ctx->Driver.WriteRGBAPixels	= gammaWriteRGBAPixels_RGB565;
      ctx->Driver.WriteMonoRGBAPixels	= gammaWriteMonoRGBAPixels_RGB565;
      ctx->Driver.ReadRGBASpan		= gammaReadRGBASpan_RGB565;
      ctx->Driver.ReadRGBAPixels	= gammaReadRGBAPixels_RGB565;
      break;

   case 4:
      ctx->Driver.WriteRGBASpan		= gammaWriteRGBASpan_ARGB8888;
      ctx->Driver.WriteRGBSpan		= gammaWriteRGBSpan_ARGB8888;
      ctx->Driver.WriteMonoRGBASpan	= gammaWriteMonoRGBASpan_ARGB8888;
      ctx->Driver.WriteRGBAPixels	= gammaWriteRGBAPixels_ARGB8888;
      ctx->Driver.WriteMonoRGBAPixels	= gammaWriteMonoRGBAPixels_ARGB8888;
#if 1
      ctx->Driver.ReadRGBASpan		= gammaReadRGBASpan_ARGB8888;
#else
      ctx->Driver.ReadRGBASpan		= gammaReadRGBASpan8888;
#endif
      ctx->Driver.ReadRGBAPixels	= gammaReadRGBAPixels_ARGB8888;
      break;

   default:
      break;
   }

   switch ( gmesa->glCtx->Visual->DepthBits ) {
   case 16:
      ctx->Driver.ReadDepthSpan		= gammaReadDepthSpan_16;
      ctx->Driver.WriteDepthSpan	= gammaWriteDepthSpan_16;
      ctx->Driver.ReadDepthPixels	= gammaReadDepthPixels_16;
      ctx->Driver.WriteDepthPixels	= gammaWriteDepthPixels_16;
      break;

   case 24:
      ctx->Driver.ReadDepthSpan		= gammaReadDepthSpan_24_8;
      ctx->Driver.WriteDepthSpan	= gammaWriteDepthSpan_24_8;
      ctx->Driver.ReadDepthPixels	= gammaReadDepthPixels_24_8;
      ctx->Driver.WriteDepthPixels	= gammaWriteDepthPixels_24_8;
#if 0
	 ctx->Driver.ReadStencilSpan = gammaReadStencilSpan_24_8;
	 ctx->Driver.WriteStencilSpan = gammaWriteStencilSpan_24_8;
	 ctx->Driver.ReadStencilPixels = gammaReadStencilPixels_24_8;
	 ctx->Driver.WriteStencilPixels = gammaWriteStencilPixels_24_8;
#endif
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
