/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "dri_glide.h"

#include "tdfx_context.h"
#include "tdfx_lock.h"
#include "tdfx_texman.h"


void tdfxGetLock( tdfxContextPtr fxMesa )
{
    __DRIcontextPrivate *cPriv = fxMesa->driContext;
    __DRIdrawablePrivate *dPriv = cPriv->driDrawablePriv;
    __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
    TDFXSAREAPriv *saPriv = (TDFXSAREAPriv *) (((char *) sPriv->pSAREA) +
                                               sizeof(XF86DRISAREARec));
    int stamp = dPriv->lastStamp;

    drmGetLock( fxMesa->driFd, fxMesa->hHWContext, 0 );

    /* This macro will update dPriv's cliprects if needed */
    XMESA_VALIDATE_DRAWABLE_INFO( cPriv->display, sPriv, dPriv );

    if ( saPriv->fifoOwner != fxMesa->hHWContext ) {
        grDRIImportFifo( saPriv->fifoPtr, saPriv->fifoRead );
    }

    if ( saPriv->ctxOwner != fxMesa->hHWContext ) {
        /* This sequence looks a little odd. Glide mirrors the state, and
	 * when you get the state you are forcing the mirror to be up to
	 * date, and then getting a copy from the mirror. You can then force
	 * that state onto the hardware when you set the state.
	 */
        void *state;
        state = malloc( FX_grGetInteger_NoLock( FX_GLIDE_STATE_SIZE ) );
        FX_grGlideGetState_NoLock( state );
        FX_grGlideSetState_NoLock( state );
        free( state );
    }

#if 0
    if ( saPriv->texOwner != fxMesa->hHWContext ) {
        tdfxTMRestoreTextures_NoLock( fxMesa );
    }
#endif

    if ( *dPriv->pStamp != stamp || saPriv->ctxOwner != fxMesa->hHWContext ) {
       tdfxUpdateWindowLocked( fxMesa );
    }

    DEBUG_LOCK();
}
