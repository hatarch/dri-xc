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
 */

#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

#include "tdfx_context.h"
#include "tdfx_glide.h"


/* STENCIL extension
 */
GrProc __grStencilFunc = NULL;
GrProc __grStencilMask = NULL;
GrProc __grStencilOp = NULL;
GrProc __grBufferClearExt = NULL;
GrProc __grColorMaskExt = NULL;

/* COMBINE extension
 */
GrProc __grColorCombineExt = NULL;
GrProc __grTexColorCombineExt = NULL;
GrProc __grAlphaCombineExt = NULL;
GrProc __grTexAlphaCombineExt = NULL;
GrProc __grAlphaBlendFunctionExt = NULL;
GrProc __grConstantColorValueExt = NULL;

/* Texus 2
 */
GrProc __txImgQuantize = NULL;
GrProc __txImgDequantizeFXT1 = NULL;
GrProc __txErrorSetCallback = NULL;


/* Initialize the Glide extensions not exported in the Glide headers.
 * This is just plain evil stuff...
 */
void tdfxGlideExtensionsInit( void )
{
   void *handle;

   /* Get Glide3 extension function pointers */
   handle = dlopen( NULL, RTLD_NOW | RTLD_GLOBAL );

   if ( handle ) {
      /* PIXEXT extension */
      __grStencilFunc = dlsym( handle, "grStencilFunc" );
      __grStencilMask = dlsym( handle, "grStencilMask" );
      __grStencilOp = dlsym( handle, "grStencilOp" );
      __grBufferClearExt = dlsym( handle, "grBufferClearExt" );
      __grColorMaskExt = dlsym( handle, "grColorMaskExt" );

      /* COMBINE extension */
      __grColorCombineExt = dlsym( handle, "grColorCombineExt" );
      __grTexColorCombineExt = dlsym( handle, "grTexColorCombineExt" );
      __grAlphaCombineExt = dlsym( handle, "grAlphaCombineExt" );
      __grTexAlphaCombineExt = dlsym( handle, "grTexAlphaCombineExt" );
      __grAlphaBlendFunctionExt = dlsym( handle, "grAlphaBlendFunctionExt" );
      __grConstantColorValueExt = dlsym( handle, "grConstantColorValueExt" );

      /* Texus 2 */
      __txImgQuantize = dlsym( handle, "txImgQuantize" );
      __txImgDequantizeFXT1 = dlsym( handle, "_txImgDequantizeFXT1" );
      __txErrorSetCallback = dlsym( handle, "txErrorSetCallback" );
   } else {
      /* PIXEXT extension */
      __grStencilFunc = NULL;
      __grStencilMask = NULL;
      __grStencilOp = NULL;
      __grBufferClearExt = NULL;
      __grColorMaskExt = NULL;

      /* COMBINE extension */
      __grColorCombineExt = NULL;
      __grTexColorCombineExt = NULL;
      __grAlphaCombineExt = NULL;
      __grTexAlphaCombineExt = NULL;
      __grAlphaBlendFunctionExt = NULL;
      __grConstantColorValueExt = NULL;

      /* Texus 2 */
      __txImgQuantize = NULL;
      __txImgDequantizeFXT1 = NULL;
      __txErrorSetCallback = NULL;
   }

   dlclose( handle );
}


/* =============================================================
 * Glide 3 helper functions:
 */

FxI32 tdfxGlideGetInteger( FxU32 pname )
{
   switch ( pname ) {
   case GR_FOG_TABLE_ENTRIES:
   case GR_GLIDE_STATE_SIZE:
   case GR_LFB_PIXEL_PIPE:
   case GR_PENDING_BUFFERSWAPS:
   case GR_TEXTURE_ALIGN:
   case GR_STATS_PIXELS_DEPTHFUNC_FAIL:
   case GR_STATS_PIXELS_IN:
   case GR_STATS_PIXELS_OUT: {
      FxI32 result;
      FxU32 grname = pname;
      grGet( grname, 4, &result );
      return result;
   }
   case TDFX_ZDEPTH_MAX: {
      FxI32 zvals[2];
      grGet( GR_ZDEPTH_MIN_MAX, 8, zvals );
      return zvals[0];
   }
   default:
      if ( TDFX_DEBUG & DEBUG_VERBOSE_MSG ) {
	 fprintf( stderr, "Wrong parameter in grGetInteger!\n" );
      }
   }
   return 0;
}

void tdfxGlideColorMask( GLcontext *ctx,
			 GLboolean r, GLboolean g,
			 GLboolean b, GLboolean a )
{
   if ( ctx->Visual.redBits == 8 ) {
      /* 32bpp mode */
      ASSERT( __grColorMaskExt );
      __grColorMaskExt( r, g, b, a );
   } else {
      /* 16 bpp mode - never have an alpha buffer */
      grColorMask( r || g || b, GL_FALSE );
   }
}

void tdfxGlideColorMaskv( GLcontext *ctx, const GLboolean rgba[4] )
{
   if ( ctx->Visual.redBits == 8 ) {
      /* 32bpp mode */
      ASSERT( __grColorMaskExt );
      __grColorMaskExt( rgba[RCOMP], rgba[GCOMP], rgba[BCOMP], rgba[ACOMP] );
   } else {
      /* 16 bpp mode - never have an alpha buffer */
      grColorMask( rgba[RCOMP] || rgba[GCOMP] || rgba[BCOMP], GL_FALSE );
   }
}
