/*
 * GLX Hardware Device Driver for Intel i810
 * Copyright (C) 1999 Keith Whitwell
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * KEITH WHITWELL, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM, 
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR 
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE 
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 */

/* $Id$ */


#include "xsmesaP.h"
#include "mesaglx/types.h"
#include "vbrender.h"
#include "glx_log.h"

#include "vga.h"
#include "vgaPCI.h"

#include <stdio.h>

#include "mm.h"
#include "i810lib.h"
#include "i810glx.h"
#include "i810clear.h"
#include "i810dd.h"
#include "i810direct.h"
#include "i810depth.h"
#include "i810log.h"
#include "i810state.h"
#include "i810span.h"
#include "i810tex.h"
#include "i810tris.h"
#include "i810vb.h"
#include "extensions.h"
#include "vb.h"
#include "dd.h"


extern int I810ydstorg;
extern int I810maccess;
extern void xsmesa_setup_DD_pointers( GLcontext *ctx );
extern int xf86VTSema;


/***************************************
 * Mesa's Driver Functions
 ***************************************/


const GLubyte *i810DDGetString( GLcontext *ctx, GLenum name )
{
   switch (name) {
   case GL_VENDOR:
      return "Keith Whitwell, Precision Insight Inc.";
   case GL_RENDERER:
      return "GLX-I810";
   default:
      return 0;
   }
}


void i810DDExtensionsInit( GLcontext *ctx )
{
   /* CVA only available for direct contexts.
    */
   if (__glx_is_server) 
      gl_extensions_disable( ctx, "GL_EXT_compiled_vertex_array" );

   /* No support for multitexture
    */
   if (getenv("I810_NO_MULTITEX")) {
      gl_extensions_disable( ctx, "GL_EXT_multitexture" );
      gl_extensions_disable( ctx, "GL_SGIS_multitexture" );
      gl_extensions_disable( ctx, "GL_ARB_multitexture" );
   }
    
   /* we don't support point parameters in hardware yet */
   gl_extensions_disable( ctx, "GL_EXT_point_parameters" );

   gl_extensions_disable( ctx, "ARB_imaging" );
   gl_extensions_disable( ctx, "GL_EXT_blend_minmax" );
   gl_extensions_disable( ctx, "GL_EXT_blend_logic_op" );
   gl_extensions_disable( ctx, "GL_EXT_blend_subtract" );
   gl_extensions_disable( ctx, "GL_INGR_blend_func_separate" );
}


static GLint i810GetParameteri(const GLcontext *ctx, GLint param)
{
   switch (param) {
   case DD_HAVE_HARDWARE_FOG:  
      return 1;
   default:
      fprintf(stderr, "i810GetParameteri(): unknown parameter!\n");
      return 0; /* Should I really return 0? */
   }
}


GLboolean i810IsTextureResident( GLcontext *ctx, struct gl_texture_object *t )
{
   i810TextureObjectPtr mt = (i810TextureObjectPtr)t->DriverData;
   return mt && mt->MemBlock;
}


static int i810CanUseHardware(const GLcontext *ctx)
{
   XSMesaContext xsmesa = (XSMesaContext) ctx->DriverCtx;
   XSMesaBuffer xsmbuf = xsmesa->xsm_buffer;
   CHECK_CONTEXT( return 0; );

   if ( !i810DB || !xsmbuf->buffer == XIMAGE) {
      return 0;
   }
  
   return 1;
}


/*
 * if we can't hardware accelerate the context now, but could
 * before (the window was sized up to the point a buffer alloc failed)
 * then just have software mesa do everything.
 */
void i810_setup_DD_pointers_no_accel( GLcontext *ctx ) {
    /* disable hardware accel. */
    i810Msg(5,"no hw accel.\n");

    ctx->Driver.RenderStart  = NULL; 
    ctx->Driver.RenderFinish = NULL; 
    ctx->Driver.NearFar = NULL;
    ctx->Driver.GetParameteri = NULL;
    ctx->Driver.RasterSetup = NULL;    
    ctx->Driver.TexEnv = NULL;
    ctx->Driver.TexImage = NULL;
    ctx->Driver.BindTexture = NULL;
    ctx->Driver.DeleteTexture = NULL;
    ctx->Driver.TexParameter = NULL;
    
    xsmesa_setup_DD_pointers(ctx);
    ctx->Driver.UpdateState = i810_setup_DD_pointers;
}



void i810_setup_DD_pointers( GLcontext *ctx ) {

   if ( !i810CanUseHardware(ctx) ) {
      i810_setup_DD_pointers_no_accel( ctx );
      return;
   }

   xsmesa_setup_DD_pointers(ctx);

   i810DDInitStatePointers(ctx);
   
   ctx->Driver.GetString = i810DDGetString;
   ctx->Driver.UpdateState = i810DDUpdateState;
   ctx->Driver.RegisterVB = i810DDRegisterVB;
   ctx->Driver.UnregisterVB = i810DDUnregisterVB;
   ctx->Driver.Clear = i810Clear;
   ctx->Driver.GetParameteri = i810GetParameteri;
   ctx->Driver.TexEnv = i810TexEnv;
   ctx->Driver.TexImage = i810TexImage;
   ctx->Driver.TexSubImage = i810TexSubImage;
   ctx->Driver.BindTexture = i810BindTexture;
   ctx->Driver.DeleteTexture = i810DeleteTexture;
   ctx->Driver.TexParameter = i810TexParameter;
   ctx->Driver.UpdateTexturePalette = i810UpdateTexturePalette;
   ctx->Driver.IsTextureResident = i810IsTextureResident;

   ctx->Driver.TriangleCaps = (DD_TRI_CULL|
			       DD_TRI_LIGHT_TWOSIDE|
			       DD_TRI_OFFSET);

   i810DDInitSpans( ctx );

   if (i810DB->ZBuffer) {
      ctx->Driver.ReadDepthSpanFloat = i810_read_depth_span_float;
      ctx->Driver.ReadDepthSpanInt = i810_read_depth_span_int;
      if (ctx->Depth.Test) {
	 switch (ctx->Depth.Func) {
	 case GL_LESS:
	    ctx->Driver.DepthTestSpan = i810_depth_test_span_less;
	    ctx->Driver.DepthTestPixels = i810_depth_test_pixels_less;
	    break;
	 case GL_GREATER:
	    ctx->Driver.DepthTestSpan = i810_depth_test_span_greater;
	    ctx->Driver.DepthTestPixels = i810_depth_test_pixels_greater;
	    break;
	 default:
	    ctx->Driver.DepthTestSpan = i810_depth_test_span_generic;
	    ctx->Driver.DepthTestPixels = i810_depth_test_pixels_generic;
	    break;
	 }
      }
   }

   /* Also do the normal GL state-change checks.
    */
   i810DDUpdateState( ctx );
}
