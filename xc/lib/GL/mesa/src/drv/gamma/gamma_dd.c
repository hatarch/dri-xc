/*
 * Copyright 2001 by Alan Hourihane.
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of Alan Hourihane not be used in
 * advertising or publicity pertaining to distribution of the software without
 * specific, written prior permission.  Alan Hourihane makes no representations
 * about the suitability of this software for any purpose.  It is provided
 * "as is" without express or implied warranty.
 *
 * ALAN HOURIHANE DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
 * INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO
 * EVENT SHALL ALAN HOURIHANE BE LIABLE FOR ANY SPECIAL, INDIRECT OR
 * CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE,
 * DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER
 * TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
 * PERFORMANCE OF THIS SOFTWARE.
 *
 * Authors:  Alan Hourihane, <alanh@fairlite.demon.co.uk>
 *
 */

#include "gamma_context.h"
#include "gamma_vb.h"
#if defined(USE_X86_ASM) || defined(USE_3DNOW_ASM) || defined(USE_KATMAI_ASM)
#include "X86/common_x86_asm.h"
#endif

#define GAMMA_DATE	"20010207"


/* Return the width and height of the current color buffer.
 */
static void gammaDDGetBufferSize( GLcontext *ctx,
				 GLuint *width, GLuint *height )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);

   *width  = gmesa->driDrawable->w;
   *height = gmesa->driDrawable->h;
}


/* Return various strings for glGetString().
 */
static const GLubyte *gammaDDGetString( GLcontext *ctx, GLenum name )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
   static GLubyte buffer[128];

   switch ( name ) {
   case GL_VENDOR:
      return (GLubyte *)"VA Linux Systems, Inc.";

   case GL_RENDERER:
      sprintf((void *)buffer, "Mesa DRI Gamma " GAMMA_DATE );

      /* Append any CPU-specific information.
       */
#ifdef USE_X86_ASM
      if ( gl_x86_cpu_features ) {
	 strncat( (pointer)buffer, " x86", 4 );
      }
#endif
#ifdef USE_3DNOW_ASM
      if ( cpu_has_3dnow ) {
	 strncat( (pointer)buffer, "/3DNow!", 7 );
      }
#endif
#ifdef USE_KATMAI_ASM
      if ( cpu_has_xmm ) {
	 strncat( (pointer)buffer, "/SSE", 4 );
      }
#endif
      return buffer;

   default:
      return NULL;
   }
}

/* Send all commands to the hardware.  If vertex buffers or indirect
 * buffers are in use, then we need to make sure they are sent to the
 * hardware.  All commands that are normally sent to the ring are
 * already considered `flushed'.
 */
static void gammaDDFlush( GLcontext *ctx )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);

   FLUSH_BATCH( gmesa );

#if ENABLE_PERF_BOXES
   if ( gmesa->boxes ) {
      LOCK_HARDWARE( gmesa );
      gammaPerformanceBoxesLocked( gmesa );
      UNLOCK_HARDWARE( gmesa );
   }

   /* Log the performance counters if necessary */
   gammaPerformanceCounters( gmesa );
#endif
}

/* Make sure all commands have been sent to the hardware and have
 * completed processing.
 */
static void gammaDDFinish( GLcontext *ctx )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);

#if ENABLE_PERF_BOXES
   /* Bump the performance counter */
   gmesa->c_drawWaits++;
#endif

   gammaDDFlush( ctx );
}

/* Return various parameters requested by Mesa (this is deprecated).
 */
static GLint gammaDDGetParameteri( const GLcontext *ctx, GLint param )
{
   switch ( param ) {
   case DD_HAVE_HARDWARE_FOG:
      return 0;
   default:
      return 0;
   }
}

/* Initialize the extensions supported by this driver.
 */
void gammaDDInitExtensions( GLcontext *ctx )
{
   gl_extensions_disable( ctx, "GL_ARB_imaging" );
   gl_extensions_disable( ctx, "GL_ARB_texture_compression" );
   gl_extensions_disable( ctx, "GL_ARB_texture_cube_map" );
   gl_extensions_disable( ctx, "GL_ARB_multitexture" );

   gl_extensions_disable( ctx, "GL_EXT_blend_color" );
   gl_extensions_disable( ctx, "GL_EXT_blend_logic_op" );
   gl_extensions_disable( ctx, "GL_EXT_blend_minmax" );
   gl_extensions_disable( ctx, "GL_EXT_blend_subtract" );
   gl_extensions_disable( ctx, "GL_EXT_convolution" );
   gl_extensions_disable( ctx, "GL_EXT_paletted_texture" );
   gl_extensions_disable( ctx, "GL_EXT_point_parameters" );
   gl_extensions_disable( ctx, "GL_EXT_shared_texture_palette" );
   gl_extensions_disable( ctx, "GL_EXT_texture_env_combine" );

   gl_extensions_disable( ctx, "GL_HP_occlusion_test" );

   gl_extensions_disable( ctx, "GL_INGR_blend_func_separate" );

   gl_extensions_disable( ctx, "GL_SGI_color_matrix" );
   gl_extensions_disable( ctx, "GL_SGI_color_table" );
   gl_extensions_disable( ctx, "GL_SGIX_pixel_texture" );

/* MORE TO DISABLE */
}

/* Initialize the driver's misc functions.
 */
void gammaDDInitDriverFuncs( GLcontext *ctx )
{
   ctx->Driver.GetBufferSize		= gammaDDGetBufferSize;
   ctx->Driver.GetString		= gammaDDGetString;
   ctx->Driver.Finish			= gammaDDFinish;
   ctx->Driver.Flush			= gammaDDFlush;

   ctx->Driver.Error			= NULL;
   ctx->Driver.GetParameteri		= gammaDDGetParameteri;

   ctx->Driver.DrawPixels		= NULL;
   ctx->Driver.Bitmap			= NULL;

   ctx->Driver.RegisterVB		= gammaDDRegisterVB;
   ctx->Driver.UnregisterVB		= gammaDDUnregisterVB;
   ctx->Driver.BuildPrecalcPipeline	= NULL;
}
