/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_LOCK_H__
#define __TDFX_LOCK_H__

#ifdef GLX_DIRECT_RENDERING

/* You can turn this on to find locking conflicts.
 */
#define DEBUG_LOCKING		0

#if DEBUG_LOCKING
extern char *prevLockFile;
extern int prevLockLine;

#define DEBUG_LOCK()							\
   do {									\
      prevLockFile = (__FILE__);					\
      prevLockLine = (__LINE__);					\
   } while (0)

#define DEBUG_RESET()							\
   do {									\
      prevLockFile = 0;							\
      prevLockLine = 0;							\
   } while (0)

#define DEBUG_CHECK_LOCK()						\
   do {									\
      if ( prevLockFile ) {						\
	 fprintf( stderr,						\
		  "LOCK SET!\n\tPrevious %s:%d\n\tCurrent: %s:%d\n",	\
		  prevLockFile, prevLockLine, __FILE__, __LINE__ );	\
	 exit( 1 );							\
      }									\
   } while (0)

#else

#define DEBUG_LOCK()
#define DEBUG_RESET()
#define DEBUG_CHECK_LOCK()

#endif /* DEBUG_LOCKING */


extern void tdfxGetLock( tdfxContextPtr fxMesa );


/* !!! We may want to separate locks from locks with validation.
   This could be used to improve performance for those things
   commands that do not do any drawing !!! */

#define DRM_LIGHT_LOCK_RETURN(fd,lock,context,__ret)                   \
	do {                                                           \
		DRM_CAS(lock,context,DRM_LOCK_HELD|context,__ret);     \
                if (__ret) drmGetLock(fd,context,0);                   \
        } while(0)

#define LOCK_HARDWARE( fxMesa )						\
   do {									\
      char __ret = 0;							\
									\
      DEBUG_CHECK_LOCK();						\
      DRM_CAS( fxMesa->driHwLock, fxMesa->hHWContext,			\
	      DRM_LOCK_HELD | fxMesa->hHWContext, __ret );		\
      if ( __ret ) {							\
	 tdfxGetLock( fxMesa );						\
      }									\
      DEBUG_LOCK();							\
   } while (0)

/* Unlock the hardware using the global current context */
#define UNLOCK_HARDWARE( fxMesa )					\
  do {									\
    DRM_UNLOCK( fxMesa->driFd, fxMesa->driHwLock, fxMesa->hHWContext );	\
    DEBUG_RESET();							\
  } while (0)

#define BEGIN_BOARD_LOCK(fxMesa) LOCK_HARDWARE(fxMesa)
#define END_BOARD_LOCK(fxMesa) UNLOCK_HARDWARE(fxMesa)

/*
  This pair of macros makes a loop over the drawing operations
  so it is not self contained and doesn't have the nice single
  statement semantics of most macros
*/
#if 0
#define BEGIN_CLIP_LOOP(fxMesa)					\
  do {								\
    __DRIdrawablePrivate *dPriv = fxMesa->driDrawable;		\
    int _nc;							\
    LOCK_HARDWARE( fxMesa );					\
    _nc = dPriv->numClipRects;					\
    while ( _nc-- ) {						\
      if ( fxMesa->needClip ) {					\
        fxMesa->clipMinX = dPriv->pClipRects[_nc].x1;		\
        fxMesa->clipMaxX = dPriv->pClipRects[_nc].x2;		\
        fxMesa->clipMinY = dPriv->pClipRects[_nc].y1;		\
        fxMesa->clipMaxY = dPriv->pClipRects[_nc].y2;		\
        tdfxEmitScissorLocked( fxMesa );			\
      }

#define END_CLIP_LOOP( fxMesa )					\
    }								\
    UNLOCK_HARDWARE( fxMesa );					\
  } while (0)

#else

#define BEGIN_CLIP_LOOP(fxMesa)					\
  do {								\
    LOCK_HARDWARE( fxMesa );					\

#define END_CLIP_LOOP( fxMesa )					\
    UNLOCK_HARDWARE( fxMesa );					\
  } while (0)
#endif

#endif /* GLX_DIRECT_RENDERING */

#endif /* __TDFX_LOCK_H__ */
