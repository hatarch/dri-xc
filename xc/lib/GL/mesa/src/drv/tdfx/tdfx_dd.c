/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "tdfx_context.h"
#include "tdfx_dd.h"
#include "tdfx_vb.h"
#include "tdfx_pipeline.h"
#include "tdfx_pixels.h"

#include "enums.h"
#include "extensions.h"
#include "pb.h"


#define TDFX_DATE	"20001030"


/* These are used in calls to FX_grColorMaskv() */
const GLboolean false4[4] = { GL_FALSE, GL_FALSE, GL_FALSE, GL_FALSE };
const GLboolean true4[4] = { GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE };



/* KW: Put the word Mesa in the render string because quakeworld
 * checks for this rather than doing a glGet(GL_MAX_TEXTURE_SIZE).
 * Why?
 */
static const GLubyte *tdfxDDGetString( GLcontext *ctx, GLenum name )
{
   tdfxContextPtr fxMesa = (tdfxContextPtr) ctx->DriverCtx;

   switch ( name ) {
   case GL_RENDERER:
   {
      static char buffer[100];
      char hardware[100];

      strcpy( hardware, FX_grGetString( fxMesa, GR_HARDWARE ) );

      if ( strcmp( hardware, "Voodoo3 (tm)" ) == 0 ) {
	 strcpy( hardware, "Voodoo3" );
      } else if ( strcmp( hardware, "Voodoo Banshee (tm)" ) == 0 ) {
	 strcpy( hardware, "VoodooBanshee" );
      } else if ( strcmp( hardware, "Voodoo4 (tm)" ) == 0 ) {
	 strcpy( hardware, "Voodoo4" );
      } else {
	 /* unexpected result: replace spaces with hyphens */
	 int i;
	 for ( i = 0 ; hardware[i] ; i++ ) {
	    if ( hardware[i] == ' ' || hardware[i] == '\t' )
	       hardware[i] = '-';
	 }
      }
      /* now make the GL_RENDERER string */
      sprintf( buffer, "Mesa DRI %s " TDFX_DATE, hardware );
      return buffer;
   }
   case GL_VENDOR:
      return "VA Linux Systems, Inc.";
   default:
      return NULL;
   }
}


/* Return buffer size information.
 */
static void tdfxDDGetBufferSize( GLcontext *ctx,
				 GLuint *width, GLuint *height )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   *width = fxMesa->width;
   *height = fxMesa->height;
}


static GLint tdfxDDGetParameteri( const GLcontext *ctx, GLint param )
{
   switch ( param ) {
   case DD_HAVE_HARDWARE_FOG:
      return 1;
   default:
      return 0;
   }
}

/*
 * Return the current value of the occlusion test flag and
 * reset the flag (hardware counters) to false.
 */
static GLboolean get_occlusion_result( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLboolean result;

   LOCK_HARDWARE( fxMesa );

   if (ctx->Depth.OcclusionTest) {
      if (ctx->OcclusionResult) {
	 result = GL_TRUE;  /* result of software rendering */
      }
      else {
	 FxI32 zfail, in;
	 zfail = FX_grGetInteger_NoLock(GR_STATS_PIXELS_DEPTHFUNC_FAIL);
	 in = FX_grGetInteger_NoLock(GR_STATS_PIXELS_IN);
	 if (in == zfail)
	    result = GL_FALSE; /* geom was completely occluded */
	 else
	    result = GL_TRUE;  /* all or part of geom was visible */
      }
   }
   else {
      result = ctx->OcclusionResultSaved;
   }

   /* reset results now */
   grReset(GR_STATS_PIXELS);
   ctx->OcclusionResult = GL_FALSE;
   ctx->OcclusionResultSaved = GL_FALSE;

   UNLOCK_HARDWARE( fxMesa );

   return result;
}


/*
 * We're only implementing this function to handle the
 * GL_OCCLUSTION_TEST_RESULT_HP case.  It's special because it
 * has a side-effect: resetting the occlustion result flag.
 */
static GLboolean tdfxDDGetBooleanv( GLcontext *ctx, GLenum pname,
				    GLboolean *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}

static GLboolean tdfxDDGetDoublev( GLcontext *ctx, GLenum pname,
				   GLdouble *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = (GLdouble) get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}

static GLboolean tdfxDDGetFloatv( GLcontext *ctx, GLenum pname,
				  GLfloat *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = (GLfloat) get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}

static GLboolean tdfxDDGetIntegerv( GLcontext *ctx, GLenum pname,
				    GLint *result )
{
   if ( pname == GL_OCCLUSION_TEST_RESULT_HP ) {
      *result = (GLint) get_occlusion_result( ctx );
      return GL_TRUE;
   }
   return GL_FALSE;
}



#if 0
/* Example extension function */
static void
fxFooBarEXT(GLint i)
{
   printf("You called glFooBarEXT(%d)\n", i);
}
#endif


/*
 * Enable/Disable the extensions for this context.
 */
void tdfxDDInitExtensions( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);

   gl_extensions_disable( ctx, "GL_EXT_blend_logic_op" );
   gl_extensions_disable( ctx, "GL_EXT_blend_minmax" );
   gl_extensions_disable( ctx, "GL_EXT_blend_subtract" );
   gl_extensions_disable( ctx, "GL_EXT_blend_color" );
   gl_extensions_disable( ctx, "GL_EXT_blend_func_separate" );
   gl_extensions_disable( ctx, "GL_INGR_blend_func_separate" );
   gl_extensions_enable( ctx, "GL_HP_occlusion_test" );

   /* Can't do this in hardware:
    */
   gl_extensions_disable( ctx, "GL_EXT_point_parameters" );

   if ( !fxMesa->haveTwoTMUs ) {
      gl_extensions_disable( ctx, "GL_EXT_texture_env_add" );
      gl_extensions_disable( ctx, "GL_ARB_multitexture" );
   }

   if ( TDFX_IS_VOODOO5( fxMesa ) ) {
      gl_extensions_enable( ctx, "GL_ARB_texture_compression" );
      gl_extensions_enable( ctx, "GL_EXT_texture_env_combine" );
      gl_extensions_enable( ctx, "GL_3DFX_texture_compression_FXT1" );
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

#define VISUAL_EQUALS_RGBA(vis, r, g, b, a)        \
   ((vis->RedBits == r) &&                         \
    (vis->GreenBits == g) &&                       \
    (vis->BlueBits == b) &&                        \
    (vis->AlphaBits == a))

void tdfxDDInitDriverFuncs( GLcontext *ctx )
{
   if ( MESA_VERBOSE & VERBOSE_DRIVER ) {
      fprintf( stderr, "tdfx: %s()\n", __FUNCTION__ );
   }

   ctx->Driver.GetString		= tdfxDDGetString;
   ctx->Driver.GetBufferSize		= tdfxDDGetBufferSize;
   ctx->Driver.Error			= NULL;
   ctx->Driver.GetParameteri		= tdfxDDGetParameteri;

   if ( VISUAL_EQUALS_RGBA(ctx->Visual, 8, 8, 8, 8) )
   {
      ctx->Driver.DrawPixels		= tdfx_drawpixels_R8G8B8A8;
      ctx->Driver.ReadPixels		= tdfx_readpixels_R8G8B8A8;
      ctx->Driver.CopyPixels		= NULL;
      ctx->Driver.Bitmap		= NULL;
   }
   else if ( VISUAL_EQUALS_RGBA(ctx->Visual, 5, 6, 5, 0) )
   {
      ctx->Driver.DrawPixels		= NULL;
      ctx->Driver.ReadPixels		= tdfx_readpixels_R5G6B5;
      ctx->Driver.CopyPixels		= NULL;
      ctx->Driver.Bitmap		= NULL;
   }
   else
   {
      ctx->Driver.DrawPixels		= NULL;
      ctx->Driver.ReadPixels		= NULL;
      ctx->Driver.CopyPixels		= NULL;
      ctx->Driver.Bitmap		= NULL;
   }

   ctx->Driver.RegisterVB		= tdfxDDRegisterVB;
   ctx->Driver.UnregisterVB		= tdfxDDUnregisterVB;
   ctx->Driver.ResetVB			= NULL;
   ctx->Driver.ResetCvaVB		= NULL;

   if ( !getenv( "TDFX_NO_FAST" ) ) {
      ctx->Driver.BuildPrecalcPipeline	= tdfxDDBuildPrecalcPipeline;
   } else {
      ctx->Driver.BuildPrecalcPipeline	= NULL;
   }
   ctx->Driver.BuildEltPipeline		= NULL;

   ctx->Driver.OptimizeImmediatePipeline = NULL;
   ctx->Driver.OptimizePrecalcPipeline	= NULL;

   ctx->Driver.GetBooleanv		= tdfxDDGetBooleanv;
   ctx->Driver.GetDoublev		= tdfxDDGetDoublev;
   ctx->Driver.GetFloatv		= tdfxDDGetFloatv;
   ctx->Driver.GetIntegerv		= tdfxDDGetIntegerv;
   ctx->Driver.GetPointerv		= NULL;
}
