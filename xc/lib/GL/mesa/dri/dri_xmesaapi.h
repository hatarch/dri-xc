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

#include "glxclient.h"
#include "dri_mesa.h"
#include "../src/types.h"


typedef struct xmesa_context *XMesaContext;

typedef GLXDrawable XMesaWindow;



struct xmesa_context {
   GLcontext *gl_ctx;		/* the core library context */
   Display *display;

   __DRIcontextPrivate *driContextPriv; /* back pointer to DRI context
					 * used for locking
					 */
   void *private;			/* device-specific private context */
};


extern GLboolean XMesaInitDriver( __DRIscreenPrivate *driScrnPriv );

extern void XMesaResetDriver( __DRIscreenPrivate *driScrnPriv );

extern GLvisual *XMesaCreateVisual(Display *dpy,
                                   __DRIscreenPrivate *driScrnPriv,
                                   const XVisualInfo *visinfo,
                                   const __GLXvisualConfig *config);

extern XMesaContext XMesaCreateContext( Display *display, GLvisual *v,
					XMesaContext share_list,
					__DRIcontextPrivate *driContextPriv);

extern void XMesaDestroyContext( XMesaContext c );

extern GLframebuffer *XMesaCreateWindowBuffer( Display *dpy,
                                           __DRIscreenPrivate *driScrnPriv,
                                           __DRIdrawablePrivate *driDrawPriv,
                                           GLvisual *mesaVis);

extern GLframebuffer *XMesaCreatePixmapBuffer( Display *dpy,
                                           __DRIscreenPrivate *driScrnPriv,
                                           __DRIdrawablePrivate *driDrawPriv,
                                           GLvisual *mesaVis);

extern GLboolean XMesaMakeCurrent( XMesaContext c,
				  __DRIdrawablePrivate *driDrawPriv,
				  __DRIdrawablePrivate *driReadPriv );

extern GLboolean XMesaUnbindContext( XMesaContext c );

extern void XMesaSwapBuffers( __DRIdrawablePrivate *driDrawPriv );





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



typedef struct __MesaAPIRec __MesaAPI;

struct __MesaAPIRec {
    /* XMESA Functions */
    GLboolean    (*InitDriver)(__DRIscreenPrivate *driScrnPriv);
    void         (*ResetDriver)(__DRIscreenPrivate *driScrnPriv);
    GLvisual *   (*CreateVisual)(Display *display,
                                 __DRIscreenPrivate *driScrnPriv,
                                 const XVisualInfo *visinfo,
                                 const __GLXvisualConfig *config);
    XMesaContext (*CreateContext)(Display *display, GLvisual *v,
                                  XMesaContext share_list,
				  __DRIcontextPrivate *driContextPriv);
    void         (*DestroyContext)(XMesaContext c);
    GLframebuffer * (*CreateWindowBuffer)(Display *dpy,
                                          __DRIscreenPrivate *driScrnPriv,
                                          __DRIdrawablePrivate *driDrawPriv,
                                          GLvisual *mesaVis);
    GLframebuffer * (*CreatePixmapBuffer)(Display *dpy,
                                          __DRIscreenPrivate *driScrnPriv,
                                          __DRIdrawablePrivate *driDrawPriv,
                                          GLvisual *mesaVis);
    void         (*SwapBuffers)(__DRIdrawablePrivate *driDrawPriv);
    GLboolean    (*MakeCurrent)(XMesaContext c,
                                __DRIdrawablePrivate *driDrawPriv,
                                __DRIdrawablePrivate *driReadPriv);
    GLboolean    (*UnbindContext)(XMesaContext c);
};



#endif /* _DRI_XMESAAPI_H_ */
