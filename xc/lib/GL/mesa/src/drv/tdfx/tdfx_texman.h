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

extern void tdfxTMInit( tdfxContextPtr fxMesa );

extern void tdfxTMClose( tdfxContextPtr fxMesa );

extern void tdfxTMReloadMipMapLevel( GLcontext *ctx,
				     struct gl_texture_object *tObj,
				     GLint level );
extern void tdfxTMReloadSubMipMapLevel( GLcontext *ctx,
					struct gl_texture_object *tObj,
					GLint level, GLint yoffset,
					GLint height );

extern void tdfxTMMoveInTM_NoLock( tdfxContextPtr fxMesa,
                                   struct gl_texture_object *tObj,
                                   FxU32 targetTMU );

extern void tdfxTMMoveOutTM_NoLock( tdfxContextPtr fxMesa,
                                    struct gl_texture_object *tObj );

extern void tdfxTMFreeTexture( tdfxContextPtr fxMesa,
			       struct gl_texture_object *tObj );

extern void tdfxTMRestoreTextures_NoLock( tdfxContextPtr fxMesa );


#define tdfxTMMoveInTM( fxMesa, tObj, targetTMU )		\
   do {								\
      LOCK_HARDWARE( fxMesa );					\
      tdfxTMMoveInTM_NoLock( fxMesa, tObj, targetTMU );		\
      UNLOCK_HARDWARE( fxMesa );				\
   } while (0)

#define tdfxTMMoveOutTM( fxMesa, tObj )				\
   do {								\
      LOCK_HARDWARE( fxMesa );					\
      tdfxTMMoveOutTM_NoLock( fxMesa, tObj );			\
      UNLOCK_HARDWARE( fxMesa );				\
   } while (0)

#endif
#endif
