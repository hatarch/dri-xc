/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
               VA Linux Systems Inc., Fremont, California.

All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <martin@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include <stdlib.h>

#include "radeon_context.h"
#include "radeon_ioctl.h"
#include "radeon_dd.h"
#include "radeon_state.h"
#include "radeon_span.h"
#include "radeon_tex.h"
#include "radeon_vb.h"
#include "radeon_pipeline.h"

#include "context.h"
#include "simple_list.h"
#include "mem.h"

/* Create the device specific context */
GLboolean radeonCreateContext(Display *dpy, GLvisual *glVisual,
			      __DRIcontextPrivate *driContextPriv)
{
    radeonContextPtr    radeon_ctx;
    radeonScreenPtr     radeon_scrn;
    GLcontext          *ctx    = driContextPriv->mesaContext;
    int                 i;
    char               *v;
    __DRIscreenPrivate *sPriv = driContextPriv->driScreenPriv;

    radeon_ctx = (radeonContextPtr)Xcalloc(1, sizeof(*radeon_ctx));
    if (!radeon_ctx) return GL_FALSE;

    /* Initialize radeonContext */
    radeon_ctx->glCtx       = ctx;
    radeon_ctx->display     = dpy;

    radeon_ctx->driContext  = driContextPriv;
    radeon_ctx->driScreen   = sPriv;
    radeon_ctx->driDrawable = NULL; /* Set by XMesaMakeCurrent */

    radeon_ctx->hHWContext  = driContextPriv->hHWContext;
    radeon_ctx->driFd       = sPriv->fd;
    radeon_ctx->driHwLock   = &sPriv->pSAREA->lock;

    radeon_scrn = radeon_ctx->radeonScreen = (radeonScreenPtr)(sPriv->private);

    radeon_ctx->sarea = (RADEONSAREAPriv *)((char *)sPriv->pSAREA +
					    sizeof(XF86DRISAREARec));

    radeon_ctx->CurrentTexObj[0] = NULL;
    radeon_ctx->CurrentTexObj[1] = NULL;
    make_empty_list(&radeon_ctx->SwappedOut);
    for (i = 0; i < radeon_scrn->NRTexHeaps; i++) {
	make_empty_list(&radeon_ctx->TexObjList[i]);
	radeon_ctx->texHeap[i] = mmInit(0, radeon_scrn->texSize[i]);
	radeon_ctx->lastTexAge[i] = -1;
    }
    radeon_ctx->lastTexHeap = radeon_scrn->NRTexHeaps;

    radeon_ctx->BufferSize  = glVisual->DepthBits;
    radeon_ctx->DepthSize   = glVisual->DepthBits;
    radeon_ctx->StencilSize = glVisual->StencilBits;

    radeon_ctx->useFastPath = GL_FALSE;
    radeon_ctx->lod_bias = 0x3f;

    radeon_ctx->num_verts = 0;
    radeon_ctx->vert_buf = NULL;

    radeon_ctx->BlitRects = (drmRadeonBlitRectPtr)
       MALLOC( RADEON_MAX_BLIT_BUFFERS * sizeof(drmRadeonBlitRectRec) );
    radeon_ctx->BlitBuffers = (drmBufPtr *)
       MALLOC( RADEON_MAX_BLIT_BUFFERS * sizeof(drmBufPtr) );
    radeon_ctx->numBlitBuffers = 0;

    radeon_ctx->CPbuf = (CARD32 *)MALLOC(sizeof(*radeon_ctx->CPbuf) *
					 radeon_scrn->ringEntries);
    radeon_ctx->CPcount = 0;

    if ((v = getenv("LIBGL_CP_TIMEOUT")))
	radeon_ctx->CPtimeout   = strtoul(v, NULL, 10);
    else
	radeon_ctx->CPtimeout   = (RADEON_DEFAULT_TOTAL_CP_TIMEOUT /
				   RADEON_DEFAULT_CP_TIMEOUT);
    if (radeon_ctx->CPtimeout <= 0) radeon_ctx->CPtimeout = 1;

    /* Initialize GLcontext */
    ctx->DriverCtx = (void *)radeon_ctx;

    radeonDDInitExtensions(ctx);

    radeonDDInitDriverFuncs(ctx);
    radeonDDInitIoctlFuncs(ctx);
    radeonDDInitStateFuncs(ctx);
    radeonDDInitSpanFuncs(ctx);
    radeonDDInitTextureFuncs(ctx);

    ctx->Driver.TriangleCaps = (DD_TRI_CULL
				| DD_TRI_LIGHT_TWOSIDE
				| DD_TRI_OFFSET);

    /* Ask Mesa to clip fog coordinates for us
     */
    ctx->TriangleCaps |= DD_CLIP_FOG_COORD;

    /* Reset Mesa's current 2D texture pointers to the driver's textures */
    ctx->Shared->DefaultD[2][0].DriverData = NULL;
    ctx->Shared->DefaultD[2][1].DriverData = NULL;

    /* KW: Set the maximum texture size small enough that we can
     * guarentee that both texture units can bind a maximal texture
     * and have them both in on-card memory at once.  (Kevin or
     * Gareth: Please check these numbers are OK)
     */
    if (radeon_scrn->texSize[0] < 2*1024*1024) {
       ctx->Const.MaxTextureLevels = 9;
       ctx->Const.MaxTextureSize = 1 << 8;
    } else if (radeon_scrn->texSize[0] < 8*1024*1024) {
       ctx->Const.MaxTextureLevels = 10;
       ctx->Const.MaxTextureSize = 1 << 9;
    } else {
       ctx->Const.MaxTextureLevels = 11;
       ctx->Const.MaxTextureSize = 1 << 10;
    }

    ctx->Const.MaxTextureUnits = 2;

#if ENABLE_PERF_BOXES
    if (getenv("LIBGL_PERFORMANCE_BOXES"))
	radeon_ctx->boxes = 1;
    else
	radeon_ctx->boxes = 0;
#endif

    /* If Mesa has current a vertex buffer, make sure the driver's VB
       data is up to date */
    if (ctx->VB) radeonDDRegisterVB(ctx->VB);

    /* Register the fast path */
    if (ctx->NrPipelineStages)
	ctx->NrPipelineStages =
	    radeonDDRegisterPipelineStages(ctx->PipelineStage,
					   ctx->PipelineStage,
					   ctx->NrPipelineStages);

    radeonDDInitState(radeon_ctx);

    driContextPriv->driverPrivate = (void *)radeon_ctx;

    return GL_TRUE;
}

/* Destroy the device specific context */
void radeonDestroyContext(radeonContextPtr radeon_ctx)
{
    if (radeon_ctx) {
	radeonTexObjPtr t, next_t;
	int           i;

	FREE( radeon_ctx->BlitRects );
	FREE( radeon_ctx->BlitBuffers );
	FREE( radeon_ctx->CPbuf );

	for (i = 0; i < radeon_ctx->radeonScreen->NRTexHeaps; i++) {
	    foreach_s (t, next_t, &radeon_ctx->TexObjList[i])
		radeonDestroyTexObj(radeon_ctx, t);
	}

	foreach_s (t, next_t, &radeon_ctx->SwappedOut)
	    radeonDestroyTexObj(radeon_ctx, t);

	Xfree(radeon_ctx);
    }

#if 0
    glx_fini_prof();
#endif
}

/* Load the device specific context into the hardware.  The actual
   setting of the hardware state is done in the radeonUpdateHWState(). */
radeonContextPtr radeonMakeCurrent(radeonContextPtr oldCtx,
				   radeonContextPtr newCtx,
				   __DRIdrawablePrivate *dPriv)
{
    if (oldCtx) {
	if (!RADEONCP_USE_RING_BUFFER(newCtx->radeonScreen->CPMode))
	    newCtx->dirty |= RADEON_REQUIRE_QUIESCENCE;
	if (oldCtx != newCtx) {
	    newCtx->new_state |= RADEON_NEW_CONTEXT;
	    newCtx->dirty = RADEON_UPLOAD_ALL;
	}
	if (oldCtx->driDrawable != dPriv) {
	    newCtx->new_state |= RADEON_NEW_WINDOW;
	}
    } else {
	newCtx->new_state |= RADEON_NEW_CONTEXT;
	newCtx->dirty = RADEON_UPLOAD_ALL;
    }

    newCtx->driDrawable = dPriv;

    return newCtx;
}
