/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_TEXMAN_H__
#define __TDFX_TEXMAN_H__

#ifdef GLX_DIRECT_RENDERING

#define tdfxTMGetTexInfo(o) ((tdfxTexInfo*)((o)->DriverData))
#define TDFX_TEXTURE_DATA(t) tdfxTMGetTexInfo((t)->Current)

extern void tdfxTMInit( tdfxContextPtr fxMesa );
extern void tdfxTMClose( tdfxContextPtr fxMesa );

extern void tdfxTMReloadMipMapLevel( GLcontext *ctx,
				     struct gl_texture_object *tObj,
				     GLint level );
extern void tdfxTMReloadSubMipMapLevel( GLcontext *ctx,
					struct gl_texture_object *tObj,
					GLint level, GLint yoffset,
					GLint height );

extern void tdfxTMMoveInTMLocked( tdfxContextPtr fxMesa,
				  struct gl_texture_object *tObj,
				  FxU32 targetTMU );
extern void tdfxTMMoveOutTMLocked( tdfxContextPtr fxMesa,
				   struct gl_texture_object *tObj );

extern void tdfxTMFreeTexture( tdfxContextPtr fxMesa,
			       struct gl_texture_object *tObj );

extern void tdfxTMRestoreTexturesLocked( tdfxContextPtr fxMesa );


#define fxTMMoveInTM( fxMesa, tObj, targetTMU )			\
   do {								\
      LOCK_HARDWARE( fxMesa );					\
      tdfxTMMoveInTMLocked( fxMesa, tObj, targetTMU );		\
      UNLOCK_HARDWARE( fxMesa );				\
   } while (0)

#define tdfxTMMoveOutTM( fxMesa, tObj )				\
   do {								\
      LOCK_HARDWARE( fxMesa );					\
      tdfxTMMoveOutTMLocked( fxMesa, tObj );			\
      UNLOCK_HARDWARE( fxMesa );				\
   } while (0)

#endif
#endif
