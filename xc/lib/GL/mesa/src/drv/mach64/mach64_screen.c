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

#include "mach64_dri.h"
#include "mach64_context.h"
#include "mach64_ioctl.h"
#include "mach64_pipeline.h"
#include "mach64_tris.h"
#include "mach64_vb.h"


/* Create the device specific screen private data struct.
 */
mach64ScreenPrivate *mach64CreateScreen( __DRIscreenPrivate *sPriv )
{
   mach64ScreenPrivate *mach64Screen;
   ATIDRIPtr serverInfo = (ATIDRIPtr)sPriv->pDevPriv;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI ) 
      fprintf( stderr, "mach64CreateScreen\n" );

   /* Check the DRI version */
   {
      int major, minor, patch;
      if ( XF86DRIQueryVersion( sPriv->display, &major, &minor, &patch ) ) {
         if ( major != 4 || minor != 0 || patch < 0 ) {
            char msg[128];
            sprintf( msg, "ATI DRI driver expected DRI version 4.0.x but got version %d.%d.%d", major, minor, patch );
            __driMesaMessage( msg );
            return GL_FALSE;
         }
      }
   }

   /* Check that the DDX driver version is compatible */
#if 0
   if ( sPriv->ddxMajor != 6 ||
	sPriv->ddxMinor != 4 ||
	sPriv->ddxPatch < 0 ) {
      char msg[128];
      sprintf( msg, "ATI DRI driver expected DDX driver version 6.3.x but got version %d.%d.%d", sPriv->ddxMajor, sPriv->ddxMinor, sPriv->ddxPatch );
      __driMesaMessage( msg );
      return GL_FALSE;
   }
#endif

   /* Check that the DRM driver version is compatible */
   if ( sPriv->drmMajor != 1 ||
	sPriv->drmMinor != 0 ||
	sPriv->drmPatch < 0 ) {
      char msg[128];
      sprintf( msg, "ATI DRI driver expected DRM driver version 2.0.x but got version %d.%d.%d", sPriv->drmMajor, sPriv->drmMinor, sPriv->drmPatch );
      __driMesaMessage( msg );
      return GL_FALSE;
   }

   /* Allocate the private area */
   mach64Screen = (mach64ScreenPrivate *) Xmalloc( sizeof(*mach64Screen) );
   if ( !mach64Screen ) {
      __driMesaMessage( "Xmalloc error\n" );
      return NULL;
   }

   mach64Screen->sPriv = sPriv;
   sPriv->private = (void *)mach64Screen;

   mach64Screen->chipset	= serverInfo->chipset;
   mach64Screen->width		= serverInfo->width;
   mach64Screen->height		= serverInfo->height;
   mach64Screen->mem		= serverInfo->mem;
   mach64Screen->cpp		= serverInfo->cpp;

   mach64Screen->frontOffset	= serverInfo->frontOffset;
   mach64Screen->frontPitch	= serverInfo->frontPitch;
   mach64Screen->backOffset	= serverInfo->backOffset;
   mach64Screen->backPitch	= serverInfo->backPitch;
   mach64Screen->depthOffset	= serverInfo->depthOffset;
   mach64Screen->depthPitch	= serverInfo->depthPitch;

   mach64Screen->textureOffset[MACH64_CARD_HEAP] = serverInfo->textureOffset;
   mach64Screen->textureSize[MACH64_CARD_HEAP] = serverInfo->textureSize;
   mach64Screen->logTextureGranularity[MACH64_CARD_HEAP] =
      serverInfo->logTextureGranularity;

#if 0
   if ( 1 ) {
      mach64Screen->textureOffset[MACH64_AGP_HEAP] = 0;
      mach64Screen->textureSize[MACH64_AGP_HEAP] = 0;
      mach64Screen->logTextureGranularity[MACH64_AGP_HEAP] = 0;
      mach64Screen->numTextureHeaps = MACH64_NR_TEX_HEAPS - 1;
   }
#endif
   mach64Screen->numTextureHeaps = 1;

   mach64Screen->mmio.handle = serverInfo->regs;
   mach64Screen->mmio.size   = serverInfo->regsSize;
   if ( drmMap( sPriv->fd,
		mach64Screen->mmio.handle,
		mach64Screen->mmio.size,
		(drmAddressPtr)&mach64Screen->mmio.map ) != 0 ) {
      Xfree( mach64Screen );
      sPriv->private = NULL;
      __driMesaMessage( "drmMap error\n" );
      return NULL;
   }

   mach64Screen->buffers = drmMapBufs( sPriv->fd );
   if ( !mach64Screen->buffers ) {
      drmUnmap( (drmAddress)mach64Screen->mmio.map,
		mach64Screen->mmio.size );
      Xfree( mach64Screen );
      __driMesaMessage( "drmMapBufs error\n" );
      return NULL;
   }

   mach64DDSetupInit();
   mach64DDTriangleFuncsInit();
#if 0
   mach64DDFastPathInit();
#endif

   return mach64Screen;
}

/* Destroy the device specific screen private data struct.
 */
void mach64DestroyScreen( __DRIscreenPrivate *sPriv )
{
   mach64ScreenPrivate *mach64Screen = (mach64ScreenPrivate *) sPriv->private;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_DRI ) 
      fprintf( stderr, "mach64DestroyScreen\n" );

   drmUnmapBufs( mach64Screen->buffers );
   drmUnmap( (drmAddress)mach64Screen->mmio.map, mach64Screen->mmio.size );

   Xfree( mach64Screen );
   sPriv->private = NULL;
}
