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

#include <X11/Xlibint.h>

#include "tdfx_dri.h"
#include "tdfx_context.h"
#include "tdfx_vb.h"
#include "tdfx_tris.h"

#include "dri_glide.h"


static GLboolean
tdfxCreateScreen( __DRIscreenPrivate *sPriv )
{
   tdfxScreenPrivate *fxScreen;
   TDFXDRIPtr fxDRIPriv = (TDFXDRIPtr) sPriv->pDevPriv;

   /* Allocate the private area */
   fxScreen = (tdfxScreenPrivate *) Xmalloc( sizeof(tdfxScreenPrivate) );
   if ( !fxScreen )
      return GL_FALSE;

   fxScreen->driScrnPriv = sPriv;
   sPriv->private = (void *) fxScreen;

   fxScreen->regs.handle = fxDRIPriv->regs;
   fxScreen->regs.size = fxDRIPriv->regsSize;

   fxScreen->deviceID = fxDRIPriv->deviceID;
   fxScreen->width = fxDRIPriv->width;
   fxScreen->height = fxDRIPriv->height;
   fxScreen->mem = fxDRIPriv->mem;
   fxScreen->cpp = fxDRIPriv->cpp;
   fxScreen->stride = fxDRIPriv->stride;

   fxScreen->fifoOffset = fxDRIPriv->fifoOffset;
   fxScreen->fifoSize = fxDRIPriv->fifoSize;

   fxScreen->fbOffset = fxDRIPriv->fbOffset;
   fxScreen->backOffset = fxDRIPriv->backOffset;
   fxScreen->depthOffset = fxDRIPriv->depthOffset;
   fxScreen->textureOffset = fxDRIPriv->textureOffset;
   fxScreen->textureSize = fxDRIPriv->textureSize;

   fxScreen->sarea_priv_offset = fxDRIPriv->sarea_priv_offset;

   if ( drmMap( sPriv->fd, fxScreen->regs.handle,
		fxScreen->regs.size, &fxScreen->regs.map ) ) {
      return GL_FALSE;
   }

   tdfxInitGlideExtensions();

   return GL_TRUE;
}


static void
tdfxDestroyScreen( __DRIscreenPrivate *sPriv )
{
   tdfxScreenPrivate *fxScreen = (tdfxScreenPrivate *) sPriv->private;

   if ( fxScreen ) {
      drmUnmap( fxScreen->regs.map, fxScreen->regs.size );

      Xfree( fxScreen );
      sPriv->private = NULL;
   }
}


static GLboolean
tdfxInitDriver( __DRIscreenPrivate *sPriv )
{
   int major, minor, patch;
   char msg[1024];

   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, "%s( %p )\n", __FUNCTION__, sPriv );
   }

   /* Check the DRI version */
   if ( XF86DRIQueryVersion( sPriv->display, &major, &minor, &patch ) ) {
      if ( major != 4 ||
	   minor < 0 ) {
	 sprintf( msg, "3dfx DRI driver expected DRI version 3.0.x but got version %d.%d.%d", major, minor, patch );
	 __driUtilMessage( msg );
	 return GL_FALSE;
      }
   }

   /* Check that the DDX driver version is compatible */
   if ( sPriv->ddxMajor != 1 ||
	sPriv->ddxMinor < 0 ) {
      sprintf( msg, "3dfx DRI driver expected DDX driver version 1.0.x but got version %d.%d.%d", sPriv->ddxMajor, sPriv->ddxMinor, sPriv->ddxPatch );
      __driUtilMessage( msg );
      return GL_FALSE;
   }

   /* Check that the DRM driver version is compatible */
   if ( sPriv->drmMajor != 1 ||
	sPriv->drmMinor < 0 ) {
      sprintf( msg, "3dfx DRI driver expected DRM driver version 1.0.x but got version %d.%d.%d", sPriv->drmMajor, sPriv->drmMinor, sPriv->drmPatch );
      __driUtilMessage( msg );
      return GL_FALSE;
   }

   if ( !tdfxCreateScreen( sPriv ) ) {
      tdfxDestroyScreen( sPriv );
      return GL_FALSE;
   }

   return GL_TRUE;
}


static GLboolean
tdfxCreateBuffer( Display *dpy,
                  __DRIscreenPrivate *driScrnPriv,
                  __DRIdrawablePrivate *driDrawPriv,
                  const __GLcontextModes *mesaVis,
                  GLboolean isPixmap )
{
   if ( isPixmap ) {
      return GL_FALSE;			/* not implemented */
   }
   else {
      driDrawPriv->driverPrivate = (void *)
         _mesa_create_framebuffer( mesaVis,
                                   GL_FALSE, /* software depth buffer? */
                                   mesaVis->stencilBits > 0,
                                   mesaVis->accumRedBits > 0,
                                   GL_FALSE /* software alpha channel? */ );
      return ( driDrawPriv->driverPrivate != NULL );
   }
}

static void
tdfxDestroyBuffer( __DRIdrawablePrivate *driDrawPriv )
{
   _mesa_destroy_framebuffer( (GLframebuffer *)(driDrawPriv->driverPrivate) );
}


static void
tdfxSwapBuffers( Display *dpy, void *drawablePrivate )
{
   __DRIdrawablePrivate *driDrawPriv = (__DRIdrawablePrivate*) drawablePrivate;
   GET_CURRENT_CONTEXT(ctx);
   tdfxContextPtr tmesa = 0;
   GLframebuffer *mesaBuffer;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_DRI ) {
      fprintf( stderr, __FUNCTION__"( %p )\n", driDrawPriv );
   }

   mesaBuffer = (GLframebuffer *) driDrawPriv->driverPrivate;
   if ( !mesaBuffer->Visual.doubleBufferMode )
      return; /* can't swap a single-buffered window */

   /* If the current context's drawable matches the given drawable
    * we have to do a glFinish (per the GLX spec).
    */
   if ( ctx ) {
      __DRIdrawablePrivate *curDrawPriv;
      tmesa = TDFX_CONTEXT(ctx);
      curDrawPriv = tmesa->dri.context->driDrawablePriv;

      if ( curDrawPriv == driDrawPriv ) {
	 /* swapping window bound to current context, flush first */
	 _mesa_swapbuffers( ctx );
	 LOCK_HARDWARE( tmesa );
      }
      else {
         /* find the tmesa context previously bound to the window */
	 tmesa = (tdfxContextPtr) driDrawPriv->driContextPriv->driverPrivate;
         if ( !tmesa )
            return;
	 LOCK_HARDWARE( tmesa );
	 grSstSelect( tmesa->glide.board );
         printf( "SwapBuf SetState 1\n" );
	 grGlideSetState( tmesa->glide.state );
      }
   }

#ifdef STATS
   {
      int stalls;
      static int prevStalls = 0;

      stalls = grFifoGetStalls();

      fprintf( stderr, "%s:\n", __FUNCTION__ );
      if ( stalls != prevStalls ) {
	 fprintf( stderr, "    %d stalls occurred\n",
		  stalls - prevStalls );
	 prevStalls = stalls;
      }
      if ( tmesa && tmesa->texSwaps ) {
	 fprintf( stderr, "    %d texture swaps occurred\n",
		  tmesa->texSwaps );
	 tmesa->texSwaps = 0;
      }
   }
#endif

   if ( tmesa->scissoredClipRects ) {
      /* restore clip rects without scissor box */
      grDRIPosition( driDrawPriv->x, driDrawPriv->y,
                     driDrawPriv->w, driDrawPriv->h,
                     driDrawPriv->numClipRects, driDrawPriv->pClipRects );
   }

   grDRIBufferSwap( tmesa->glide.swapInterval );

   if ( tmesa->scissoredClipRects ) {
      /* restore clip rects WITH scissor box */
      grDRIPosition( driDrawPriv->x, driDrawPriv->y,
                     driDrawPriv->w, driDrawPriv->h,
                     tmesa->numClipRects, tmesa->pClipRects );
   }

   tmesa->stats.swapBuffer++;

   if ( ctx ) {
      if ( ctx->DriverCtx != tmesa ) {
         tmesa = TDFX_CONTEXT(ctx);
	 grSstSelect( tmesa->glide.board );
         printf( "SwapBuf SetState 2\n" );
	 grGlideSetState( tmesa->glide.state );
      }
      UNLOCK_HARDWARE( tmesa );
   }
}


/* We don't have any special fullscreen mode stuff yet.
 */
static GLboolean
tdfxOpenFullScreen( __DRIcontextPrivate *driContextPriv )
{
   return GL_TRUE;
}

static GLboolean
tdfxCloseFullScreen( __DRIcontextPrivate *driContextPriv )
{
   return GL_TRUE;
}



static struct __DriverAPIRec tdfxAPI = {
   tdfxInitDriver,
   tdfxDestroyScreen,
   tdfxCreateContext,
   tdfxDestroyContext,
   tdfxCreateBuffer,
   tdfxDestroyBuffer,
   tdfxSwapBuffers,
   tdfxMakeCurrent,
   tdfxUnbindContext,
   tdfxOpenFullScreen,
   tdfxCloseFullScreen
};


/* This is the bootstrap function for the driver.
 * The __driCreateScreen name is the symbol that libGL.so fetches.
 * Return:  pointer to a __DRIscreenPrivate.
 */
void *__driCreateScreen( Display *dpy, int scrn, __DRIscreen *psc,
			 int numConfigs, __GLXvisualConfig *config )
{
   __DRIscreenPrivate *psp;
   psp = __driUtilCreateScreen( dpy, scrn, psc, numConfigs, config, &tdfxAPI );
   return (void *) psp;
}


/* This function is called by libGL.so as soon as libGL.so is loaded.
 * This is where we'd register new extension functions with the dispatcher.
 */
void __driRegisterExtensions( void )
{
#if 0
   /* Example.  Also look in tdfx_dd.c for more details. */
   {
      const int _gloffset_FooBarEXT = 555; /* just an example number! */
      if ( _glapi_add_entrypoint( "glFooBarEXT", _gloffset_FooBarEXT ) ) {
	 void *f = glXGetProcAddressARB( "glFooBarEXT" );
	 assert( f );
      }
   }
#endif
}
