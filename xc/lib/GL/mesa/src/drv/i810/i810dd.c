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


#include "types.h"
#include "vbrender.h"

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
   /* paletted_textures currently doesn't work.
    */
   gl_extensions_disable( ctx, "GL_EXT_shared_texture_palette" );
   gl_extensions_disable( ctx, "GL_EXT_paletted_texture" );

   /* we don't support point parameters in hardware yet */
   gl_extensions_disable( ctx, "GL_EXT_point_parameters" );

   /* The imaging subset of 1.2 isn't supported by any mesa driver.
    */
   gl_extensions_disable( ctx, "ARB_imaging" );
   gl_extensions_disable( ctx, "GL_EXT_blend_minmax" );
   gl_extensions_disable( ctx, "GL_EXT_blend_logic_op" );
   gl_extensions_disable( ctx, "GL_EXT_blend_subtract" );
   gl_extensions_disable( ctx, "GL_INGR_blend_func_separate" );


   /* We do support tex_env_add, however
    */
   gl_extensions_enable( ctx, "GL_EXT_texture_env_add" );
}


static GLint i810GetParameteri(const GLcontext *ctx, GLint param)
{
   switch (param) {
   case DD_HAVE_HARDWARE_FOG:  
      return 1;
   default:
      return 0; 
   }
}


GLboolean i810IsTextureResident( GLcontext *ctx, struct gl_texture_object *t )
{
   i810TextureObjectPtr mt = (i810TextureObjectPtr)t->DriverData;
   return mt && mt->MemBlock;
}




void i810_setup_DD_pointers( GLcontext *ctx )
{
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

   /* Also do the normal GL state-change checks.
    */
   i810DDUpdateState( ctx );
}
