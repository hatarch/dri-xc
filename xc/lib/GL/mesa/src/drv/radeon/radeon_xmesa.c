/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
               VA Linux Systems Inc., Fremont, California.

All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifdef GLX_DIRECT_RENDERING

/* Radeon Mesa driver includes */
#include "radeon_context.h"
#include "radeon_ioctl.h"
#include "radeon_state.h"
#include "radeon_tex.h"

/* Mesa src includes */
#include "context.h"
#include "simple_list.h"
#include "mmath.h"

extern void __driRegisterExtensions( void );

#ifndef RADEON_DEBUG
int RADEON_DEBUG = (0
/*		    | DEBUG_ALWAYS_SYNC */
		    | DEBUG_VERBOSE_API
		    | DEBUG_VERBOSE_MSG
		    | DEBUG_VERBOSE_LRU
		    | DEBUG_VERBOSE_DRI
		    | DEBUG_VERBOSE_IOCTL
		    | DEBUG_VERBOSE_2D
   );
#endif

#if DEBUG_LOCKING
char *prevLockFile = NULL;
int   prevLockLine = 0;
#endif

static radeonContextPtr radeonContext = NULL;


/* Initialize the driver specific screen private data */
GLboolean XMesaInitDriver(__DRIscreenPrivate *sPriv)
{
    sPriv->private = (void *)radeonCreateScreen(sPriv);
    if (!sPriv->private) {
	radeonDestroyScreen(sPriv);
	return GL_FALSE;
    }

    return GL_TRUE;
}

/* Reset the driver specific screen private data */
void XMesaResetDriver(__DRIscreenPrivate *sPriv)
{
    radeonDestroyScreen(sPriv);
}

/* Create and initialize the Mesa and driver specific visual data */
GLvisual *XMesaCreateVisual(Display *dpy,
			    __DRIscreenPrivate *driScrnPriv,
			    const XVisualInfo *visinfo,
			    const __GLXvisualConfig *config)
{
    /* Drivers may change the args to _mesa_create_visual() in order to
     * setup special visuals.
     */
    return _mesa_create_visual(config->rgba,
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
			       0 /* num samples */);
}

/* Create and initialize the Mesa and driver specific context data */
GLboolean XMesaCreateContext(Display *dpy, GLvisual *mesaVis,
			     __DRIcontextPrivate *driContextPriv)
{
    return radeonCreateContext(dpy, mesaVis, driContextPriv);
}

/* Destroy the Mesa and driver specific context data */
void XMesaDestroyContext(__DRIcontextPrivate *driContextPriv)
{
    radeonContextPtr radeon_ctx =
	(radeonContextPtr)driContextPriv->driverPrivate;

    if (radeon_ctx == (void *)radeonContext) radeonContext = NULL;
    radeonDestroyContext(radeon_ctx);
}

/* Create and initialize the Mesa and driver specific pixmap buffer data */
GLframebuffer *XMesaCreateWindowBuffer(Display *dpy,
				       __DRIscreenPrivate *driScrnPriv,
				       __DRIdrawablePrivate *driDrawPriv,
				       GLvisual *mesaVis)
{
   return gl_create_framebuffer(mesaVis,
                                GL_FALSE,  /* software depth buffer? */
                                mesaVis->StencilBits > 0,
                                mesaVis->AccumRedBits > 0,
                                mesaVis->AlphaBits > 0
                                );
}

/* Create and initialize the Mesa and driver specific pixmap buffer data */
GLframebuffer *XMesaCreatePixmapBuffer(Display *dpy,
				       __DRIscreenPrivate *driScrnPriv,
				       __DRIdrawablePrivate *driDrawPriv,
				       GLvisual *mesaVis)
{
#if 0
    /* Different drivers may have different combinations of hardware and
     * software ancillary buffers.
     */
    return gl_create_framebuffer(mesaVis,
				 GL_FALSE,  /* software depth buffer? */
				 mesaVis->StencilBits > 0,
				 mesaVis->AccumRedBits > 0,
				 mesaVis->AlphaBits > 0);
#else
    return NULL;  /* not implemented yet */
#endif
}

/* Copy the back color buffer to the front color buffer */
void XMesaSwapBuffers(__DRIdrawablePrivate *driDrawPriv)
{
    /* FIXME: This assumes buffer is currently bound to a context.  This
       needs to be able to swap buffers when not currently bound.  Also,
       this needs to swap according to buffer, and NOT according to
       context! */
    if (radeonContext == NULL) return;

    /* Only swap buffers when a back buffer exists */
    if (RADEON_MESACTX(radeonContext)->Visual->DBflag) {
	FLUSH_VB(RADEON_MESACTX(radeonContext), "swap buffers");
	radeonSwapBuffers(radeonContext);
    }
}

/* Force the context `c' to be the current context and associate with it
   buffer `b' */
GLboolean XMesaMakeCurrent(__DRIcontextPrivate *driContextPriv,
			   __DRIdrawablePrivate *driDrawPriv,
			   __DRIdrawablePrivate *driReadPriv)
{
    if (driContextPriv) {
	radeonContextPtr radeon_ctx =
	    (radeonContextPtr)driContextPriv->driverPrivate;

	if (radeonContext &&
	    radeon_ctx == (void *)radeonContext &&
	    driDrawPriv == RADEON_DRIDRAWABLE(radeonContext))
	    return GL_TRUE;

	radeonContext = radeonMakeCurrent(radeonContext, radeon_ctx,
					  driDrawPriv);

	gl_make_current2(RADEON_MESACTX(radeonContext),
			 driDrawPriv->mesaBuffer, driReadPriv->mesaBuffer);

	if (radeonContext->driDrawable != driDrawPriv) {
	    radeonContext->driDrawable = driDrawPriv;
	    radeonContext->dirty = RADEON_UPLOAD_ALL;
	}

	if (!RADEON_MESACTX(radeonContext)->Viewport.Width) {
	    gl_Viewport(RADEON_MESACTX(radeonContext), 0, 0,
			driDrawPriv->w, driDrawPriv->h);
	}
    } else {
	gl_make_current(0,0);
	radeonContext = NULL;
    }

    return GL_TRUE;
}

/* Force the context `c' to be unbound from its buffer */
GLboolean XMesaUnbindContext(__DRIcontextPrivate *driContextPriv)
{
    return GL_TRUE;
}

/* This function is called by libGL.so as soon as libGL.so is loaded.
 * This is where we'd register new extension functions with the dispatcher.
 */
void __driRegisterExtensions( void )
{
}

/* Update the hardware state.  This is called if another context has
 * grabbed the hardware lock, which includes the X server.  This
 * function also updates the driver's window state after the X server
 * moves, resizes or restacks a window -- the change will be reflected
 * in the drawable position and clip rects.  Since the X server grabs
 * the hardware lock when it changes the window state, this routine will
 * automatically be called after such a change.
 */
void radeonGetLock( radeonContextPtr radeon_ctx, GLuint flags )
{
    __DRIdrawablePrivate *dPriv = radeon_ctx->driDrawable;
    __DRIscreenPrivate *sPriv = radeon_ctx->driScreen;
    RADEONSAREAPriv *sarea = radeon_ctx->sarea;
    int stamp = dPriv->lastStamp;
    int i;

    drmGetLock( radeon_ctx->driFd, radeon_ctx->hHWContext, flags );

    /* The window might have moved, so we might need to get new clip
     * rects.
     *
     * NOTE: This releases and regrabs the hw lock to allow the X server
     * to respond to the DRI protocol request for new drawable info.
     * Since the hardware state depends on having the latest drawable
     * clip rects, all state checking must be done _after_ this call.
     */
    XMESA_VALIDATE_DRAWABLE_INFO( radeon_ctx->display, sPriv, dPriv );

    if ( stamp != dPriv->lastStamp ) {
	radeon_ctx->new_state |= RADEON_NEW_WINDOW | RADEON_NEW_CLIP;
	radeon_ctx->SetupDone = 0;
    }

    radeon_ctx->dirty |= RADEON_UPLOAD_CONTEXT | RADEON_UPLOAD_CLIPRECTS;

    radeon_ctx->numClipRects = dPriv->numClipRects;
    radeon_ctx->pClipRects = dPriv->pClipRects;

    if ( sarea->ctxOwner != radeon_ctx->hHWContext ) {
	sarea->ctxOwner = radeon_ctx->hHWContext;
	radeon_ctx->dirty = RADEON_UPLOAD_ALL;
    }

    for ( i = 0 ; i < radeon_ctx->lastTexHeap ; i++ ) {
	if ( sarea->texAge[i] != radeon_ctx->lastTexAge[i] ) {
	    radeonAgeTextures( radeon_ctx, i );
	}
    }
}

#endif
