/* $XFree86$ */
/*
 * Copyright 2000 VA Linux Systems Inc., Fremont, California.
 *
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
 * VA LINUX SYSTEMS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
 * OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * Original rewrite:
 *    Gareth Hughes <gareth@valinux.com>, 29 Sep - 1 Oct 2000
 *
 * Authors:
 *    Gareth Hughes <gareth@valinux.com>
 *    Brian Paul <brianp@valinux.com>
 */

#include "dri_glide.h"

#include "tdfx_context.h"
#include "tdfx_pixels.h"
#include "tdfx_render.h"
#include "tdfx_state.h"
#include "tdfx_span.h"
#include "tdfx_tex.h"
#include "tdfx_texman.h"
#include "tdfx_tris.h"
#include "tdfx_vb.h"

#include "swrast/swrast.h"
#include "swrast_setup/swrast_setup.h"
#include "array_cache/acache.h"

#include "tnl/tnl.h"
#include "tnl/t_pipeline.h"

#include "extensions.h"
#if defined(USE_X86_ASM)
#include "X86/common_x86_asm.h"
#endif

#define TDFX_DATE	"20010504"

#ifndef TDFX_DEBUG
int TDFX_DEBUG = (0
/*  		  | DEBUG_ALWAYS_SYNC */
		  | DEBUG_VERBOSE_API
/*		  | DEBUG_VERBOSE_MSG */
/*		  | DEBUG_VERBOSE_LRU */
  		  | DEBUG_VERBOSE_DRI
/*  		  | DEBUG_VERBOSE_IOCTL */
/*   		  | DEBUG_VERBOSE_2D */
/*   		  | DEBUG_VERBOSE_TEXTURE */
   );
#endif


#if 0
/* Example extension function.
 */
static void tdfxFooBarEXT( GLint i )
{
   printf( "You called glFooBarEXT( %d )\n", i );
}
#endif


/* Return uptodate buffer size information.
 */
static void tdfxGetBufferSize( GLcontext *ctx,
			       GLuint *width, GLuint *height )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   LOCK_HARDWARE( tmesa );
   *width = tmesa->width;
   *height = tmesa->height;
   UNLOCK_HARDWARE( tmesa );
}


/* KW: Put the word Mesa in the render string because quakeworld
 * checks for this rather than doing a glGet(GL_MAX_TEXTURE_SIZE).
 * Why?
 */
static const GLubyte *tdfxGetString( GLcontext *ctx, GLenum name )
{
   tdfxContextPtr tmesa = (tdfxContextPtr) ctx->DriverCtx;

   switch ( name ) {
   case GL_VENDOR:
      return (GLubyte *)"VA Linux Systems, Inc.";

   case GL_RENDERER: {
      static char buffer[128];
      char hardware[128];

      LOCK( strcpy( hardware, grGetString( GR_HARDWARE ) ); );

      if ( strcmp( hardware, "Voodoo3 (tm)" ) == 0 ) {
	 strcpy( hardware, "Voodoo3" );
      }
      else if ( strcmp( hardware, "Voodoo Banshee (tm)" ) == 0 ) {
	 strcpy( hardware, "VoodooBanshee" );
      }
      else if ( strcmp( hardware, "Voodoo4 (tm)" ) == 0 ) {
	 strcpy( hardware, "Voodoo4" );
      }
      else if ( strcmp( hardware, "Voodoo5 (tm)" ) == 0 ) {
	 strcpy( hardware, "Voodoo5" );
      }
      else {
	 /* Unexpected result: replace spaces with hyphens */
	 int i;
	 for ( i = 0 ; hardware[i] ; i++ ) {
	    if ( hardware[i] == ' ' || hardware[i] == '\t' )
	       hardware[i] = '-';
	 }
      }
      /* Now make the GL_RENDERER string */
      sprintf( buffer, "Mesa DRI %s " TDFX_DATE, hardware );

      /* Append any CPU-specific information.
       */
#ifdef USE_X86_ASM
      if ( _mesa_x86_cpu_features ) {
	 strncat( buffer, " x86", 4 );
      }
#ifdef USE_MMX_ASM
      if ( cpu_has_mmx ) {
	 strncat( buffer, "/MMX", 4 );
      }
#endif
#ifdef USE_3DNOW_ASM
      if ( cpu_has_3dnow ) {
	 strncat( buffer, "/3DNow!", 7 );
      }
#endif
#ifdef USE_SSE_ASM
      if ( cpu_has_xmm ) {
	 strncat( buffer, "/SSE", 4 );
      }
#endif
#endif
      return (GLubyte *)buffer;
   }

   default:
      return NULL;
   }
}


/*
 * Return the current value of the occlusion test flag and
 * reset the flag (hardware counters) to false.
 */
static GLboolean get_occlusion_result( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);
   GLboolean result;

   LOCK_HARDWARE( tmesa );

   if ( ctx->Depth.OcclusionTest ) {
      if ( ctx->OcclusionResult ) {
	 result = GL_TRUE;		/* result of software rendering */
      }
      else {
	 FxI32 zfail, in;
	 zfail = tdfxGlideGetInteger( GR_STATS_PIXELS_DEPTHFUNC_FAIL );
	 in = tdfxGlideGetInteger( GR_STATS_PIXELS_IN );
	 if ( in == zfail ) {
	    result = GL_FALSE;		/* geom was completely occluded */
	 } else {
	    result = GL_TRUE;		/* all or part of geom was visible */
	 }
      }
   }
   else {
      result = ctx->OcclusionResultSaved;
   }

   /* reset results now */
   grReset( GR_STATS_PIXELS );
   ctx->OcclusionResult = GL_FALSE;
   ctx->OcclusionResultSaved = GL_FALSE;

   UNLOCK_HARDWARE( tmesa );

   return result;
}

/*
 * We're only implementing this function to handle the
 * GL_OCCLUSTION_TEST_RESULT_HP case.  It's special because it
 * has a side-effect: resetting the occlustion result flag.
 */
static GLboolean tdfxGetBooleanv( GLcontext *ctx,
				  GLenum pname, GLboolean *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}

static GLboolean tdfxGetDoublev( GLcontext *ctx,
				 GLenum pname, GLdouble *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = (GLdouble) get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}

static GLboolean tdfxGetFloatv( GLcontext *ctx,
				GLenum pname, GLfloat *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = (GLfloat) get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}

static GLboolean tdfxGetIntegerv( GLcontext *ctx,
				  GLenum pname, GLint *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = (GLint) get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}



#define VISUAL_EQUALS_RGBA( vis, r, g, b, a )				\
   ( ( vis.redBits == r ) && ( vis.greenBits == g ) &&			\
     ( vis.blueBits == b ) && ( vis.alphaBits == a ) )

static void tdfxInitDriverFuncs( GLcontext *ctx )
{
   ctx->Driver.GetBufferSize		= tdfxGetBufferSize;
   ctx->Driver.GetString		= tdfxGetString;
   ctx->Driver.Error			= NULL;

   /* Pixel path fallbacks.
    */
   ctx->Driver.Accum                    = _swrast_Accum;
   ctx->Driver.Bitmap                   = _swrast_Bitmap;
   ctx->Driver.CopyPixels               = _swrast_CopyPixels;
   ctx->Driver.DrawPixels               = _swrast_DrawPixels;
   ctx->Driver.ReadPixels               = _swrast_ReadPixels;
   ctx->Driver.ResizeBuffersMESA        = _swrast_alloc_buffers;

   /* Accelerated paths
    */
   if ( VISUAL_EQUALS_RGBA( ctx->Visual, 8, 8, 8, 8 ) ) {
      ctx->Driver.DrawPixels		= tdfx_drawpixels_RGBA8888;
      ctx->Driver.ReadPixels		= tdfx_readpixels_RGBA8888;
   }
   else if ( VISUAL_EQUALS_RGBA( ctx->Visual, 5, 6, 5, 0 ) ) {
      ctx->Driver.ReadPixels		= tdfx_readpixels_RGB565;
   }

   ctx->Driver.GetBooleanv		= tdfxGetBooleanv;
   ctx->Driver.GetDoublev		= tdfxGetDoublev;
   ctx->Driver.GetFloatv		= tdfxGetFloatv;
   ctx->Driver.GetIntegerv		= tdfxGetIntegerv;
   ctx->Driver.GetPointerv		= NULL;
}


/*
 * Enable/Disable the extensions for this context.
 */
static void tdfxInitExtensions( GLcontext *ctx )
{
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   _mesa_enable_extension( ctx, "GL_HP_occlusion_test" );
   _mesa_enable_extension( ctx, "GL_EXT_paletted_texture" );
   _mesa_enable_extension( ctx, "GL_EXT_texture_lod_bias" );

   if ( ctx->Const.MaxTextureUnits > 1 ) {
      _mesa_enable_extension( ctx, "GL_EXT_texture_env_add" );
      _mesa_enable_extension( ctx, "GL_ARB_multitexture" );
   }

   if ( TDFX_IS_NAPALM( tmesa ) ) {
#if 0
      _mesa_enable_extension( ctx, "GL_ARB_texture_compression" );
      _mesa_enable_extension( ctx, "GL_3DFX_texture_compression_FXT1" );
#endif
      _mesa_enable_extension( ctx, "GL_EXT_texture_env_combine" );
   }

   if ( tmesa->state.stencil.hwBuffer ) {
      _mesa_enable_extension( ctx, "GL_EXT_stencil_wrap" );
   }

   /* Example of hooking in an extension function.
    * For DRI-based drivers, also see __driRegisterExtensions in the
    * tdfx_xmesa.c file.
    */
#if 0
   {
      void **dispatchTable = (void **) ctx->Exec;
      const int _gloffset_FooBarEXT = 555; /* just an example number! */
      const int tabSize = _glapi_get_dispatch_table_size();
      assert(_gloffset_FooBarEXT < tabSize);
      dispatchTable[_gloffset_FooBarEXT] = (void *) tdfxFooBarEXT;
      /* XXX You would also need to hook into the display list dispatch
       * table.  Really, the implementation of extensions might as well
       * be in the core of Mesa since core Mesa and the device driver
       * is one big shared lib.
       */
   }
#endif
}


/* =============================================================
 * External DRI DD interface
 */

static const struct gl_pipeline_stage *tdfx_pipeline[] = {
   &_tnl_vertex_transform_stage,
   &_tnl_normal_transform_stage,
   &_tnl_lighting_stage,	/* REMOVE: fog coord stage */
   &_tnl_texgen_stage,
   &_tnl_texture_transform_stage,
				/* REMOVE: point attenuation stage */
   &_tnl_render_stage,
   0,
};


GLboolean tdfxCreateContext( Display *dpy, const __GLcontextModes *mesaVis,
			     __DRIcontextPrivate *driContextPriv,
                             void *sharedContextPrivate )
{
   tdfxContextPtr tmesa;
   GLcontext *ctx, *shareCtx;
   __DRIscreenPrivate *sPriv = driContextPriv->driScreenPriv;
   tdfxScreenPrivate *fxScreen = (tdfxScreenPrivate *) sPriv->private;
   TDFXSAREAPriv *saPriv = (TDFXSAREAPriv *) ((char *) sPriv->pSAREA +
					      fxScreen->sarea_priv_offset);

   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, __FUNCTION__"(): offset=0x%x\n",
	       fxScreen->sarea_priv_offset );
   }

   /* Allocate tdfx context */
   tmesa = (tdfxContextPtr) CALLOC_STRUCT( tdfx_context );
   if ( !tmesa )
      return GL_FALSE;

   /* Allocate the Mesa context */
   if ( sharedContextPrivate ) {
      shareCtx = ((tdfxContextPtr)sharedContextPrivate)->glCtx;
   } else {
      shareCtx = NULL;
   }
   tmesa->glCtx = _mesa_create_context( mesaVis, shareCtx, tmesa, GL_TRUE );
   if ( !tmesa->glCtx ) {
      FREE( tmesa );
      return GL_FALSE;
   }
   driContextPriv->driverPrivate = tmesa;

   /* Mirror some important DRI state
    */
   tmesa->dri.hwContext = driContextPriv->hHWContext;
   tmesa->dri.hwLock = &sPriv->pSAREA->lock;
   tmesa->dri.fd = sPriv->fd;

   tmesa->dri.screen = sPriv;
   tmesa->dri.context = driContextPriv;
   tmesa->tdfxScreen = fxScreen;
   tmesa->sarea = saPriv;

   tmesa->state.stencil.hwBuffer = ( TDFX_IS_NAPALM( tmesa ) &&
				     mesaVis->stencilBits &&
				     mesaVis->depthBits == 24 );

   tmesa->state.color.width = fxScreen->width;
   tmesa->state.color.height = fxScreen->height;

   tmesa->new_gl_state = ~0;
   tmesa->new_state = ~0;
   tmesa->dirty = ~0;

   fprintf( stderr, "*** sarea=0x%08x ptr=0x%08x read=0x%08x\n",
	    saPriv, &saPriv->fifoPtr, &saPriv->fifoRead );

   grDRIOpen( sPriv->pFB, fxScreen->regs.map, fxScreen->deviceID,
	      fxScreen->width, fxScreen->height, fxScreen->mem, fxScreen->cpp,
	      fxScreen->stride, fxScreen->fifoOffset, fxScreen->fifoSize,
	      fxScreen->fbOffset, fxScreen->backOffset, fxScreen->depthOffset,
	      fxScreen->textureOffset, fxScreen->textureSize, &saPriv->fifoPtr,
	      &saPriv->fifoRead );

   if ( getenv( "FX_GLIDE_SWAPINTERVAL" ) ) {
      tmesa->glide.swapInterval = atoi( getenv( "FX_GLIDE_SWAPINTERVAL" ) );
   } else {
      tmesa->glide.swapInterval = 1;
   }
   if ( getenv( "FX_MAX_PENDING_SWAPS" ) ) {
      tmesa->glide.maxPendingSwaps = atoi( getenv( "FX_MAX_PENDING_SWAPS" ) );
   } else {
      tmesa->glide.maxPendingSwaps = 2;
   }

   tmesa->glide.initialized = GL_FALSE;
   tmesa->glide.board = 0;

   tmesa->stats.swapBuffer = 0;
   tmesa->stats.reqTexUpload = 0;
   tmesa->stats.texUpload = 0;
   tmesa->stats.memTexUpload = 0;

   tmesa->state.texture.source = TDFX_TMU_NONE;

   ctx = tmesa->glCtx;
   if ( TDFX_IS_NAPALM( tmesa ) ) {
      ctx->Const.MaxTextureLevels = 12;
      ctx->Const.MaxTextureSize = 2048;
      ctx->Const.NumCompressedTextureFormats = 0;
   } else {
      ctx->Const.MaxTextureLevels = 9;
      ctx->Const.MaxTextureSize = 256;
      ctx->Const.NumCompressedTextureFormats = 0;
   }
   if ( getenv( "FX_EMULATE_SINGLE_TMU" ) || TDFX_IS_BANSHEE( tmesa ) ) {
      ctx->Const.MaxTextureUnits = 1;
   } else {
      ctx->Const.MaxTextureUnits = 2;
   }

   /* No wide points.
    */
   ctx->Const.MinPointSize = 1.0;
   ctx->Const.MinPointSizeAA = 1.0;
   ctx->Const.MaxPointSize = 1.0;
   ctx->Const.MaxPointSizeAA = 1.0;

   /* Disable wide lines as we can't antialias them correctly in
    * hardware.
    */
   ctx->Const.MinLineWidth = 1.0;
   ctx->Const.MinLineWidthAA = 1.0;
   ctx->Const.MaxLineWidth = 1.0;
   ctx->Const.MaxLineWidthAA = 1.0;
   ctx->Const.LineWidthGranularity = 1.0;

   /* Initialize the software rasterizer and helper modules.
    */
   _swrast_CreateContext( ctx );
   _ac_CreateContext( ctx );
   _tnl_CreateContext( ctx );
   _swsetup_CreateContext( ctx );

   /* Install the customized pipeline:
    */
   _tnl_destroy_pipeline( ctx );
   _tnl_install_pipeline( ctx, tdfx_pipeline );

   /* Configure swrast to match hardware characteristics:
    */
   _swrast_allow_pixel_fog( ctx, GL_TRUE );
   _swrast_allow_vertex_fog( ctx, GL_FALSE );

   tdfxInitExtensions( ctx );
   tdfxInitDriverFuncs( ctx );
   tdfxInitStateFuncs( ctx );
   tdfxInitRenderFuncs( ctx );
   tdfxInitSpanFuncs( ctx );
   tdfxInitTriFuncs( ctx );
   tdfxInitVB( ctx );

   tdfxInitState( tmesa );

   return GL_TRUE;
}


static GLboolean tdfxInitVertexFormats( tdfxContextPtr tmesa )
{
   FxI32 size;
   int i;

   LOCK_HARDWARE( tmesa );

   size = tdfxGlideGetInteger( GR_GLIDE_VERTEXLAYOUT_SIZE );
   for ( i = 0 ; i < TDFX_NUM_LAYOUTS ; i++ ) {
      tmesa->state.vertex.layout[i] = MALLOC( size );
      if ( !tmesa->state.vertex.layout[i] ) {
	 UNLOCK_HARDWARE( tmesa );
	 return GL_FALSE;
      }
   }

   /* Tiny vertex format - 16 bytes.
    */
   grReset( GR_VERTEX_PARAMETER );
   grCoordinateSpace( GR_WINDOW_COORDS );
   grVertexLayout( GR_PARAM_XY,	TDFX_XY_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Z, TDFX_Z_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_PARGB, TDFX_Q_OFFSET, GR_PARAM_ENABLE );
   grGlideGetVertexLayout( tmesa->state.vertex.layout[TDFX_LAYOUT_TINY] );

   /* Single textured vertex format - 32 bytes.
    */
   grReset( GR_VERTEX_PARAMETER );
   grCoordinateSpace( GR_WINDOW_COORDS );
   grVertexLayout( GR_PARAM_XY,	TDFX_XY_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Z, TDFX_Z_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q, TDFX_Q_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_PARGB, TDFX_ARGB_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST0, TDFX_ST0_OFFSET, GR_PARAM_ENABLE );
   grGlideGetVertexLayout( tmesa->state.vertex.layout[TDFX_LAYOUT_SINGLE] );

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
   grGlideGetVertexLayout( tmesa->state.vertex.layout[TDFX_LAYOUT_MULTI] );

   /* Projected texture vertex format - 48 bytes.
    */
   grReset( GR_VERTEX_PARAMETER );
   grCoordinateSpace( GR_WINDOW_COORDS );
   grVertexLayout( GR_PARAM_XY, TDFX_XY_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Z, TDFX_Z_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q, TDFX_Q_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_PARGB, TDFX_ARGB_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST0, TDFX_ST0_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q0, TDFX_Q0_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_ST1, TDFX_ST1_OFFSET, GR_PARAM_ENABLE );
   grVertexLayout( GR_PARAM_Q1, TDFX_Q1_OFFSET, GR_PARAM_ENABLE );
   grGlideGetVertexLayout( tmesa->state.vertex.layout[TDFX_LAYOUT_PROJECT] );

   UNLOCK_HARDWARE( tmesa );

   return GL_TRUE;
}


/*
 * Initialize the state in an tdfxContextPtr struct.
 */
static GLboolean
tdfxInitContext( __DRIdrawablePrivate *driDrawPriv, tdfxContextPtr tmesa )
{
   GLcontext *ctx = tmesa->glCtx;
   FxI32 size;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, tmesa );
   }

#if DEBUG_LOCKING
   fprintf(stderr, "Debug locking enabled\n");
#endif

   if ( tmesa->glide.initialized )
      return GL_TRUE;

   tmesa->width = driDrawPriv->w;
   tmesa->height = driDrawPriv->h;

   /* We have to use a light lock here, because we can't do any glide
    * operations yet. No use of FX_* functions in this function.
    */
   DRM_LIGHT_LOCK( tmesa->dri.fd, tmesa->dri.hwLock, tmesa->dri.hwContext );

   grGlideInit();
   grSstSelect( tmesa->glide.board );

   tmesa->glide.context = grSstWinOpen( (FxU32) -1,
					GR_RESOLUTION_NONE,
					GR_REFRESH_NONE,
					tmesa->glide.colorFormat,
					tmesa->glide.origin,
					2, 1 );

   grDRIResetSAREA();

   DRM_UNLOCK( tmesa->dri.fd, tmesa->dri.hwLock, tmesa->dri.hwContext );

   if ( !tmesa->glide.context )
      return GL_FALSE;


   /* Perform the Glide-dependant part of the context initialization.
    */
   tdfxGlideColorMask( ctx, GL_TRUE );

   tdfxTMInit( tmesa );

   LOCK_HARDWARE( tmesa );

   if ( ctx->Visual.depthBits > 0 ) {
      grDepthBufferMode( GR_DEPTHBUFFER_ZBUFFER );
   } else {
      grDepthBufferMode( GR_DEPTHBUFFER_DISABLE );
   }

   grLfbWriteColorFormat( GR_COLORFORMAT_ABGR );

   tmesa->glide.textureAlign = tdfxGlideGetInteger( GR_TEXTURE_ALIGN );

   tmesa->glide.state = NULL;
   size = tdfxGlideGetInteger( GR_GLIDE_STATE_SIZE );
   tmesa->glide.state = MALLOC( size );

   tmesa->state.fog.table = NULL;
   size = tdfxGlideGetInteger( GR_FOG_TABLE_ENTRIES );
   tmesa->state.fog.table = MALLOC( size * sizeof(GrFog_t) );

   UNLOCK_HARDWARE( tmesa );

   if ( !tmesa->glide.state || !tmesa->state.fog.table ) {
      if ( tmesa->glide.state )
	 FREE( tmesa->glide.state );
      if ( tmesa->state.fog.table )
	 FREE( tmesa->state.fog.table );
      return GL_FALSE;
   }

   if ( !tdfxInitVertexFormats( tmesa ) ) {
      return GL_FALSE;
   }

   LOCK_HARDWARE( tmesa );

   grGlideGetState( tmesa->glide.state );

   if ( getenv( "FX_GLIDE_INFO" ) ) {
      printf( "GR_RENDERER  = %s\n", (char *) grGetString( GR_RENDERER ) );
      printf( "GR_VERSION   = %s\n", (char *) grGetString( GR_VERSION ) );
      printf( "GR_VENDOR    = %s\n", (char *) grGetString( GR_VENDOR ) );
      printf( "GR_HARDWARE  = %s\n", (char *) grGetString( GR_HARDWARE ) );
      printf( "GR_EXTENSION = %s\n", (char *) grGetString( GR_EXTENSION ) );
   }

   UNLOCK_HARDWARE( tmesa );

   tmesa->numClipRects = 0;
   tmesa->pClipRects = NULL;
   tmesa->scissoredClipRects = GL_FALSE;

   tmesa->glide.initialized = GL_TRUE;

   return GL_TRUE;
}


void
tdfxDestroyContext( __DRIcontextPrivate *driContextPriv )
{
   tdfxContextPtr tmesa = (tdfxContextPtr) driContextPriv->driverPrivate;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, tmesa );
   }

   if ( tmesa ) {
      GLcontext *ctx = tmesa->glCtx;
      struct gl_texture_object *tObj;

      if ( ctx->Shared->RefCount == 1 ) {
         /* This share group is about to go away, free our private
          * texture object data.
          */
	 LOCK_HARDWARE( tmesa );
         for ( tObj = ctx->Shared->TexObjectList ; tObj ; tObj = tObj->Next ) {
            tdfxTMFreeTextureLocked( tmesa, tObj );
         }
	 UNLOCK_HARDWARE( tmesa );
      }

      /* Free texture memory */
      tdfxTMClose( tmesa );

      _swsetup_DestroyContext( ctx );
      _tnl_DestroyContext( ctx );
      _ac_DestroyContext( ctx );
      _swrast_DestroyContext( ctx );

      tdfxFreeVB( ctx );

      /* Free Mesa context */
      ctx->DriverCtx = NULL;
      _mesa_destroy_context( ctx );

      /* Free the tdfx context */
      XFree( tmesa );
   }
}


GLboolean
tdfxUnbindContext( __DRIcontextPrivate *driContextPriv )
{
   GET_CURRENT_CONTEXT(ctx);
   tdfxContextPtr tmesa = TDFX_CONTEXT(ctx);

   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, driContextPriv );
   }

   if ( driContextPriv && (tdfxContextPtr) driContextPriv == tmesa ) {
      printf("Unbind GetState\n");

      LOCK_HARDWARE( tmesa );
      grGlideGetState( tmesa->glide.state );
      UNLOCK_HARDWARE( tmesa );
   }
   return GL_TRUE;
}


GLboolean
tdfxMakeCurrent( __DRIcontextPrivate *driContextPriv,
                 __DRIdrawablePrivate *driDrawPriv,
                 __DRIdrawablePrivate *driReadPriv )
{
   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, driContextPriv );
   }

   if ( driContextPriv ) {
      tdfxContextPtr newFx = (tdfxContextPtr) driContextPriv->driverPrivate;
      GLcontext *newCtx = newFx->glCtx;
      GET_CURRENT_CONTEXT(curCtx);

      if ( newFx->dri.drawable != driDrawPriv ) {
	 newFx->dri.drawable = driDrawPriv;
	 newFx->dirty = ~0;
      }
      else if ( curCtx == newCtx ) {
         /* same drawable, same context -> no-op */
         return GL_TRUE;
      }

      if ( !newFx->glide.initialized ) {
	 if ( !tdfxInitContext( driDrawPriv, newFx ) )
	    return GL_FALSE;

	 LOCK_HARDWARE( newFx );

	 /* FIXME: Force loading of window information */
	 newFx->width = 0;
         tdfxUpdateClipping( newCtx );
         tdfxUploadClipping( newFx );

	 UNLOCK_HARDWARE( newFx );
      } else {
	 LOCK_HARDWARE( newFx );

	 grSstSelect( newFx->glide.board );
	 grGlideSetState( newFx->glide.state );

         tdfxUpdateClipping( newCtx );
         tdfxUploadClipping( newFx );

	 UNLOCK_HARDWARE( newFx );
      }

      _mesa_make_current2( newCtx,
                           (GLframebuffer *)driDrawPriv->driverPrivate,
                           (GLframebuffer *)driReadPriv->driverPrivate );

      if ( !newCtx->Viewport.Width ) {
	 _mesa_set_viewport( newCtx, 0, 0, driDrawPriv->w, driDrawPriv->h );
      }
   } else {
      _mesa_make_current( 0, 0 );
   }

   return GL_TRUE;
}
