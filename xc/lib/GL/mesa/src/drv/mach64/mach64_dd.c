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
#include "mach64_dd.h"
#include "mach64_ioctl.h"
#include "mach64_pipeline.h"
#include "mach64_state.h"
#include "mach64_vb.h"

#include "extensions.h"

#if defined(USE_X86_ASM) || defined(USE_3DNOW_ASM) || defined(USE_KATMAI_ASM)
#include "X86/common_x86_asm.h"
#endif

#define MACH64_DATE	"20001218"

/* Return the current color buffer size.
 */
static void mach64DDGetBufferSize( GLcontext *ctx,
				   GLuint *width, GLuint *height )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   LOCK_HARDWARE( mmesa );
   *width  = mmesa->driDrawable->w;
   *height = mmesa->driDrawable->h;
   UNLOCK_HARDWARE( mmesa );
}

/* Return various strings for glGetString().
 */
static const GLubyte *mach64DDGetString( GLcontext *ctx, GLenum name )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   static GLubyte buffer[128];

   switch ( name ) {
   case GL_VENDOR:
      return (GLubyte*)"Gareth Hughes";

   case GL_RENDERER:
      sprintf( (char*)buffer, "Mesa DRI Mach64 " MACH64_DATE " [Rage Pro]" );

      /* Append any CPU-specific information.
       */
#ifdef USE_X86_ASM
      if ( gl_x86_cpu_features ) {
	 strncat( buffer, " x86", 4 );
      }
#endif
#ifdef USE_3DNOW_ASM
      if ( cpu_has_3dnow ) {
	 strncat( buffer, "/3DNow!", 7 );
      }
#endif
#ifdef USE_KATMAI_ASM
      if ( cpu_has_xmm ) {
	 strncat( buffer, "/SSE", 4 );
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
static void mach64DDFlush( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   FLUSH_BATCH( mmesa );
   mach64WaitForIdle( mmesa );
}

/* Make sure all commands have been sent to the hardware and have
 * completed processing.
 */
static void mach64DDFinish( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);

   mach64DDFlush( ctx );
   mach64WaitForIdle( mmesa );
}

/* Return various parameters requested by Mesa (this is deprecated).
 */
static GLint mach64DDGetParameteri( const GLcontext *ctx, GLint param )
{
   switch ( param ) {
   case DD_HAVE_HARDWARE_FOG:
      return 1;
   default:
      return 0;
   }
}

/* Initialize the extensions supported by this driver.
 */
void mach64DDInitExtensions( GLcontext *ctx )
{
   gl_extensions_disable( ctx, "GL_ARB_imaging" );
   gl_extensions_disable( ctx, "GL_ARB_texture_compression" );
   gl_extensions_disable( ctx, "GL_ARB_texture_cube_map" );

   if ( getenv( "LIBGL_NO_MULTITEXTURE" ) )
      gl_extensions_disable( ctx, "GL_ARB_multitexture" );

   gl_extensions_disable( ctx, "GL_EXT_blend_color" );
   gl_extensions_disable( ctx, "GL_EXT_blend_logic_op" );
   gl_extensions_disable( ctx, "GL_EXT_blend_minmax" );
   gl_extensions_disable( ctx, "GL_EXT_blend_subtract" );
   gl_extensions_disable( ctx, "GL_EXT_convolution" );
   gl_extensions_disable( ctx, "GL_EXT_paletted_texture" );
   gl_extensions_disable( ctx, "GL_EXT_point_parameters" );
   gl_extensions_disable( ctx, "GL_EXT_shared_texture_palette" );
   gl_extensions_disable( ctx, "GL_EXT_texture_env_add" );
   gl_extensions_disable( ctx, "GL_EXT_texture_env_combine" );
   gl_extensions_disable( ctx, "GL_EXT_texture_lod_bias" );

   gl_extensions_disable( ctx, "GL_HP_occlusion_test" );

   gl_extensions_disable( ctx, "GL_INGR_blend_func_separate" );

   gl_extensions_disable( ctx, "GL_SGI_color_matrix" );
   gl_extensions_disable( ctx, "GL_SGI_color_table" );
#if 0
   gl_extensions_disable( ctx, "GL_SGIS_pixel_texture" );
   gl_extensions_disable( ctx, "GL_SGIS_texture_edge_clamp" );
#endif
   gl_extensions_disable( ctx, "GL_SGIX_pixel_texture" );
}

/* Initialize the driver's misc functions.
 */
void mach64DDInitDriverFuncs( GLcontext *ctx )
{
   ctx->Driver.GetBufferSize		= mach64DDGetBufferSize;
   ctx->Driver.GetString		= mach64DDGetString;
   ctx->Driver.Finish			= mach64DDFinish;
   ctx->Driver.Flush			= mach64DDFlush;

   ctx->Driver.Error			= NULL;
   ctx->Driver.GetParameteri		= mach64DDGetParameteri;

   ctx->Driver.DrawPixels		= NULL;
   ctx->Driver.Bitmap			= NULL;

   ctx->Driver.RegisterVB		= mach64DDRegisterVB;
   ctx->Driver.UnregisterVB		= mach64DDUnregisterVB;
   ctx->Driver.BuildPrecalcPipeline	= mach64DDBuildPrecalcPipeline;
}
