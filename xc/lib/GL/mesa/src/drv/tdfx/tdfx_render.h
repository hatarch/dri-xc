/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_RENDER_H__
#define __TDFX_RENDER_H__

#ifdef GLX_DIRECT_RENDERING

#include "tdfx_context.h"

extern void tdfxDDInitRenderFuncs( GLcontext *ctx );

extern void tdfxUploadClipRects( tdfxContextPtr fxMesa );

extern void tdfxSwapBuffers( tdfxContextPtr fxMesa );

extern void tdfxEmitHwStateLocked( tdfxContextPtr fxMesa );


#define FLUSH_BATCH( fxMesa )


#endif /* GLX_DIRECT_RENDERING */

#endif /* __TDFX_RENDER_H__ */
