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

extern void tdfxFlushVertices( tdfxContextPtr fxMesa, int prim );

extern void tdfxEmitHwStateLocked( tdfxContextPtr fxMesa );


#if 0
static __inline FxU32 *tdfxAllocVertexDwords( tdfxContextPtr fxMesa,
					      int dwords, int prim )
{
   int bytes = dwords * 4;
   FxU32 *head;

   if ( fxMesa->buffer_used + bytes > fxMesa->buffer_total ) {
      tdfxFlushVertices( fxMesa, prim );
      fxMesa->buffer_used = 0;
   }

   head = (FxU32 *)((char *)fxMesa->buffer + fxMesa->buffer_used);

   fxMesa->buffer_used += bytes;
   return head;
}


#define FLUSH_BATCH( fxMesa )						\
do {									\
   if ( TDFX_DEBUG & DEBUG_VERBOSE_IOCTL )				\
      fprintf( stderr, "FLUSH_BATCH in %s\n", __FUNCTION__ );		\
   if ( fxMesa->buffer_used > 0 ) {					\
      tdfxFlushVertices( fxMesa, GR_TRIANGLES );			\
   }									\
} while (0)

#else
#define FLUSH_BATCH( fxMesa )
#endif


#endif /* GLX_DIRECT_RENDERING */

#endif /* __TDFX_RENDER_H__ */
