/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 Gareth Hughes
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
 * GARETH HUGHES BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */
/* $XFree86$ */

/*
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *
 */

#include <stdlib.h>

#include "mach64_context.h"
#include "mach64_dd.h"
#include "mach64_ioctl.h"
#include "mach64_span.h"
#include "mach64_state.h"
#include "mach64_tex.h"
#include "mach64_vb.h"
#include "mach64_pipeline.h"

#include "context.h"
#include "mem.h"
#include "simple_list.h"

#ifndef MACH64_DEBUG
int MACH64_DEBUG = (0
/*		    | DEBUG_ALWAYS_SYNC */
/*		    | DEBUG_VERBOSE_API */
/*		    | DEBUG_VERBOSE_MSG */
/*		    | DEBUG_VERBOSE_LRU */
/*		    | DEBUG_VERBOSE_DRI */
/*		    | DEBUG_VERBOSE_IOCTL */
/*		    | DEBUG_VERBOSE_2D */
   );
#endif

/* Create the device specific context */
GLboolean mach64CreateContext( Display *dpy, GLvisual *glVisual,
			       __DRIcontextPrivate *driContextPriv )
{
   GLcontext *ctx;
   mach64ContextPtr mmesa;
   __DRIscreenPrivate *sPriv = driContextPriv->driScreenPriv;
   mach64ScreenPrivate *mach64Screen = (mach64ScreenPrivate *)sPriv->private;
   int i;

   mmesa = (mach64ContextPtr) CALLOC( sizeof(*mmesa) );
   if ( !mmesa ) return GL_FALSE;

   ctx = driContextPriv->mesaContext;

   mmesa->glCtx = ctx;
   mmesa->display = dpy;

   mmesa->mach64Screen = mach64Screen;
   mmesa->driContext = driContextPriv;
   mmesa->driScreen = sPriv;
   mmesa->driDrawable = NULL;

   mmesa->hHWContext = driContextPriv->hHWContext;
   mmesa->driFd = sPriv->fd;
   mmesa->driHwLock = &sPriv->pSAREA->lock;


   mmesa->sarea = (ATISAREAPrivPtr)((char *)sPriv->pSAREA +
				    sizeof(XF86DRISAREARec));

   mmesa->CurrentTexObj[0] = NULL;
   mmesa->CurrentTexObj[1] = NULL;
   make_empty_list( &mmesa->SwappedOut );
   for ( i = 0 ; i < mach64Screen->numTextureHeaps ; i++ ) {
      make_empty_list( &mmesa->TexObjList[i] );
      mmesa->texHeap[i] = mmInit( 0, mach64Screen->textureSize[i] );
      mmesa->texAge[i] = -1;
   }
   mmesa->lastTexHeap = mach64Screen->numTextureHeaps;

   mmesa->RenderIndex = -1;		/* Impossible value */
   mmesa->new_state = MACH64_NEW_ALL;
   mmesa->dirty = MACH64_UPLOAD_ALL;

   ctx->DriverCtx = (void *)mmesa;

   mach64DDInitExtensions( ctx );

   mach64DDInitDriverFuncs( ctx );
   mach64DDInitIoctlFuncs( ctx );
   mach64DDInitStateFuncs( ctx );
   mach64DDInitSpanFuncs( ctx );
   mach64DDInitTextureFuncs( ctx );

   ctx->Driver.TriangleCaps = (DD_TRI_CULL |
			       DD_TRI_LIGHT_TWOSIDE |
			       DD_TRI_OFFSET);

   /* Ask Mesa to clip fog coordinates for us
    */
   ctx->TriangleCaps |= DD_CLIP_FOG_COORD;

   /* Reset Mesa's current 2D texture pointers to the driver's textures
    */
   ctx->Shared->DefaultD[2][0].DriverData = NULL;
   ctx->Shared->DefaultD[2][1].DriverData = NULL;

   if ( mach64Screen->textureSize[0] < 1*1024*1024 ) {
      ctx->Const.MaxTextureSize = 1 << 8;
   } else if ( mach64Screen->textureSize[0] < 4*1024*1024 ) {
      ctx->Const.MaxTextureSize = 1 << 9;
   } else {
      ctx->Const.MaxTextureSize = 1 << 10;
   }
   ctx->Const.MaxTextureLevels = 1;
   ctx->Const.MaxTextureUnits = 2;

   /* If Mesa has current a vertex buffer, make sure the driver's VB
    * data is up to date.
    */
   if ( ctx->VB )
      mach64DDRegisterVB( ctx->VB );

   /* Register our pipeline stages.
    */
   if ( ctx->NrPipelineStages ) {
      ctx->NrPipelineStages =
	 mach64DDRegisterPipelineStages( ctx->PipelineStage,
					 ctx->PipelineStage,
					 ctx->NrPipelineStages );
   }

   mach64DDInitState( mmesa );

   driContextPriv->driverPrivate = (void *)mmesa;

   return GL_TRUE;
}

/* Destroy the device specific context.
 */
void mach64DestroyContext( mach64ContextPtr mmesa )
{
   if ( mmesa ) {
      FREE( mmesa );
   }
}
