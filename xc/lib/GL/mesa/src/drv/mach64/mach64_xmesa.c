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

#ifdef GLX_DIRECT_RENDERING

#include "mach64_context.h"
#include "mach64_ioctl.h"
#include "mach64_state.h"

#include "context.h"
#include "simple_list.h"
#include "mmath.h"

extern void __driRegisterExtensions( void );

static mach64ContextPtr mach64Ctx = NULL;


/* Initialize the driver specific screen private data.
 */
GLboolean XMesaInitDriver( __DRIscreenPrivate *sPriv )
{
   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaInitDriver\n" );

   sPriv->private = (void *)mach64CreateScreen( sPriv );
   if ( !sPriv->private ) {
      mach64DestroyScreen( sPriv );
      return GL_FALSE;
   }

   return GL_TRUE;
}

/* Reset the driver specific screen private data.
 */
void XMesaResetDriver( __DRIscreenPrivate *sPriv )
{
   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaResetDriver\n" );

   mach64DestroyScreen( sPriv );
}

/* Create and initialize the Mesa and driver specific visual data.
 */
GLvisual *XMesaCreateVisual( Display *dpy,
			     __DRIscreenPrivate *driScrnPriv,
			     const XVisualInfo *visinfo,
			     const __GLXvisualConfig *config )
{
   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaCreateVisual\n" );

   /* Drivers may change the args to _mesa_create_visual() in order to
    * setup special visuals.
    */
   return _mesa_create_visual( config->rgba,
			       config->doubleBuffer,
			       config->stereo,
			       _mesa_bitcount(visinfo->red_mask),
			       _mesa_bitcount(visinfo->green_mask),
			       _mesa_bitcount(visinfo->blue_mask),
			       config->alphaSize,
			       0, /* index bits */
			       config->depthSize,
			       config->stencilSize,
			       config->accumRedSize,
			       config->accumGreenSize,
			       config->accumBlueSize,
			       config->accumAlphaSize,
			       0 /* num samples */ );
}

/* Create and initialize the Mesa and driver specific context data.
 */
GLboolean XMesaCreateContext( Display *dpy, GLvisual *mesaVis,
			      __DRIcontextPrivate *driContextPriv )
{
   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaCreateContext\n" );

   return mach64CreateContext( dpy, mesaVis, driContextPriv );
}

/* Destroy the Mesa and driver specific context data.
 */
void XMesaDestroyContext( __DRIcontextPrivate *driContextPriv )
{
   mach64ContextPtr mmesa = (mach64ContextPtr)driContextPriv->driverPrivate;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaDestroyContext\n" );

   if ( mmesa == mach64Ctx ) {
      mach64Ctx = NULL;
   }
   mach64DestroyContext( mmesa );
}

/* Create and initialize the Mesa and driver specific pixmap buffer
 * data.
 */
GLframebuffer *XMesaCreateWindowBuffer( Display *dpy,
					__DRIscreenPrivate *driScrnPriv,
					__DRIdrawablePrivate *driDrawPriv,
					GLvisual *mesaVis )
{
   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaCreateWindowBuffer\n" );

   return gl_create_framebuffer( mesaVis,
				 GL_FALSE,  /* software depth buffer? */
				 mesaVis->StencilBits > 0,
				 mesaVis->AccumRedBits > 0,
				 mesaVis->AlphaBits > 0 );
}

/* Create and initialize the Mesa and driver specific pixmap buffer
 * data.
 */
GLframebuffer *XMesaCreatePixmapBuffer( Display *dpy,
                                        __DRIscreenPrivate *driScrnPriv,
                                        __DRIdrawablePrivate *driDrawPriv,
                                        GLvisual *mesaVis )
{
   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaCreatePixmapBuffer\n" );

#if 0
   /* Different drivers may have different combinations of hardware and
    * software ancillary buffers.
    */
   return gl_create_framebuffer( mesaVis,
				 GL_FALSE,  /* software depth buffer? */
				 mesaVis->StencilBits > 0,
				 mesaVis->AccumRedBits > 0,
				 mesaVis->AlphaBits > 0 );
#else
   return NULL;  /* not implemented yet */
#endif
}

/* Copy the back color buffer to the front color buffer.
 */
void XMesaSwapBuffers( __DRIdrawablePrivate *driDrawPriv )
{
   mach64ContextPtr mmesa = mach64Ctx;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaSwapBuffers\n" );

   /* FIXME: This assumes buffer is currently bound to a context.  This
    * needs to be able to swap buffers when not currently bound.  Also,
    * this needs to swap according to buffer, and NOT according to
    * context!
    */
   if ( mmesa == NULL ) return;

   /* Only swap buffers when a back buffer exists
    */
   if ( mmesa->glCtx->Visual->DBflag ) {
      FLUSH_VB( mmesa->glCtx, "swap buffers" );
      mach64SwapBuffers( mmesa );
   }
}

/* Force the context `c' to be the current context and associate with it
 * buffer `b'.
 */
GLboolean XMesaMakeCurrent(__DRIcontextPrivate *driContextPriv,
			   __DRIdrawablePrivate *driDrawPriv,
			   __DRIdrawablePrivate *driReadPriv)
{
   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaMakeCurrent\n" );

   if ( driContextPriv ) {
      mach64Ctx = (mach64ContextPtr) driContextPriv->driverPrivate;

      gl_make_current2( mach64Ctx->glCtx,
			driDrawPriv->mesaBuffer,
			driReadPriv->mesaBuffer );

      if ( mach64Ctx->driDrawable != driDrawPriv ) {
	 mach64Ctx->driDrawable = driDrawPriv;
	 mach64Ctx->dirty = MACH64_UPLOAD_ALL;
      }

      if ( !mach64Ctx->glCtx->Viewport.Width ) {
	 gl_Viewport( mach64Ctx->glCtx, 0, 0,
		      driDrawPriv->w, driDrawPriv->h );
      }
   } else {
      gl_make_current( 0, 0 );
      mach64Ctx = NULL;
   }

   return GL_TRUE;
}

/* Force the context `c' to be unbound from its buffer.
 */
GLboolean XMesaUnbindContext( __DRIcontextPrivate *driContextPriv )
{
   mach64ContextPtr mmesa = (mach64ContextPtr) driContextPriv->driverPrivate;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI )
      fprintf( stderr, "XMesaUnbindContext\n" );

   if ( mmesa ) {
      mmesa->dirty = MACH64_UPLOAD_ALL;
   }
   return GL_TRUE;
}

GLboolean
XMesaOpenFullScreen(__DRIcontextPrivate *driContextPriv)
{
	    return GL_TRUE;
}
 
GLboolean
XMesaCloseFullScreen(__DRIcontextPrivate *driContextPriv)
{
	    return GL_TRUE;
}

/* This function is called by libGL.so as soon as libGL.so is loaded.
 * This is where we'd register new extension functions with the
 * dispatcher.
 */
void __driRegisterExtensions( void )
{
}

#endif
