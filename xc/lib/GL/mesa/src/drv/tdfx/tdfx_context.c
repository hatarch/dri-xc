/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "dri_glide.h"

#include "tdfx_context.h"
#include "tdfx_dd.h"
#include "tdfx_state.h"
#include "tdfx_vb.h"
#include "tdfx_render.h"
#include "tdfx_pipeline.h"
#include "tdfx_span.h"
#include "tdfx_texman.h"

/* including xf86PciInfo.h causes a bunch of errors */
#ifndef PCI_CHIP_BANSHEE
#define PCI_CHIP_BANSHEE	0x0003
#define PCI_CHIP_VOODOO3	0x0005
#define PCI_CHIP_VOODOO5	0x0009
#endif


#if 0

#if defined(TDFX_PXCONV_TABULAR)
/* These lookup table are used to extract RGB values in [0,255] from
 * 16-bit pixel values.
 */
GLubyte TDFX_PixelToRArray[0x10000];
GLubyte TDFX_PixelToGArray[0x10000];
GLubyte TDFX_PixelToBArray[0x10000];

/*
 * Initialize the TDFX_PixelTo{RGB} arrays.
 * Input: bgrOrder - if TRUE, pixels are in BGR order, else RGB order.
 */
static void tdfxInitPixelTables( tdfxContextPtr fxMesa, GLboolean bgrOrder )
{
   fxMesa->bgrOrder = bgrOrder;

   /*
    * We add a level of braces so that we can define the
    * variable pixel here.
    */
   {
      GLuint pixel = 0;
      for (pixel = 0; pixel <= 0xffff; pixel++) {
	 GLuint r, g, b;
	 if (bgrOrder) {
	    r = (pixel & 0x001F) << 3;
	    g = (pixel & 0x07E0) >> 3;
	    b = (pixel & 0xF800) >> 8;
	 }
	 else {
	    r = (pixel & 0xF800) >> 8;
	    g = (pixel & 0x07E0) >> 3;
	    b = (pixel & 0x001F) << 3;
	 }
	 r = r * 255 / 0xF8;     /* fill in low-order bits */
	 g = g * 255 / 0xFC;
	 b = b * 255 / 0xF8;
	 TDFX_PixelToRArray[pixel] = r;
	 TDFX_PixelToGArray[pixel] = g;
	 TDFX_PixelToBArray[pixel] = b;
      }
   }
}
#endif	/* TDFX_PXCONV_TABULAR */
#endif

GLboolean tdfxCreateContext( Display *dpy, GLvisual *mesaVis,
			     __DRIcontextPrivate *driContextPriv )
{
   tdfxContextPtr fxMesa;
   GLcontext *ctx = driContextPriv->mesaContext;
   __DRIscreenPrivate *sPriv = driContextPriv->driScreenPriv;
   tdfxScreenPrivate *fxScreen = (tdfxScreenPrivate *) sPriv->private;
   TDFXSAREAPriv *saPriv = (TDFXSAREAPriv *) ((char *) sPriv->pSAREA +
					      sizeof(XF86DRISAREARec));


   fxMesa = (tdfxContextPtr) Xmalloc( sizeof(tdfxContextRec) );
   if ( !fxMesa ) {
      return GL_FALSE;
   }
   BZERO(fxMesa, sizeof(tdfxContextRec));

   /* Mirror some important DRI state
    */
   fxMesa->hHWContext = driContextPriv->hHWContext;
   fxMesa->driHwLock = &sPriv->pSAREA->lock;
   fxMesa->driFd = sPriv->fd;

   fxMesa->driScreen = sPriv;
   fxMesa->driContext = driContextPriv;
   fxMesa->fxScreen = fxScreen;
   fxMesa->sarea = saPriv;



   fxMesa->haveHwStencil = ( TDFX_IS_VOODOO5( fxMesa ) &&
			     mesaVis->StencilBits &&
			     mesaVis->DepthBits == 24 );

   fxMesa->screen_width = fxScreen->width;
   fxMesa->screen_height = fxScreen->height;

   fxMesa->new_state = ~0;
   fxMesa->dirty = ~0;

   fxMesa->multitex = 0;

   fxMesa->glCtx = driContextPriv->mesaContext;
   fxMesa->glVis = mesaVis;



   grDRIOpen( sPriv->pFB, fxScreen->regs.map, fxScreen->deviceID,
	      fxScreen->width, fxScreen->height, fxScreen->mem, fxScreen->cpp,
	      fxScreen->stride, fxScreen->fifoOffset, fxScreen->fifoSize,
	      fxScreen->fbOffset, fxScreen->backOffset, fxScreen->depthOffset,
	      fxScreen->textureOffset, fxScreen->textureSize, &saPriv->fifoPtr,
	      &saPriv->fifoRead );





   if (getenv("FX_EMULATE_SINGLE_TMU"))
      fxMesa->haveTwoTMUs = GL_FALSE;




   if ( getenv( "FX_GLIDE_SWAPINTERVAL" ) ) {
      fxMesa->Glide.SwapInterval = atoi( getenv( "FX_GLIDE_SWAPINTERVAL" ) );
   } else {
      fxMesa->Glide.SwapInterval = 1;
   }
   if ( getenv( "FX_MAX_PENDING_SWAPS" ) ) {
      fxMesa->Glide.MaxPendingSwaps = atoi( getenv( "FX_MAX_PENDING_SWAPS" ) );
   } else {
      fxMesa->Glide.MaxPendingSwaps = 2;
   }

   fxMesa->Glide.Initialized = GL_FALSE;
   fxMesa->Glide.Board = 0;


   if ( TDFX_IS_BANSHEE( fxMesa ) ) {
      fxMesa->haveTwoTMUs = GL_FALSE;
   } else {
      fxMesa->haveTwoTMUs = GL_TRUE;
   }



   switch ( mesaVis->DepthBits ) {
   case 16:
      fxMesa->Depth.Clear = 0x0000ffff;
      break;
   case 24:
      fxMesa->Depth.Clear = 0x00ffffff;
      break;
   case 32:
      fxMesa->Depth.Clear = 0xffffffff;
      break;
   };

   fxMesa->stats.swapBuffer = 0;
   fxMesa->stats.reqTexUpload = 0;
   fxMesa->stats.texUpload = 0;
   fxMesa->stats.memTexUpload = 0;

   fxMesa->tmuSrc = TDFX_TMU_NONE;

   if ( TDFX_IS_VOODOO5( fxMesa ) ) {
      ctx->Const.MaxTextureLevels = 12;
      ctx->Const.MaxTextureSize = 2048;
      ctx->Const.NumCompressedTextureFormats = 1;
   } else {
      ctx->Const.MaxTextureLevels = 9;
      ctx->Const.MaxTextureSize = 256;
      ctx->Const.NumCompressedTextureFormats = 0;
   }
   ctx->Const.MaxTextureUnits = TDFX_IS_BANSHEE( fxMesa ) ? 1 : 2;
   ctx->NewState |= NEW_DRVSTATE1;


   ctx->DriverCtx = (void *) fxMesa;

   tdfxDDInitExtensions( ctx );

   tdfxDDInitDriverFuncs( ctx );
   tdfxDDInitStateFuncs( ctx );
   tdfxDDInitRenderFuncs( ctx );
   tdfxDDInitSpanFuncs( ctx );

   ctx->Driver.TriangleCaps = (DD_TRI_CULL |
			       DD_LIGHTING_CULL |
			       DD_TRI_LIGHT_TWOSIDE |
			       /*DD_TRI_STIPPLE |*/
			       DD_TRI_OFFSET);

   if ( ctx->VB )
      tdfxDDRegisterVB( ctx->VB );

   if ( ctx->NrPipelineStages )
      ctx->NrPipelineStages =
	 tdfxDDRegisterPipelineStages( ctx->PipelineStage,
				       ctx->PipelineStage,
				       ctx->NrPipelineStages );

#if 0
#if	defined(FX_PXCONV_TABULAR)
   tdfxInitPixelTables( fxMesa, GL_FALSE ); /* Load tables of pixel colors */
#endif	/* FX_PXCONV_TABULAR */
#endif

   /* Run the config file */
   gl_context_initialize( ctx );

#if 0
   /* HACK: Allocate buffer for vertex data.
    */
   if ( fxMesa->buffer ) {
      ALIGN_FREE( fxMesa->buffer );
   }
   fxMesa->buffer = ALIGN_MALLOC( 2048, 32 );
   fxMesa->buffer_total = 2048;
   fxMesa->buffer_used = 0;
#endif

   tdfxInitState( fxMesa );

   driContextPriv->driverPrivate = (void *) fxMesa;

   return GL_TRUE;
}


static GLboolean tdfxInitVertexFormats( tdfxContextPtr fxMesa )
{
   FxI32 result;
   int i;

   LOCK_HARDWARE( fxMesa );

   grGet( GR_GLIDE_VERTEXLAYOUT_SIZE, sizeof(FxI32), &result );
   for ( i = 0 ; i < TDFX_NUM_LAYOUTS ; i++ ) {
      fxMesa->layout[i] = MALLOC( result );
      if ( !fxMesa->layout[i] ) {
	 UNLOCK_HARDWARE( fxMesa );
	 return GL_FALSE;
      }
   }

   /* Single textured vertex format - 32 bytes.
    */
   grReset( GR_VERTEX_PARAMETER );

   grCoordinateSpace( GR_WINDOW_COORDS );
   grVertexLayout( GR_PARAM_XY,	TDFX_XY_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Z, TDFX_Z_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q, TDFX_Q_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_PARGB, TDFX_ARGB_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST0, TDFX_ST0_OFFSET, GR_PARAM_ENABLE );

   grGlideGetVertexLayout( fxMesa->layout[TDFX_LAYOUT_SINGLE] );

   /* Multitextured vertex format - 40 bytes.
    */
   grReset( GR_VERTEX_PARAMETER );

   grCoordinateSpace( GR_WINDOW_COORDS );
   grVertexLayout( GR_PARAM_XY, TDFX_XY_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Z, TDFX_Z_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q, TDFX_Q_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_PARGB, TDFX_ARGB_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST0, TDFX_ST0_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST1, TDFX_ST1_OFFSET, GR_PARAM_ENABLE );

   grGlideGetVertexLayout( fxMesa->layout[TDFX_LAYOUT_MULTI] );

   /* Projected texture vertex format - 48 bytes.
    */
   grReset( GR_VERTEX_PARAMETER );

   grCoordinateSpace( GR_WINDOW_COORDS );
   grVertexLayout( GR_PARAM_XY, TDFX_XY_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Z, TDFX_Z_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q, TDFX_Q_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_PARGB, TDFX_ARGB_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST0, TDFX_ST0_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST1, TDFX_ST1_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q0, TDFX_Q0_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q1, TDFX_Q1_OFFSET, GR_PARAM_ENABLE );

   grGlideGetVertexLayout( fxMesa->layout[TDFX_LAYOUT_PROJECT] );

   UNLOCK_HARDWARE( fxMesa );

   return GL_TRUE;
}


/*
 * Initialize the state in an tdfxContextPtr struct.
 */
GLboolean tdfxInitContext( __DRIdrawablePrivate *driDrawPriv,
			   tdfxContextPtr fxMesa )
{
   /* KW: Would be nice to make one of these a member of the other.
    */
   FxI32 result[2];

   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, fxMesa );
   }

#if DEBUG_LOCKING
   fprintf(stderr, "Debug locking enabled\n");
#endif

   if ( fxMesa->Glide.Initialized )
      return GL_TRUE;

   fxMesa->width = driDrawPriv->w;
   fxMesa->height = driDrawPriv->h;

   /* We have to use a light lock here, because we can't do any glide
    * operations yet. No use of FX_* functions in this function.
    */
   DRM_LIGHT_LOCK( fxMesa->driFd, fxMesa->driHwLock, fxMesa->hHWContext );

   grGlideInit();
   grSstSelect( fxMesa->Glide.Board );

   fxMesa->Glide.Context = grSstWinOpen( (FxU32) -1,
					 GR_RESOLUTION_NONE,
					 GR_REFRESH_NONE,
					 fxMesa->Glide.ColorFormat,
					 fxMesa->Glide.Origin,
					 2, 1 );

   grDRIResetSAREA();

   DRM_UNLOCK( fxMesa->driFd, fxMesa->driHwLock, fxMesa->hHWContext );

   if ( !fxMesa->Glide.Context )
      return GL_FALSE;


   /* Perform the Glide-dependant part of the context initialization.
    */
   FX_grColorMaskv( fxMesa->glCtx, true4 );

   tdfxTMInit( fxMesa );

   LOCK_HARDWARE( fxMesa );

   if ( fxMesa->glVis->DepthBits > 0 ) {
      grDepthBufferMode(GR_DEPTHBUFFER_ZBUFFER);
   } else {
      grDepthBufferMode(GR_DEPTHBUFFER_DISABLE);
   }

   grGet( GR_ZDEPTH_MIN_MAX, 2 * sizeof(FxI32), result );
   fxMesa->Depth.Clear = result[0];

   grLfbWriteColorFormat( GR_COLORFORMAT_ABGR );

   grGet( GR_TEXTURE_ALIGN, sizeof(FxI32), result );
   fxMesa->Glide.TextureAlign = result[0];

   fxMesa->Glide.State = NULL;
   grGet( GR_GLIDE_STATE_SIZE, sizeof(FxI32), result );
   fxMesa->Glide.State = MALLOC( result[0] );

   fxMesa->Fog.Table = NULL;
   grGet( GR_FOG_TABLE_ENTRIES, sizeof(FxI32), result );
   fxMesa->Fog.Table = MALLOC( result[0] * sizeof(GrFog_t) );

   UNLOCK_HARDWARE( fxMesa );

   if ( !fxMesa->Glide.State || !fxMesa->Fog.Table ) {
      if ( fxMesa->Glide.State )
	 FREE( fxMesa->Glide.State );
      if ( fxMesa->Fog.Table )
	 FREE( fxMesa->Fog.Table );
      return GL_FALSE;
   }

   if ( !tdfxInitVertexFormats( fxMesa ) ) {
      return GL_FALSE;
   }

   LOCK_HARDWARE( fxMesa );

   grGlideGetState( fxMesa->Glide.State );

   if ( getenv( "FX_GLIDE_INFO" ) ) {
      printf( "GR_RENDERER  = %s\n", (char *) grGetString( GR_RENDERER ) );
      printf( "GR_VERSION   = %s\n", (char *) grGetString( GR_VERSION ) );
      printf( "GR_VENDOR    = %s\n", (char *) grGetString( GR_VENDOR ) );
      printf( "GR_HARDWARE  = %s\n", (char *) grGetString( GR_HARDWARE ) );
      printf( "GR_EXTENSION = %s\n", (char *) grGetString( GR_EXTENSION ) );
   }

   UNLOCK_HARDWARE( fxMesa );

   fxMesa->numClipRects = 0;
   fxMesa->pClipRects = NULL;
   fxMesa->scissoredClipRects = GL_FALSE;

   fxMesa->Glide.Initialized = GL_TRUE;

   return GL_TRUE;
}


void tdfxDestroyContext( tdfxContextPtr fxMesa )
{
   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, fxMesa );
   }

   if ( fxMesa ) {
      if (fxMesa->glCtx->Shared->RefCount == 1) {
         /* This share group is about to go away, free our private
          * texture object data.
          */
         struct gl_texture_object *tObj;
         tObj = fxMesa->glCtx->Shared->TexObjectList;
         while (tObj) {
            tdfxTMFreeTexture(fxMesa, tObj);
            tObj = tObj->Next;
         }
      }

      tdfxTMClose(fxMesa);  /* free texture memory */
      XFree( fxMesa );
   }
}
