/* $XFree86$ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas.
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
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#ifdef GLX_DIRECT_RENDERING

/* r128 Mesa driver includes */
#include "r128_init.h"
#include "r128_context.h"
#include "r128_xmesa.h"
#include "r128_state.h"
#include "r128_tex.h"
#include "r128_swap.h"

/* Mesa src includes */
#include "context.h"
#include "simple_list.h"

#ifndef R128_DEBUG_FLAGS
int R128_DEBUG_FLAGS = (0
#if 0
			| DEBUG_ALWAYS_SYNC
			| DEBUG_VERBOSE_CCE
			| DEBUG_VERBOSE_OUTREG
			| DEBUG_VERBOSE_MSG
			| DEBUG_NO_OUTRING
			| DEBUG_NO_OUTREG
			| DEBUG_VERBOSE_API
			| DEBUG_VERBOSE_2D
			| DEBUG_VERBOSE_DRI
			| DEBUG_VALIDATE_RING
			| DEBUG_VERBOSE_IOCTL
#endif
    );
#endif

#if DEBUG_LOCKING
char *prevLockFile = NULL;
int   prevLockLine = 0;
#endif

static r128ContextPtr r128Context = NULL;

/* Count the number of bits set */
static int count_bits(unsigned int n)
{
    int bits = 0;

    while (n > 0) {
	if (n & 1) bits++;
	n >>= 1;
    }
    return bits;
}

/* Initialize the driver specific screen private data */
GLboolean XMesaInitDriver(__DRIscreenPrivate *sPriv)
{
    sPriv->private = (void *)r128CreateScreen(sPriv);
    if (!sPriv->private) {
	r128DestroyScreen(sPriv);
	return GL_FALSE;
    }

    return GL_TRUE;
}

/* Reset the driver specific screen private data */
void XMesaResetDriver(__DRIscreenPrivate *sPriv)
{
    r128DestroyScreen(sPriv);
}

/* Create and initialize the Mesa and driver specific visual data */
XMesaVisual XMesaCreateVisual(XMesaDisplay *display,
			      XMesaVisualInfo visinfo,
			      GLboolean rgb_flag,
			      GLboolean alpha_flag,
			      GLboolean db_flag,
			      GLboolean stereo_flag,
			      GLboolean ximage_flag,
			      GLint depth_size,
			      GLint stencil_size,
			      GLint accum_size,
			      GLint level)
{
    XMesaVisual v;

    /* Only RGB visuals are currently supported */
    if (!rgb_flag) return NULL;

    v = (XMesaVisual)Xmalloc(sizeof(*v));
    if (!v) return NULL;

    v->visinfo = (XVisualInfo *)Xmalloc(sizeof(*visinfo));
    if(!v->visinfo) {
	Xfree(v);
	return NULL;
    }
    memcpy(v->visinfo, visinfo, sizeof(*visinfo));

    v->display = display;
    v->level = level;

    v->gl_visual = (GLvisual *)Xmalloc(sizeof(*v->gl_visual));
    if (!v->gl_visual) {
	Xfree(v->visinfo);
	XFree(v);
	return NULL;
    }

    v->gl_visual->RGBAflag   = rgb_flag;
    v->gl_visual->DBflag     = db_flag;
    v->gl_visual->StereoFlag = stereo_flag;

    v->gl_visual->RedBits   = count_bits(visinfo->red_mask);
    v->gl_visual->GreenBits = count_bits(visinfo->green_mask);
    v->gl_visual->BlueBits  = count_bits(visinfo->blue_mask);
    v->gl_visual->AlphaBits = 0; /* Not currently supported */

    v->gl_visual->AccumBits   = accum_size;
    v->gl_visual->DepthBits   = depth_size;
    v->gl_visual->StencilBits = stencil_size;

    return v;
}

/* Destroy the Mesa and driver specific visual data */
void XMesaDestroyVisual(XMesaVisual v)
{
    Xfree(v->gl_visual);
    Xfree(v->visinfo);
    Xfree(v);
}

/* Create and initialize the Mesa and driver specific context data */
XMesaContext XMesaCreateContext(XMesaVisual v, XMesaContext share_list,
				__DRIcontextPrivate *driContextPriv)
{
    XMesaContext    c;

    c = (XMesaContext)Xmalloc(sizeof(*c));
    if (!c) {
	return NULL;
    }

    /* Initialize XMesaContext */
    c->display        = v->display;
    c->xm_visual      = v;
    c->xm_buffer      = NULL; /* Set by MakeCurrent */
    c->driContextPriv = driContextPriv;
    c->private        = (void *)r128CreateContext(v->gl_visual, c, share_list);
    if (!c->private) {
	Xfree(c);
	return NULL;
    }

    return c;
}

/* Destroy the Mesa and driver specific context data */
void XMesaDestroyContext(XMesaContext c)
{
    if (c->private == (void *)r128Context) r128Context = NULL;
    r128DestroyContext((r128ContextPtr)c->private);
    Xfree(c);
}

/* Create and initialize the Mesa and driver specific window buffer data */
XMesaBuffer XMesaCreateWindowBuffer(XMesaVisual v,
				    XMesaWindow w,
				    __DRIdrawablePrivate *driDrawPriv)
{
    XMesaBuffer xm_buf;

    xm_buf = (XMesaBuffer)Xmalloc(sizeof(*xm_buf));
    /* FIXME: Change when HW stencil support is added */
    xm_buf->gl_buffer = gl_create_framebuffer(v->gl_visual,
					      GL_FALSE,
					      v->gl_visual->StencilBits > 0,
					      v->gl_visual->AccumBits > 0,
					      v->gl_visual->AlphaBits > 0);
    xm_buf->driDrawPriv = driDrawPriv;

    return xm_buf;
}

/* Create and initialize the Mesa and driver specific pixmap buffer data */
XMesaBuffer XMesaCreatePixmapBuffer(XMesaVisual v,
				    XMesaPixmap p,
				    XMesaColormap c,
				    __DRIdrawablePrivate *driDrawPriv)
{
    XMesaBuffer xm_buf;

    xm_buf = (XMesaBuffer)Xmalloc(sizeof(*xm_buf));
    /* FIXME: Change when HW stencil support is added */
    xm_buf->gl_buffer = gl_create_framebuffer(v->gl_visual,
					      GL_FALSE,
					      v->gl_visual->StencilBits > 0,
					      v->gl_visual->AccumBits > 0,
					      v->gl_visual->AlphaBits > 0);
    xm_buf->driDrawPriv = driDrawPriv;

    return xm_buf;
}

/* Destroy the Mesa and driver specific color buffer data */
void XMesaDestroyBuffer(XMesaBuffer b)
{
    gl_destroy_framebuffer(b->gl_buffer);
    Xfree(b);
}

/* Copy the back color buffer to the front color buffer */
void XMesaSwapBuffers(XMesaBuffer b)
{
    /*
    ** FIXME: This assumes buffer is currently bound to a context.
    ** This needs to be able to swap buffers when not currently bound.
    */
    if (r128Context == NULL) return;

    /* Only swap buffers when a back buffer exists */
    if (R128_MESACTX(r128Context)->Visual->DBflag) {
	FLUSH_VB(R128_MESACTX(r128Context), "swap buffers");
	r128SwapBuffers(r128Context);
    }
}

/* Force the context `c' to be the current context and associate with it
   buffer `b' */
GLboolean XMesaMakeCurrent(XMesaContext c, XMesaBuffer b)
{
    if (c) {
	if (r128Context &&
	    c->private == (void *)r128Context &&
	    b->driDrawPriv == R128_DRIDRAWABLE(r128Context))
	    return GL_TRUE;

	r128Context = r128MakeCurrent(r128Context, (r128ContextPtr)c->private,
				      b->driDrawPriv);

	gl_make_current(R128_MESACTX(r128Context), b->gl_buffer);

	if (!R128_MESACTX(r128Context)->Viewport.Width) {
	    gl_Viewport(R128_MESACTX(r128Context), 0, 0,
			b->driDrawPriv->w, b->driDrawPriv->h);
	}
    } else {
	gl_make_current(0,0);
	r128Context = NULL;
    }

    return GL_TRUE;
}

/* Force the context `c' to be unbound from its buffer */
GLboolean XMesaUnbindContext(XMesaContext c)
{
    return GL_TRUE;
}

/* Update the hardware state.  This is called if another context has
   grabbed the hardware lock, which includes the X server.  This
   function also updates the driver's window state after the X server
   moves, resizes or restacks a window -- the change will be reflected
   in the drawable position and clip rects.  Since the X server grabs
   the hardware lock when it changes the window state, this routine will
   automatically be called after such a change. */
/* NOTE: This routine is only called while holding the hardware lock. */
void XMesaUpdateState(XMesaContext c)
{
    __DRIscreenPrivate   *sPriv = R128_DRISCREEN((r128ContextPtr)c->private);
    __DRIdrawablePrivate *dPriv = R128_DRIDRAWABLE((r128ContextPtr)c->private);
    int                   stamp = dPriv->lastStamp;

    /* The window might have moved, so we might need to get new clip
       rects.

       NOTE: This releases and regrabs the hw lock to allow the X server
       to respond to the DRI protocol request for new drawable info.
       Since the hardware state depends on having the latest drawable
       clip rects, all state checking must be done _after_ this call. */
    XMESA_VALIDATE_DRAWABLE_INFO(c->display, sPriv, dPriv);

    r128UpdateState((r128ContextPtr)c->private, (stamp != dPriv->lastStamp));
}

/* This function is called by libGL.so as soon as libGL.so is loaded.
 * This is where we'd register new extension functions with the dispatcher.
 */
void __driRegisterExtensions(void)
{
}

#endif
