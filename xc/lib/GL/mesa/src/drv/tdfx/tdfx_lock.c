/* $XFree86$ */
/*
 * Copyright 2000 VA Linux Systems Inc., Fremont, California.
 *
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * VA LINUX SYSTEMS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
 * OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 *
 * Original rewrite:
 *    Gareth Hughes <gareth@valinux.com>, 29 Sep - 1 Oct 2000
 *
 * Authors:
 *    Gareth Hughes <gareth@valinux.com>
 */

#include "dri_glide.h"

#include "tdfx_context.h"
#include "tdfx_lock.h"
#include "tdfx_state.h"
#include "tdfx_render.h"
#include "tdfx_texman.h"
#include "tdfx_tris.h"

#ifdef DEBUG_LOCKING
char *prevLockFile = 0;
int prevLockLine = 0;
#endif


void tdfxGetLock( tdfxContextPtr tmesa )
{
    __DRIcontextPrivate *cPriv = tmesa->dri.context;
    __DRIdrawablePrivate *dPriv = cPriv->driDrawablePriv;
    __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
    TDFXSAREAPrivPtr saPriv = (TDFXSAREAPrivPtr)
       (((char *) sPriv->pSAREA) + tmesa->tdfxScreen->sarea_priv_offset);
    int stamp = dPriv->lastStamp;

    drmGetLock( tmesa->dri.fd, tmesa->dri.hwContext, 0 );

    /* This macro will update dPriv's cliprects if needed */
    DRI_VALIDATE_DRAWABLE_INFO( cPriv->display, sPriv, dPriv );

    if ( saPriv->fifoOwner != tmesa->dri.hwContext ) {
        grDRIImportFifo( saPriv->fifoPtr, saPriv->fifoRead );
    }

    if ( saPriv->ctxOwner != tmesa->dri.hwContext ) {
        /* This sequence looks a little odd. Glide mirrors the state, and
	 * when you get the state you are forcing the mirror to be up to
	 * date, and then getting a copy from the mirror. You can then force
	 * that state onto the hardware when you set the state.
	 */
        void *state;
        state = MALLOC( tdfxGlideGetInteger( GR_GLIDE_STATE_SIZE ) );
	if ( !state ) {
	   /* FIXME: This is evil... */
	}
        grGlideGetState( state );
        grGlideSetState( state );
        FREE( state );
    }

#if 0
    if ( saPriv->texOwner != tmesa->hHWContext ) {
        tdfxTMRestoreTextures_NoLock( tmesa );
    }
#endif

    if ( *dPriv->pStamp != stamp ||
	 saPriv->ctxOwner != tmesa->dri.hwContext ) {
       tdfxUpdateClipping( tmesa->glCtx );
       tdfxUploadClipping( tmesa );
    }

    DEBUG_LOCK();
}
