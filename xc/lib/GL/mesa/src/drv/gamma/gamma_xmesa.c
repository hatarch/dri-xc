/* $XFree86: xc/lib/GL/mesa/src/drv/gamma/gamma_xmesa.c,v 1.8 2000/12/07 20:26:05 dawes Exp $ */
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
 * 3DLabs Gamma driver
 */

#include "gamma_context.h"
#include "context.h"
#include "mmath.h"

static gammaContextPtr gammaCtx = NULL;

static GLboolean 
gammaInitDriver(__DRIscreenPrivate *sPriv)
{
    sPriv->private = (void *) gammaCreateScreen( sPriv );

    if (!sPriv->private) {
	gammaDestroyScreen( sPriv );
	return GL_FALSE;
    }

    return GL_TRUE;
}

static void 
gammaResetDriver(__DRIscreenPrivate *sPriv)
{
    gammaDestroyScreen( sPriv );
}


static void 
gammaDestroyContext(__DRIcontextPrivate *driContextPriv)
{
    gammaContextPtr gmesa = (gammaContextPtr)driContextPriv->driverPrivate;

    if (gmesa) {
      _swsetup_DestroyContext( gmesa->glCtx );
      _tnl_DestroyContext( gmesa->glCtx );
      _ac_DestroyContext( gmesa->glCtx );
      _swrast_DestroyContext( gmesa->glCtx );

      gammaFreeVB( gmesa->glCtx );

      /* free the Mesa context */
      gmesa->glCtx->DriverCtx = NULL;
      _mesa_destroy_context(gmesa->glCtx);

      Xfree(gmesa);
      driContextPriv->driverPrivate = NULL;
    }
}


static GLframebuffer *
gammaCreateWindowBuffer( Display *dpy,
			 __DRIscreenPrivate *driScrnPriv,
			 __DRIdrawablePrivate *driDrawPriv,
			 GLvisual *mesaVis)
{
   return gl_create_framebuffer(mesaVis,
                                GL_FALSE,  /* software depth buffer? */
                                mesaVis->stencilBits > 0,
                                mesaVis->accumRedBits > 0,
                                mesaVis->alphaBits > 0
                                );
}


static GLframebuffer *
gammaCreatePixmapBuffer( Display *dpy,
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
                                mesaVis->stencilBits > 0,
                                mesaVis->accumRedBits > 0,
                                mesaVis->alphaBits > 0
                                );
#else
   return NULL;  /* not implemented yet */
#endif
}


static void 
gammaSwapBuffers(__DRIdrawablePrivate *driDrawPriv)
{
    /*
    ** NOT_DONE: This assumes buffer is currently bound to a context.
    ** This needs to be able to swap buffers when not currently bound.
    */
    if (gammaCtx == NULL)
	return;

    VALIDATE_DRAWABLE_INFO(gammaCtx);

    /* Flush any partially filled buffers */
    FLUSH_DMA_BUFFER(gammaCtx);

    if (gammaCtx->EnabledFlags & GAMMA_BACK_BUFFER) {
	int src, dst, x0, y0, x1, h;
	int i;
	int nRect = driDrawPriv->numClipRects;
	XF86DRIClipRectPtr pRect = driDrawPriv->pClipRects;
	__DRIscreenPrivate *driScrnPriv = gammaCtx->driScreen;

#ifdef DO_VALIDATE
	DRM_SPINLOCK(&driScrnPriv->pSAREA->drawable_lock,
		     driScrnPriv->drawLockID);
	VALIDATE_DRAWABLE_INFO_NO_LOCK(gammaCtx);
#endif

	CHECK_DMA_BUFFER(gammaCtx, 2);
	WRITE(gammaCtx->buf, FBReadMode, (gammaCtx->FBReadMode |
					 FBReadSrcEnable));
	WRITE(gammaCtx->buf, LBWriteMode, LBWriteModeDisable);

	for (i = 0; i < nRect; i++, pRect++) {
	    x0 = pRect->x1;
	    x1 = pRect->x2;
	    h  = pRect->y2 - pRect->y1;
	    y0 = driScrnPriv->fbHeight - (pRect->y1+h);

	    src = (y0/2)*driScrnPriv->fbWidth+x0;
	    y0 += driScrnPriv->fbHeight;
	    dst = (y0/2)*driScrnPriv->fbWidth+x0;

	    CHECK_DMA_BUFFER(gammaCtx, 9);
	    WRITE(gammaCtx->buf, StartXDom,       x0<<16);   /* X0dest */
	    WRITE(gammaCtx->buf, StartY,          y0<<16);   /* Y0dest */
	    WRITE(gammaCtx->buf, StartXSub,       x1<<16);   /* X1dest */
	    WRITE(gammaCtx->buf, GLINTCount,      h);        /* H */
	    WRITE(gammaCtx->buf, dY,              1<<16);    /* ydir */
	    WRITE(gammaCtx->buf, dXDom,           0<<16);
	    WRITE(gammaCtx->buf, dXSub,           0<<16);
	    WRITE(gammaCtx->buf, FBSourceOffset, (dst-src));
	    WRITE(gammaCtx->buf, Render,          0x00040048); /* NOT_DONE */
	}

	/*
	** NOTE: FBSourceOffset (above) is backwards from what is
	** described in the manual (i.e., dst-src instead of src-dst)
	** due to our using the bottom-left window origin instead of the
	** top-left window origin.
	*/

	/* Restore FBReadMode */
	CHECK_DMA_BUFFER(gammaCtx, 2);
	WRITE(gammaCtx->buf, FBReadMode, (gammaCtx->FBReadMode |
					 gammaCtx->AB_FBReadMode));
	WRITE(gammaCtx->buf, LBWriteMode, LBWriteModeEnable);

#ifdef DO_VALIDATE
	PROCESS_DMA_BUFFER_TOP_HALF(gammaCtx);

	DRM_SPINUNLOCK(&driScrnPriv->pSAREA->drawable_lock,
		       driScrnPriv->drawLockID);
	VALIDATE_DRAWABLE_INFO_NO_LOCK_POST(gammaCtx);

	PROCESS_DMA_BUFFER_BOTTOM_HALF(gammaCtx);
#else
	FLUSH_DMA_BUFFER(gammaCtx);
#endif

    }
}

static GLboolean 
gammaMakeCurrent(__DRIcontextPrivate *driContextPriv,
		 __DRIdrawablePrivate *driDrawPriv,
		 __DRIdrawablePrivate *driReadPriv)
{
    if (driContextPriv) {
	gammaCtx = (gammaContextPtr)driContextPriv->driverPrivate;

	gl_make_current2( gammaCtx->glCtx, 
			  driDrawPriv->mesaBuffer,
			  driReadPriv->mesaBuffer );

	if (gammaCtx->driDrawable != driDrawPriv) {
	    gammaCtx->driDrawable = driDrawPriv;
	    gammaCtx->dirty = ~0;
	}

	gammaCtx->Window &= ~W_GIDMask;
	gammaCtx->Window |= (driDrawPriv->index << 5);
	CHECK_DMA_BUFFER(gammaCtx,1);
	WRITE(gammaCtx->buf, GLINTWindow, gammaCtx->Window);

	gammaCtx->new_state = GAMMA_NEW_WINDOW | GAMMA_NEW_CLIP;

#if 0
	if (!gammaCtx->glCtx->Viewport.Width) {
#endif
	    gl_Viewport(gammaCtx->glCtx, 0, 0, driDrawPriv->w, driDrawPriv->h);
#if 0
	}
#endif
    } else {
	gammaCtx = NULL;
    }
    return GL_TRUE;
}


static GLboolean 
gammaUnbindContext( __DRIcontextPrivate *driContextPriv )
{
   return GL_TRUE;
}

static GLboolean
gammaOpenFullScreen(__DRIcontextPrivate *driContextPriv)
{
    return GL_TRUE;
}

static GLboolean
gammaCloseFullScreen(__DRIcontextPrivate *driContextPriv)
{
    return GL_TRUE;
}


static struct __DriverAPIRec gammaAPI = {
   gammaInitDriver,
   gammaDestroyScreen,
   gammaCreateContext,
   gammaDestroyContext,
   gammaCreateWindowBuffer,
   gammaCreatePixmapBuffer,
   gammaSwapBuffers,
   gammaMakeCurrent,
   gammaUnbindContext,
   gammaOpenFullScreen,
   gammaCloseFullScreen
};



/*
 * This is the bootstrap function for the driver.
 * The __driCreateScreen name is the symbol that libGL.so fetches.
 * Return:  pointer to a __DRIscreenPrivate.
 */
void *__driCreateScreen(Display *dpy, int scrn, __DRIscreen *psc,
                        int numConfigs, __GLXvisualConfig *config)
{
   __DRIscreenPrivate *psp;
   psp = __driMesaCreateScreen(dpy, scrn, psc, numConfigs, config, &gammaAPI);
   return (void *) psp;
}

void __driRegisterExtensions(void)
{
   /* No extensions */
}


