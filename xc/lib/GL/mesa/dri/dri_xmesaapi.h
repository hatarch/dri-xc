/* $XFree86: xc/lib/GL/mesa/dri/dri_xmesaapi.h,v 1.3 2000/02/23 04:46:38 martin Exp $ */
/**************************************************************************

Copyright 1998-1999 Precision Insight, Inc., Cedar Park, Texas.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *   Brian E. Paul <brian@precisioninsight.com>
 */


#ifndef _DRI_XMESAAPI_H_
#define _DRI_XMESAAPI_H_

#include "dri_mesa.h"
#include "../src/types.h"


typedef struct xmesa_context *XMesaContext;

typedef struct xmesa_visual *XMesaVisual;

typedef struct xmesa_buffer *XMesaBuffer;

typedef GLXDrawable XMesaWindow;



struct xmesa_context {
   GLcontext *gl_ctx;		/* the core library context */
   Display *display;

   __DRIcontextPrivate *driContextPriv; /* back pointer to DRI context
					 * used for locking
					 */
   void *private;			/* device-specific private context */
};


struct xmesa_visual {
   GLvisual *gl_visual;		/* Device independent visual parameters */
   Display *display;
   int level;
   int VisualCaveat;
};


struct xmesa_buffer {
   GLframebuffer *gl_buffer;	/* depth, stencil, accum, etc buffers */
   XMesaContext xm_context;     /* the context associated with this buffer */

   __DRIdrawablePrivate *driDrawPriv;	/* back pointer to DRI drawable used
					 * for direct access to framebuffer
					 */
   void *private;			/* device-specific private drawable */
};



extern GLboolean XMesaInitDriver( __DRIscreenPrivate *driScrnPriv );

extern void XMesaResetDriver( __DRIscreenPrivate *driScrnPriv );

extern XMesaVisual XMesaCreateVisual( Display *display,
                                      XVisualInfo *visinfo,
                                      GLboolean rgb_flag,
                                      GLboolean alpha_flag,
                                      GLboolean db_flag,
                                      GLboolean stereo_flag,
                                      GLboolean ximage_flag,
                                      GLint depth_size,
                                      GLint stencil_size,
                                      GLint accum_red_size,
                                      GLint accum_green_size,
                                      GLint accum_blue_size,
                                      GLint accum_alpha_size,
                                      GLint num_samples,
                                      GLint level,
                                      GLint visualCaveat );

extern void XMesaDestroyVisual( XMesaVisual v );

extern XMesaContext XMesaCreateContext( XMesaVisual v,
					XMesaContext share_list,
					__DRIcontextPrivate *driContextPriv);

extern void XMesaDestroyContext( XMesaContext c );

extern XMesaBuffer XMesaCreateWindowBuffer( XMesaVisual v,
					    XMesaWindow w,
					    __DRIdrawablePrivate *driDrawPriv);

extern XMesaBuffer XMesaCreatePixmapBuffer( XMesaVisual v,
					    GLXDrawable p,
					    Colormap cmap,
					    __DRIdrawablePrivate *driDrawPriv);

extern void XMesaDestroyBuffer( XMesaBuffer b );

extern GLboolean XMesaMakeCurrent( XMesaContext c,
				   XMesaBuffer b );

extern GLboolean XMesaMakeCurrent2( XMesaContext c,
                                    XMesaBuffer drawBuffer,
                                    XMesaBuffer readBuffer );

extern GLboolean XMesaUnbindContext( XMesaContext c );

extern void XMesaSwapBuffers( XMesaBuffer b );





#define XMESA_VALIDATE_DRAWABLE_INFO(dpy, psp, pdp)                     \
do {                                                                    \
    while (*(pdp->pStamp) != pdp->lastStamp) {                          \
	DRM_UNLOCK(psp->fd, &psp->pSAREA->lock,                         \
		   pdp->driContextPriv->hHWContext);                    \
                                                                        \
	DRM_SPINLOCK(&psp->pSAREA->drawable_lock, psp->drawLockID);     \
	DRI_MESA_VALIDATE_DRAWABLE_INFO(dpy, psp->myNum, pdp);          \
	DRM_SPINUNLOCK(&psp->pSAREA->drawable_lock, psp->drawLockID);   \
                                                                        \
	DRM_LIGHT_LOCK(psp->fd, &psp->pSAREA->lock,                     \
		       pdp->driContextPriv->hHWContext);                \
    }                                                                   \
} while (0)



typedef struct __XMESAapiRec __XMESAapi;

struct __XMESAapiRec {
    /* XMESA Functions */
    GLboolean    (*InitDriver)(__DRIscreenPrivate *driScrnPriv);
    void         (*ResetDriver)(__DRIscreenPrivate *driScrnPriv);
    XMesaVisual  (*CreateVisual)(Display *display,
                                 XVisualInfo *visinfo,
                                 GLboolean rgb_flag,
                                 GLboolean alpha_flag,
                                 GLboolean db_flag,
                                 GLboolean stereo_flag,
                                 GLboolean ximage_flag,
                                 GLint depth_size,
                                 GLint stencil_size,
                                 GLint accum_red_size,
                                 GLint accum_green_size,
                                 GLint accum_blue_size,
                                 GLint accum_alpha_size,
                                 GLint num_samples,
                                 GLint level,
                                 GLint visualCaveat );
    void         (*DestroyVisual)(XMesaVisual v);
    XMesaContext (*CreateContext)(XMesaVisual v, XMesaContext share_list,
				  __DRIcontextPrivate *driContextPriv);
    void         (*DestroyContext)(XMesaContext c);
    XMesaBuffer  (*CreateWindowBuffer)(XMesaVisual v, XMesaWindow w,
				       __DRIdrawablePrivate *driDrawPriv);
    XMesaBuffer  (*CreatePixmapBuffer)(XMesaVisual v, GLXDrawable p,
				       Colormap c,
				       __DRIdrawablePrivate *driDrawPriv);
    void         (*DestroyBuffer)(XMesaBuffer b);
    void         (*SwapBuffers)(XMesaBuffer b);
    GLboolean    (*MakeCurrent)(XMesaContext c, XMesaBuffer b);
    GLboolean    (*UnbindContext)(XMesaContext c);
};



#endif /* _DRI_XMESAAPI_H_ */
