/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */


#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>

#include "tdfx_context.h"
#include "tdfx_g3ext.h"


/* STENCIL extension
 */
GrProc grStencilFuncProc = NULL;
GrProc grStencilMaskProc = NULL;
GrProc grStencilOpProc = NULL;
GrProc grBufferClearExtProc = NULL;
GrProc grColorMaskExtProc = NULL;

/* COMBINE extension
 */
GrProc grColorCombineExtProc = NULL;
GrProc grTexColorCombineExtProc = NULL;
GrProc grAlphaCombineExtProc = NULL;
GrProc grTexAlphaCombineExtProc = NULL;
GrProc grAlphaBlendFunctionExtProc = NULL;
GrProc grConstantColorValueExtProc = NULL;

/* Texus 2
 */
GrProc txImgQuantizeProc = NULL;
GrProc txImgDequantizeFXT1Proc = NULL;
GrProc txErrorSetCallbackProc = NULL;


/* Initialize the Glide extensions not exported in the Glide headers.
 * This is just plain evil stuff...
 */
void tdfxDDGlideExtensionsInit( void )
{
   void *handle;

   /* Get Glide3 extension function pointers */
   handle = dlopen( NULL, RTLD_NOW | RTLD_GLOBAL );

   if ( handle ) {
      /* PIXEXT extension */
      grStencilFuncProc		= dlsym( handle, "grStencilFunc" );
      grStencilMaskProc		= dlsym( handle, "grStencilMask" );
      grStencilOpProc		= dlsym( handle, "grStencilOp" );
      grBufferClearExtProc	= dlsym( handle, "grBufferClearExt" );
      grColorMaskExtProc	= dlsym( handle, "grColorMaskExt" );

      /* COMBINE extension */
      grColorCombineExtProc  	= dlsym( handle, "grColorCombineExt" );
      grTexColorCombineExtProc	= dlsym( handle, "grTexColorCombineExt" );
      grAlphaCombineExtProc	= dlsym( handle, "grAlphaCombineExt" );
      grTexAlphaCombineExtProc	= dlsym( handle, "grTexAlphaCombineExt" );
      grAlphaBlendFunctionExtProc = dlsym( handle, "grAlphaBlendFunctionExt" );
      grConstantColorValueExtProc = dlsym( handle, "grConstantColorValueExt" );

      /* Texus 2 */
      txImgQuantizeProc		= dlsym( handle, "txImgQuantize" );
      txImgDequantizeFXT1Proc	= dlsym( handle, "_txImgDequantizeFXT1" );
      txErrorSetCallbackProc	= dlsym( handle, "txErrorSetCallback" );
   } else {
      /* PIXEXT extension */
      grStencilFuncProc		= NULL;
      grStencilMaskProc		= NULL;
      grStencilOpProc		= NULL;
      grBufferClearExtProc	= NULL;
      grColorMaskExtProc	= NULL;

      /* COMBINE extension */
      grColorCombineExtProc  	= NULL;
      grTexColorCombineExtProc	= NULL;
      grAlphaCombineExtProc	= NULL;
      grTexAlphaCombineExtProc	= NULL;
      grAlphaBlendFunctionExtProc = NULL;
      grConstantColorValueExtProc = NULL;

      /* Texus 2 */
      txImgQuantizeProc		= NULL;
      txImgDequantizeFXT1Proc	= NULL;
      txErrorSetCallbackProc	= NULL;
   }

   dlclose( handle );
}
