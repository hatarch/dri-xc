/* $XFree86$ */ /* -*- mode: c; c-basic-offset: 3 -*- */
/*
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

/*
 * Authors:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

/* Driver data structures */
#include "ati.h"
#include "atibus.h"
#include "atidri.h"
#include "atiregs.h"
#include "atistruct.h"
#include "ativersion.h"

#include "atimach64io.h"
#include "mach64_dri.h"
#include "mach64_sarea.h"

/* X and server generic header files */
#include "xf86.h"
#include "windowstr.h"

/* GLX/DRI/DRM definitions */
#define _XF86DRI_SERVER_
#include "GL/glxtokens.h"
#include "sarea.h"

static char ATIKernelDriverName[] = "mach64";
static char ATIClientDriverName[] = "mach64";

/* Initialize the visual configs that are supported by the hardware.
 * These are combined with the visual configs that the indirect
 * rendering core supports, and the intersection is exported to the
 * client.
 */
static Bool ATIInitVisualConfigs( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   int numConfigs = 0;
   __GLXvisualConfig *pConfigs = NULL;
   ATIConfigPrivPtr pATIConfigs = NULL;
   ATIConfigPrivPtr *pATIConfigPtrs = NULL;
   int i, accum, stencil;

   switch ( pATI->bitsPerPixel ) {
   case 8:  /* 8bpp mode is not support */
   case 15: /* FIXME */
   case 24: /* FIXME */
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[dri] ATIInitVisualConfigs failed (%d bpp not supported).  "
		 "Disabling DRI.\n", pATI->bitsPerPixel);
      return FALSE;

#define ATI_USE_ACCUM   1
#define ATI_USE_STENCIL 1

   case 16:

      if ( pATI->depth != 16) {
	 xf86DrvMsg(pScreen->myNum, X_ERROR,
		    "[dri] ATIInitVisualConfigs failed (depth %d at 16 bpp not supported).  "
		     "Disabling DRI.\n", pATI->depth);
	 return FALSE;
      }

      numConfigs = 1;
      if ( ATI_USE_ACCUM )   numConfigs *= 2;
      if ( ATI_USE_STENCIL ) numConfigs *= 2;

      pConfigs = (__GLXvisualConfig*)
	 xnfcalloc( sizeof(__GLXvisualConfig), numConfigs );
      if ( !pConfigs ) {
	 return FALSE;
      }
      pATIConfigs = (ATIConfigPrivPtr)
	 xnfcalloc( sizeof(ATIConfigPrivRec), numConfigs );
      if ( !pATIConfigs ) {
	 xfree( pConfigs );
	 return FALSE;
      }
      pATIConfigPtrs = (ATIConfigPrivPtr*)
	 xnfcalloc( sizeof(ATIConfigPrivPtr), numConfigs );
      if ( !pATIConfigPtrs ) {
	 xfree( pConfigs );
	 xfree( pATIConfigs );
	 return FALSE;
      }

      i = 0;
      for ( accum = 0 ; accum <= ATI_USE_ACCUM ; accum++ ) {
	 for ( stencil = 0 ; stencil <= ATI_USE_STENCIL ; stencil++ ) {
	    pATIConfigPtrs[i] = &pATIConfigs[i];

	    pConfigs[i].vid			= -1;
	    pConfigs[i].class			= -1;
	    pConfigs[i].rgba			= TRUE;
	    pConfigs[i].redSize			= 5;
	    pConfigs[i].greenSize		= 6;
	    pConfigs[i].blueSize		= 5;
	    pConfigs[i].alphaSize		= 0;
	    pConfigs[i].redMask			= 0x0000F800;
	    pConfigs[i].greenMask		= 0x000007E0;
	    pConfigs[i].blueMask		= 0x0000001F;
	    pConfigs[i].alphaMask		= 0x00000000;
	    if ( accum ) {	/* Simulated in software */
	       pConfigs[i].accumRedSize		= 16;
	       pConfigs[i].accumGreenSize	= 16;
	       pConfigs[i].accumBlueSize	= 16;
	       pConfigs[i].accumAlphaSize	= 0;
	    } else {
	       pConfigs[i].accumRedSize	        = 0;
	       pConfigs[i].accumGreenSize	= 0;
	       pConfigs[i].accumBlueSize	= 0;
	       pConfigs[i].accumAlphaSize	= 0;
	    }
	    pConfigs[i].doubleBuffer		= TRUE;
	    pConfigs[i].stereo			= FALSE;
	    pConfigs[i].bufferSize		= 16;
	    pConfigs[i].depthSize		= 16;
	    if ( stencil ) {	/* Simulated in software */
	       pConfigs[i].stencilSize		= 8;
	    } else {
	       pConfigs[i].stencilSize		= 0;
	    }
	    pConfigs[i].auxBuffers		= 0;
	    pConfigs[i].level			= 0;
	    if ( accum || stencil ) {
	       pConfigs[i].visualRating		= GLX_SLOW_VISUAL_EXT;
	    } else {
	       pConfigs[i].visualRating		= GLX_NONE_EXT;
	    }
	    pConfigs[i].transparentPixel	= GLX_NONE;
	    pConfigs[i].transparentRed		= 0;
	    pConfigs[i].transparentGreen	= 0;
	    pConfigs[i].transparentBlue	        = 0;
	    pConfigs[i].transparentAlpha	= 0;
	    pConfigs[i].transparentIndex	= 0;
	    i++;
	 }
      }
      break;

   case 32:
      numConfigs = 1;
      if ( ATI_USE_ACCUM )   numConfigs *= 2;
      if ( ATI_USE_STENCIL ) numConfigs *= 2;

      pConfigs = (__GLXvisualConfig*)
	 xnfcalloc( sizeof(__GLXvisualConfig), numConfigs );
      if ( !pConfigs ) {
	 return FALSE;
      }
      pATIConfigs = (ATIConfigPrivPtr)
	 xnfcalloc( sizeof(ATIConfigPrivRec), numConfigs );
      if ( !pATIConfigs ) {
	 xfree( pConfigs );
	 return FALSE;
      }
      pATIConfigPtrs = (ATIConfigPrivPtr*)
	 xnfcalloc( sizeof(ATIConfigPrivPtr), numConfigs );
      if ( !pATIConfigPtrs ) {
	 xfree( pConfigs );
	 xfree( pATIConfigs );
	 return FALSE;
      }

      i = 0;
      for ( accum = 0 ; accum <= ATI_USE_ACCUM ; accum++ ) {
	 for ( stencil = 0 ; stencil <= ATI_USE_STENCIL ; stencil++ ) {
	    pATIConfigPtrs[i] = &pATIConfigs[i];

	    pConfigs[i].vid			= -1;
	    pConfigs[i].class			= -1;
	    pConfigs[i].rgba			= TRUE;
	    pConfigs[i].redSize			= 8;
	    pConfigs[i].greenSize		= 8;
	    pConfigs[i].blueSize		= 8;
	    pConfigs[i].alphaSize		= 8;
	    pConfigs[i].redMask			= 0x00FF0000;
	    pConfigs[i].greenMask		= 0x0000FF00;
	    pConfigs[i].blueMask		= 0x000000FF;
	    pConfigs[i].alphaMask		= 0xFF000000;
	    if ( accum ) {	/* Simulated in software */
	       pConfigs[i].accumRedSize		= 16;
	       pConfigs[i].accumGreenSize	= 16;
	       pConfigs[i].accumBlueSize	= 16;
	       pConfigs[i].accumAlphaSize	= 16;
	    } else {
	       pConfigs[i].accumRedSize		= 0;
	       pConfigs[i].accumGreenSize	= 0;
	       pConfigs[i].accumBlueSize	= 0;
	       pConfigs[i].accumAlphaSize	= 0;
	    }
	    pConfigs[i].doubleBuffer		= TRUE;
	    pConfigs[i].stereo			= FALSE;
	    pConfigs[i].bufferSize		= 16;
	    if ( stencil ) {	/* Simulated in software */
	       pConfigs[i].depthSize		= 16;
	       pConfigs[i].stencilSize		= 8;
	    } else {
	       pConfigs[i].depthSize		= 16;
	       pConfigs[i].stencilSize		= 0;
	    }
	    pConfigs[i].auxBuffers		= 0;
	    pConfigs[i].level			= 0;
	    if ( accum || stencil ) {
	       pConfigs[i].visualRating		= GLX_SLOW_VISUAL_EXT;
	    } else {
	       pConfigs[i].visualRating		= GLX_NONE_EXT;
	    }
	    pConfigs[i].transparentPixel	= GLX_NONE;
	    pConfigs[i].transparentRed		= 0;
	    pConfigs[i].transparentGreen	= 0;
	    pConfigs[i].transparentBlue		= 0;
	    pConfigs[i].transparentAlpha	= 0;
	    pConfigs[i].transparentIndex	= 0;
	    i++;
	 }
      }
      break;
   }

   pATI->numVisualConfigs = numConfigs;
   pATI->pVisualConfigs = pConfigs;
   pATI->pVisualConfigsPriv = pATIConfigs;
   GlxSetVisualConfigs( numConfigs, pConfigs, (void**)pATIConfigPtrs );
   return TRUE;
}

/* Create the ATI-specific context information */
static Bool ATICreateContext( ScreenPtr pScreen, VisualPtr visual,
			      drmContext hwContext, void *pVisualConfigPriv,
			      DRIContextType contextStore )
{
   /* Nothing yet */
   return TRUE;
}

/* Destroy the ATI-specific context information */
static void ATIDestroyContext( ScreenPtr pScreen, drmContext hwContext,
			       DRIContextType contextStore )
{
   /* Nothing yet */
}

/* Called when the X server is woken up to allow the last client's
 * context to be saved and the X server's context to be loaded.  This is
 * not necessary for the Rage Pro since the client detects when it's
 * context is not currently loaded and then load's it itself.  Since the
 * registers to start and stop the CCE are privileged, only the X server
 * can start/stop the engine.
 */
static void ATIEnterServer( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);

   if ( pATI->pXAAInfo ) pATI->pXAAInfo->NeedToSync = TRUE;
}

/* Called when the X server goes to sleep to allow the X server's
 * context to be saved and the last client's context to be loaded.  This
 * is not necessary for the Rage Pro since the client detects when it's
 * context is not currently loaded and then load's it itself.  Since the
 * registers to start and stop the CCE are privileged, only the X server
 * can start/stop the engine.
 */
static void ATILeaveServer( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);

   /* FIXME: Fill this in... */
}

/* Contexts can be swapped by the X server if necessary.  This callback
 * is currently only used to perform any functions necessary when
 * entering or leaving the X server, and in the future might not be
 * necessary.
 */
static void ATIDRISwapContext( ScreenPtr pScreen,
			       DRISyncType syncType,
			       DRIContextType oldContextType,
			       void *oldContext,
			       DRIContextType newContextType,
			       void *newContext )
{
   if ( ( syncType == DRI_3D_SYNC ) && ( oldContextType == DRI_2D_CONTEXT ) &&
	( newContextType == DRI_2D_CONTEXT ) ) {
      /* Entering from Wakeup */
      ATIEnterServer( pScreen );
   }
   if ( ( syncType == DRI_2D_SYNC ) && ( oldContextType == DRI_NO_CONTEXT ) &&
	( newContextType == DRI_2D_CONTEXT ) ) {
      /* Exiting from Block Handler */
      ATILeaveServer( pScreen );
   }
}

/* Initialize the state of the back and depth buffers. */
static void ATIDRIInitBuffers( WindowPtr pWin, RegionPtr prgn, CARD32 indx )
{
#if 0
   /* FIXME: This routine needs to have acceleration turned on */
   ScreenPtr   pScreen = pWin->drawable.pScreen;
   ScrnInfoPtr pScreenInfo   = xf86Screens[pScreen->myNum];
   R128InfoPtr info   = R128PTR(pScreenInfo);
   BoxPtr      pbox;
   int         nbox;
   int         depth;

   /* FIXME: Use accel when CCE 2D code is written */
   if (info->CCE2D) return;

   /* FIXME: This should be based on the __GLXvisualConfig info */
   switch (pScreenInfo->bitsPerPixel) {
   case  8: depth = 0x000000ff; break;
   case 16: depth = 0x0000ffff; break;
   case 24: depth = 0x00ffffff; break;
   case 32: depth = 0xffffffff; break;
   default: depth = 0x00000000; break;
   }

   /* FIXME: Copy XAAPaintWindow() and use REGION_TRANSLATE() */
   /* FIXME: Only initialize the back and depth buffers for contexts
      that request them */

   pbox = REGION_RECTS(prgn);
   nbox = REGION_NUM_RECTS(prgn);

   (*info->accel->SetupForSolidFill)(pScreenInfo, 0, GXcopy, -1);
   for (; nbox; nbox--, pbox++) {
      (*info->accel->SubsequentSolidFillRect)(pScreenInfo,
					      pbox->x1 + info->fbX,
					      pbox->y1 + info->fbY,
					      pbox->x2 - pbox->x1,
					      pbox->y2 - pbox->y1);
      (*info->accel->SubsequentSolidFillRect)(pScreenInfo,
					      pbox->x1 + info->backX,
					      pbox->y1 + info->backY,
					      pbox->x2 - pbox->x1,
					      pbox->y2 - pbox->y1);
   }

   (*info->accel->SetupForSolidFill)(pScreenInfo, depth, GXcopy, -1);
   for (; nbox; nbox--, pbox++)
      (*info->accel->SubsequentSolidFillRect)(pScreenInfo,
					      pbox->x1 + info->depthX,
					      pbox->y1 + info->depthY,
					      pbox->x2 - pbox->x1,
					      pbox->y2 - pbox->y1);

   info->accel->NeedToSync = TRUE;
#endif
}

/* Copy the back and depth buffers when the X server moves a window. */
static void ATIDRIMoveBuffers( WindowPtr pWin, DDXPointRec ptOldOrg,
			       RegionPtr prgnSrc, CARD32 indx )
{
   ScreenPtr pScreen = pWin->drawable.pScreen;
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);

   /* FIXME: This routine needs to have acceleration turned on */
   /* FIXME: Copy XAACopyWindow() and use REGION_TRANSLATE() */
   /* FIXME: Only initialize the back and depth buffers for contexts
    * that request them.
    */
}

/* Initialize the AGP state.  Request memory for use in AGP space, and
 * initialize the Rage Pro registers to point to that memory.
 */
static Bool ATIDRIAgpInit( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   ATIDRIServerInfoPtr pATIDRIServer = pATI->pDRIServerInfo;

   unsigned long mode;
   unsigned int  vendor, device;
   int ret;
   unsigned long cntl;
   int s, l;
   int flags;



   /* FIXME: Make all of these configurable...
    */
   pATIDRIServer->agpSize = 8;
   pATIDRIServer->agpMode = 1;

   pATIDRIServer->bufferSize = MACH64_BUFFER_SIZE * MACH64_BUFFER_COUNT;



   if ( drmAgpAcquire( pATI->drmFD ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_WARNING, "[agp] AGP not available\n" );
      return FALSE;
   }

   mode   = drmAgpGetMode( pATI->drmFD );        /* Default mode */
   vendor = drmAgpVendorId( pATI->drmFD );
   device = drmAgpDeviceId( pATI->drmFD );

   mode &= ~AGP_MODE_MASK;
   switch ( pATIDRIServer->agpMode ) {
   case 2:          mode |= AGP_MODE_2X;
   case 1: default: mode |= AGP_MODE_1X;
   }

   xf86DrvMsg( pScreen->myNum, X_INFO,
	       "[agp] Mode 0x%08lx [AGP 0x%04x/0x%04x; Card 0x%04x/0x%04x]\n",
	       mode, vendor, device,
	       pATI->PCIInfo->vendor,
	       pATI->PCIInfo->chipType );

   if ( drmAgpEnable( pATI->drmFD, mode ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR, "[agp] AGP not enabled\n" );
      drmAgpRelease( pATI->drmFD );
      return FALSE;
   }

   ret = drmAgpAlloc( pATI->drmFD, pATIDRIServer->agpSize*1024*1024,
		      0, NULL, &pATIDRIServer->agpHandle );
   if ( ret < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR, "[agp] Out of memory (%d)\n", ret );
      drmAgpRelease( pATI->drmFD );
      return FALSE;
   }
   xf86DrvMsg( pScreen->myNum, X_INFO,
	       "[agp] %d kB allocated with handle 0x%08x\n",
	       pATIDRIServer->agpSize*1024, pATIDRIServer->agpHandle );

   if ( drmAgpBind( pATI->drmFD, pATIDRIServer->agpHandle, 0 ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR, "[agp] Could not bind\n" );
      drmAgpFree( pATI->drmFD, pATIDRIServer->agpHandle );
      drmAgpRelease( pATI->drmFD );
      return FALSE;
   }







   if ( drmAddMap( pATI->drmFD, 0, pATIDRIServer->bufferSize,
		   DRM_AGP, 0, &pATIDRIServer->bufferHandle ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[agp] Could not add vertex buffers mapping\n" );
      return FALSE;
   }
   xf86DrvMsg( pScreen->myNum, X_INFO,
	       "[agp] vertex buffers handle = 0x%08lx\n",
	       pATIDRIServer->bufferHandle );

   if ( drmMap( pATI->drmFD, pATIDRIServer->bufferHandle,
		pATIDRIServer->bufferSize, &pATIDRIServer->bufferMap ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[agp] Could not map vertex buffers\n" );
      return FALSE;
   }
   xf86DrvMsg( pScreen->myNum, X_INFO,
	       "[agp] Vertex buffers mapped at 0x%08lx\n",
	       (unsigned long)pATIDRIServer->bufferMap );





#if 0
				/* Initialize the CCE ring buffer data */
   pATI->ringStart       = pATI->agpOffset;
   pATI->ringMapSize     = pATI->ringSize*1024*1024 + 4096;
   pATI->ringSizeLog2QW  = R128MinBits(pATI->ringSize*1024*1024/8) - 1;

   pATI->ringReadOffset  = pATI->ringStart + pATI->ringMapSize;
   pATI->ringReadMapSize = 4096;

				/* Reserve space for the vertex buffer */
   pATI->vbStart         = pATI->ringReadOffset + pATI->ringReadMapSize;
   pATI->vbMapSize       = pATI->vbSize*1024*1024;

				/* Reserve space for the indirect buffer */
   pATI->indStart        = pATI->vbStart + pATI->vbMapSize;
   pATI->indMapSize      = pATI->indSize*1024*1024;

				/* Reserve the rest for AGP textures */
   pATI->agpTexStart     = pATI->indStart + pATI->indMapSize;
   s = (pATI->agpSize*1024*1024 - pATI->agpTexStart);
   l = R128MinBits((s-1) / R128_NR_TEX_REGIONS);
   if (l < R128_LOG_TEX_GRANULARITY) l = R128_LOG_TEX_GRANULARITY;
   pATI->agpTexMapSize   = (s >> l) << l;
   pATI->log2AGPTexGran  = l;

   if (pATI->CCESecure) flags = DRM_READ_ONLY;
   else                  flags = 0;

   if (drmAddMap(pATI->drmFD, pATI->ringStart, pATI->ringMapSize,
		 DRM_AGP, flags, &pATI->ringHandle) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not add ring mapping\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] ring handle = 0x%08lx\n", pATI->ringHandle);

   if (drmMap(pATI->drmFD, pATI->ringHandle, pATI->ringMapSize,
	      (drmAddressPtr)&pATI->ring) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR, "[agp] Could not map ring\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] Ring mapped at 0x%08lx\n",
	      (unsigned long)pATI->ring);

   if (drmAddMap(pATI->drmFD, pATI->ringReadOffset, pATI->ringReadMapSize,
		 DRM_AGP, flags, &pATI->ringReadPtrHandle) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not add ring read ptr mapping\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] ring read ptr handle = 0x%08lx\n",
	      pATI->ringReadPtrHandle);

   if (drmMap(pATI->drmFD, pATI->ringReadPtrHandle, pATI->ringReadMapSize,
	      (drmAddressPtr)&pATI->ringReadPtr) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not map ring read ptr\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] Ring read ptr mapped at 0x%08lx\n",
	      (unsigned long)pATI->ringReadPtr);

   if (drmAddMap(pATI->drmFD, pATI->vbStart, pATI->vbMapSize,
		 DRM_AGP, 0, &pATI->vbHandle) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not add vertex buffers mapping\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] vertex buffers handle = 0x%08lx\n", pATI->vbHandle);

   if (drmMap(pATI->drmFD, pATI->vbHandle, pATI->vbMapSize,
	      (drmAddressPtr)&pATI->vb) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not map vertex buffers\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] Vertex buffers mapped at 0x%08lx\n",
	      (unsigned long)pATI->vb);

   if (drmAddMap(pATI->drmFD, pATI->indStart, pATI->indMapSize,
		 DRM_AGP, flags, &pATI->indHandle) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not add indirect buffers mapping\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] indirect buffers handle = 0x%08lx\n", pATI->indHandle);

   if (drmMap(pATI->drmFD, pATI->indHandle, pATI->indMapSize,
	      (drmAddressPtr)&pATI->ind) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not map indirect buffers\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] Indirect buffers mapped at 0x%08lx\n",
	      (unsigned long)pATI->ind);

   if (drmAddMap(pATI->drmFD, pATI->agpTexStart, pATI->agpTexMapSize,
		 DRM_AGP, 0, &pATI->agpTexHandle) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not add AGP texture map mapping\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] AGP texture map handle = 0x%08lx\n",
	      pATI->agpTexHandle);

   if (drmMap(pATI->drmFD, pATI->agpTexHandle, pATI->agpTexMapSize,
	      (drmAddressPtr)&pATI->agpTex) < 0) {
      xf86DrvMsg(pScreen->myNum, X_ERROR,
		 "[agp] Could not map AGP texture map\n");
      return FALSE;
   }
   xf86DrvMsg(pScreen->myNum, X_INFO,
	      "[agp] AGP Texture map mapped at 0x%08lx\n",
	      (unsigned long)pATI->agpTex);

   /* Initialize Mach64's AGP registers */
   cntl  = inm( AGP_CNTL );
   cntl &= ~AGP_APER_SIZE_MASK;
   switch ( pATIDRIServer->agpSize ) {
   case 256: cntl |= AGP_APER_SIZE_256MB; break;
   case 128: cntl |= AGP_APER_SIZE_128MB; break;
   case  64: cntl |= AGP_APER_SIZE_64MB;  break;
   case  32: cntl |= AGP_APER_SIZE_32MB;  break;
   case  16: cntl |= AGP_APER_SIZE_16MB;  break;
   case   8: cntl |= AGP_APER_SIZE_8MB;   break;
   case   4: cntl |= AGP_APER_SIZE_4MB;   break;
   default:
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[agp] Illegal aperture size %d kB\n",
		  pATIDRIServer->agpSize*1024 );
      return FALSE;
   }

   /* Vertex buffers start at AGP offset 0 */
   outm( AGP_BASE, pATIDRIServer->bufferHandle );
   outm( AGP_CNTL, cntl );

#endif

   /* Enable bus mastering in PCI config space */
   xf86EnablePciBusMaster( pATI->PCIInfo, TRUE );

   return TRUE;
}

static Bool ATIDRIPciInit( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   ATIDRIServerInfoPtr pATIDRIServer = pATI->pDRIServerInfo;

   int ret;
   
   ret = drmScatterGatherAlloc( pATI->drmFD, pATIDRIServer->agpSize*1024*1024, 
	                        &pATIDRIServer->pciHandle );
   if ( ret < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR, "[pci] Out of memory (%d)\n", ret );
      return FALSE;
   }
   xf86DrvMsg( pScreen->myNum, X_INFO, 
	       "[pci] %d kB allocated with handle 0x%08x\n",
	       pATIDRIServer->agpSize*1024, pATIDRIServer->pciHandle );
  


   
   if ( drmAddMap( pATI->drmFD, 0, pATIDRIServer->bufferSize,
		   DRM_SCATTER_GATHER, 0, &pATIDRIServer->bufferHandle ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[pci] Could not add vertex buffers mapping\n" );
      return FALSE;
   }
   xf86DrvMsg( pScreen->myNum, X_INFO,
	       "[pci] vertex buffers handle = 0x%08lx\n",
	       pATIDRIServer->bufferHandle );

   if ( drmMap( pATI->drmFD, pATIDRIServer->bufferHandle,
		pATIDRIServer->bufferSize, &pATIDRIServer->bufferMap ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[pci] Could not map vertex buffers\n" );
      return FALSE;
   }
   xf86DrvMsg( pScreen->myNum, X_INFO,
	       "[pci] Vertex buffers mapped at 0x%08lx\n",
	       (unsigned long)pATIDRIServer->bufferMap );

  


   
   return TRUE;
}

/* Add a map for the MMIO registers that will be accessed by any
 * DRI-based clients.
 */
static Bool ATIDRIMapInit( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   ATIDRIServerInfoPtr pATIDRIServer = pATI->pDRIServerInfo;

   pATIDRIServer->regsSize = getpagesize();
   if ( drmAddMap( pATI->drmFD, pATI->Block1Base,
		   pATIDRIServer->regsSize,
		   DRM_REGISTERS, 0 /*DRM_READ_ONLY*/,
		   &pATIDRIServer->regsHandle ) < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[drm] failed to map registers\n" );
      return FALSE;
   }
   xf86DrvMsg( pScreen->myNum, X_INFO,
	       "[drm] register handle = 0x%08lx\n",
	       pATIDRIServer->regsHandle );

   return TRUE;
}

/* Initialize the kernel data structures. */
static Bool ATIDRIKernelInit( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   ATIDRIServerInfoPtr pATIDRIServer = pATI->pDRIServerInfo;
   drmMach64Init info;

   info.sarea_priv_offset	= sizeof(XF86DRISAREARec);

   info.fb_bpp			= pATI->bitsPerPixel;
   info.front_offset		= pATIDRIServer->frontOffset;
   info.front_pitch		= pATIDRIServer->frontPitch;
   info.back_offset		= pATIDRIServer->backOffset;
   info.back_pitch		= pATIDRIServer->backPitch;

   info.depth_bpp		= 16; /*pATI->bitsPerPixel;*/
   info.depth_offset		= pATIDRIServer->depthOffset;
   info.depth_pitch		= pATIDRIServer->depthPitch;

   info.fb_offset		= pATI->LinearBase;
   info.mmio_offset		= pATIDRIServer->regsHandle;
   info.buffers_offset		= pATIDRIServer->bufferHandle;

   if ( drmMach64InitDMA( pATI->drmFD, &info ) < 0 ) {
      return FALSE;
   } else {
      return TRUE;
   }
}

/* Add a map for the DMA buffers that will be accessed by any
 * DRI-based clients.
 */
static Bool ATIDRIBufferInit( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   ATIDRIServerInfoPtr pATIDRIServer = pATI->pDRIServerInfo;

   /* Initialize vertex buffers */
   if ( pATIDRIServer->IsPCI ) {
      pATIDRIServer->numBuffers = drmAddBufs( pATI->drmFD,
					      MACH64_BUFFER_COUNT,
					      MACH64_BUFFER_SIZE,
					      DRM_SG_BUFFER,
					      0 );
   } else {
      pATIDRIServer->numBuffers = drmAddBufs( pATI->drmFD,
					      MACH64_BUFFER_COUNT,
					      MACH64_BUFFER_SIZE,
					      DRM_AGP_BUFFER,
					      0 );
   }
    if ( pATIDRIServer->numBuffers <= 0 ) {
	xf86DrvMsg( pScreen->myNum, X_ERROR,
		    "[drm] Could not create DMA buffers list\n" );
	return FALSE;
    }
    xf86DrvMsg( pScreen->myNum, X_INFO,
		"[drm] Added %d %d byte DMA buffers\n",
		pATIDRIServer->numBuffers, MACH64_BUFFER_SIZE );

    pATIDRIServer->drmBuffers = drmMapBufs( pATI->drmFD );
    if ( !pATIDRIServer->drmBuffers ) {
	xf86DrvMsg( pScreen->myNum, X_ERROR,
		    "[drm] Failed to map DMA buffers list\n" );
	return FALSE;
    }
    xf86DrvMsg( pScreen->myNum, X_INFO,
		"[drm] Mapped %d DMA buffers at 0x%08lx\n",
		pATIDRIServer->drmBuffers->count,
		pATIDRIServer->drmBuffers->list->address );

    return TRUE;
}

/* Initialize the screen-specific data structures for the DRI and the
 * Rage Pro.  This is the main entry point to the device-specific
 * initialization code.  It calls device-independent DRI functions to
 * create the DRI data structures and initialize the DRI state.
 */
Bool ATIDRIScreenInit( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   DRIInfoPtr pDRIInfo;
   ATIDRIPtr pATIDRI;
   ATIDRIServerInfoPtr pATIDRIServer;
   drmVersionPtr version;
   int major, minor, patch;

   /* Check that the GLX, DRI, and DRM modules have been loaded by testing
    * for known symbols in each module.
    */
   if ( !xf86LoaderCheckSymbol("GlxSetVisualConfigs") ) return FALSE;
   if ( !xf86LoaderCheckSymbol("DRIScreenInit") ) return FALSE;
   if ( !xf86LoaderCheckSymbol("drmAvailable") ) return FALSE;
   if ( !xf86LoaderCheckSymbol("DRIQueryVersion") ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[dri] ATIDRIScreenInit failed (libdri.a too old)\n" );
      return FALSE;
   }

   /* Check the DRI version */
   DRIQueryVersion( &major, &minor, &patch );
   if ( major != 4 || minor != 0 || patch < 0 ) {
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[dri] ATIDRIScreenInit failed "
		  "(DRI version = %d.%d.%d, expected 4.0.x).  "
		  "Disabling DRI.\n",
		  major, minor, patch );
      return FALSE;
   }

   switch ( pATI->bitsPerPixel ) {
   case 8:
      /* These modes are not supported (yet). */
   case 15:
   case 24:
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[dri] Direct rendering only supported in 16 and 32 bpp modes\n");
      return FALSE;

      /* Only 16 and 32 color depths are supported currently. */
   case 16:
      if ( pATI->depth != 16) {
	 xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[dri] Direct rendering not supported for depth %d at fbbpp 16.\n", pATI->depth );
	 return FALSE;
      }
      break;
   case 32:
      break;
   }

   /* Create the DRI data structure, and fill it in before calling the
    * DRIScreenInit().
    */
   pDRIInfo = DRICreateInfoRec();
   if ( !pDRIInfo ) return FALSE;

   pATI->pDRIInfo = pDRIInfo;
   pDRIInfo->drmDriverName = ATIKernelDriverName;
   pDRIInfo->clientDriverName = ATIClientDriverName;
   pDRIInfo->busIdString = xalloc( 64 );
   sprintf( pDRIInfo->busIdString,
	    "PCI:%d:%d:%d",
	    pATI->PCIInfo->bus,
	    pATI->PCIInfo->device,
	    pATI->PCIInfo->func );
   pDRIInfo->ddxDriverMajorVersion = ATI_VERSION_MAJOR;
   pDRIInfo->ddxDriverMinorVersion = ATI_VERSION_MINOR;
   pDRIInfo->ddxDriverPatchVersion = ATI_VERSION_PATCH;
   pDRIInfo->frameBufferPhysicalAddress = pATI->LinearBase;
   pDRIInfo->frameBufferSize = pATI->LinearSize;
   pDRIInfo->frameBufferStride = (pScreenInfo->displayWidth *
				  pATI->FBBytesPerPixel);
   pDRIInfo->ddxDrawableTableEntry = ATI_MAX_DRAWABLES;

   if ( SAREA_MAX_DRAWABLES < ATI_MAX_DRAWABLES ) {
      pDRIInfo->maxDrawableTableEntry = SAREA_MAX_DRAWABLES;
   } else {
      pDRIInfo->maxDrawableTableEntry = ATI_MAX_DRAWABLES;
   }

   /* For now the mapping works by using a fixed size defined
    * in the SAREA header
    */
   if ( sizeof(XF86DRISAREARec) + sizeof(ATISAREAPrivRec) > SAREA_MAX ) {
      ErrorF( "[dri] Data does not fit in SAREA\n" );
      return FALSE;
   }
   xf86DrvMsg( pScreenInfo->scrnIndex, X_INFO, "[drm] SAREA %d+%d: %d\n",
	       sizeof(XF86DRISAREARec), sizeof(ATISAREAPrivRec),
	       sizeof(XF86DRISAREARec) + sizeof(ATISAREAPrivRec) );
   pDRIInfo->SAREASize = SAREA_MAX;

   pATIDRI = (ATIDRIPtr) xnfcalloc( sizeof(ATIDRIRec), 1 );
   if ( !pATIDRI ) {
      DRIDestroyInfoRec( pATI->pDRIInfo );
      pATI->pDRIInfo = NULL;
      xf86DrvMsg( pScreenInfo->scrnIndex, X_ERROR,
		  "[dri] Failed to allocate memory for private record\n" );
      return FALSE;
   }
   pATIDRIServer = (ATIDRIServerInfoPtr)
      xnfcalloc( sizeof(ATIDRIServerInfoRec), 1 );
   if ( !pATIDRIServer ) {
      xfree( pATIDRI );
      DRIDestroyInfoRec( pATI->pDRIInfo );
      pATI->pDRIInfo = NULL;
      xf86DrvMsg( pScreenInfo->scrnIndex, X_ERROR,
		  "[dri] Failed to allocate memory for private record\n" );
      return FALSE;
   }

   pDRIInfo->devPrivate		= pATIDRI;
   pDRIInfo->devPrivateSize	= sizeof(ATIDRIRec);
   pDRIInfo->contextSize	= sizeof(ATIDRIContextRec);

   pDRIInfo->CreateContext	= ATICreateContext;
   pDRIInfo->DestroyContext	= ATIDestroyContext;
   pDRIInfo->SwapContext	= ATIDRISwapContext;
   pDRIInfo->InitBuffers	= ATIDRIInitBuffers;
   pDRIInfo->MoveBuffers	= ATIDRIMoveBuffers;
   pDRIInfo->bufferRequests	= DRI_ALL_WINDOWS;

   if ( !DRIScreenInit( pScreen, pDRIInfo, &pATI->drmFD ) ) {
      xfree( pATIDRIServer );
      pATI->pDRIServerInfo = NULL;
      xfree( pDRIInfo->devPrivate );
      pDRIInfo->devPrivate = NULL;
      DRIDestroyInfoRec( pDRIInfo );
      pDRIInfo = NULL;
      xf86DrvMsg( pScreen->myNum, X_ERROR,
		  "[dri] DRIScreenInit Failed\n" );
      return FALSE;
   }

   /* Check the mach64 DRM version */
   version = drmGetVersion( pATI->drmFD );
   if ( version ) {
      if ( version->version_major != 1 ||
	   version->version_minor != 0 ||
	   version->version_patchlevel < 0 ) {
	 /* Incompatible DRM version */
	 xf86DrvMsg( pScreen->myNum, X_ERROR,
		     "[dri] ATIDRIScreenInit failed "
		     "(DRM version = %d.%d.%d, expected 1.0.x).  "
		     "Disabling DRI.\n",
		     version->version_major,
		     version->version_minor,
		     version->version_patchlevel );
	 drmFreeVersion( version );
	 ATIDRICloseScreen( pScreen );
	 return FALSE;
      }
      drmFreeVersion( version );
   }

   pATI->pDRIServerInfo = pATIDRIServer;

   pATIDRIServer->IsPCI = pATI->BusType == ATI_BUS_PCI ? TRUE : FALSE;

   /* Initialize AGP */
   if ( !pATIDRIServer->IsPCI && !ATIDRIAgpInit( pScreen ) ) {
      pATIDRIServer->IsPCI = TRUE;
      xf86DrvMsg( pScreen->myNum, X_WARNING, "[agp] AGP failed to initialize -- falling back to PCI mode.\n" );
      xf86DrvMsg( pScreen->myNum, X_WARNING, "[agp] Make sure you have the agpgart kernel module loaded.\n" );
   }

   /* Initialize PCIGART */
   if ( pATIDRIServer->IsPCI && !ATIDRIPciInit( pScreen ) ) {
      ATIDRICloseScreen( pScreen );
      return FALSE;
   }
   
   if ( !ATIDRIMapInit( pScreen ) ) {
      ATIDRICloseScreen( pScreen );
      return FALSE;
   }

   if ( !ATIInitVisualConfigs( pScreen ) ) {
      ATIDRICloseScreen( pScreen );
      return FALSE;
   }
   xf86DrvMsg( pScreenInfo->scrnIndex, X_INFO,
	       "[dri] Visual configs initialized\n" );

   xf86DrvMsg( pScreenInfo->scrnIndex, X_INFO,
	       "[dri] Block 0 base at 0x%08lx\n", pATI->Block0Base );

   return TRUE;
}

/* Finish initializing the device-dependent DRI state, and call
 * DRIFinishScreenInit() to complete the device-independent DRI
 * initialization.
 */
Bool ATIDRIFinishScreenInit( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   ATISAREAPrivPtr pSAREAPriv;
   ATIDRIPtr pATIDRI;
   ATIDRIServerInfoPtr pATIDRIServer;

   pATI->pDRIInfo->driverSwapMethod = DRI_HIDE_X_CONTEXT;

   pATIDRI = (ATIDRIPtr)pATI->pDRIInfo->devPrivate;

   /* NOTE: DRIFinishScreenInit must be called before *DRIKernelInit
    * because *DRIKernelInit requires that the hardware lock is held by
    * the X server, and the first time the hardware lock is grabbed is
    * in DRIFinishScreenInit.
    */
   if ( !DRIFinishScreenInit( pScreen ) ) {
      ATIDRICloseScreen( pScreen );
      return FALSE;
   }

   /* Initialize the kernel data structures */
   if ( !ATIDRIKernelInit( pScreen ) ) {
      ATIDRICloseScreen( pScreen );
      return FALSE;
   }

   /* Initialize the DMA buffer list */
   if ( !ATIDRIBufferInit( pScreen ) ) {
      ATIDRICloseScreen( pScreen );
      return FALSE;
   }

   pSAREAPriv = (ATISAREAPrivPtr) DRIGetSAREAPrivate( pScreen );
   memset( pSAREAPriv, 0, sizeof(*pSAREAPriv) );

   pATIDRI = (ATIDRIPtr)pATI->pDRIInfo->devPrivate;
   pATIDRIServer = pATI->pDRIServerInfo;

   pATIDRI->width = pScreenInfo->virtualX;
   pATIDRI->height = pScreenInfo->virtualY;
   pATIDRI->mem = pScreenInfo->videoRam * 1024;
   pATIDRI->cpp = pScreenInfo->bitsPerPixel / 8;

   pATIDRI->frontOffset = pATIDRIServer->frontOffset;
   pATIDRI->frontPitch = pATIDRIServer->frontPitch;

   pATIDRI->backOffset = pATIDRIServer->backOffset;
   pATIDRI->backPitch = pATIDRIServer->backPitch;

   pATIDRI->depthOffset = pATIDRIServer->depthOffset;
   pATIDRI->depthPitch = pATIDRIServer->depthPitch;

   pATIDRI->textureOffset = pATIDRIServer->textureOffset;
   pATIDRI->textureSize	= pATIDRIServer->textureSize;
   pATIDRI->logTextureGranularity = pATIDRIServer->logTextureGranularity;

   pATIDRI->regs = pATIDRIServer->regsHandle;
   pATIDRI->regsSize = pATIDRIServer->regsSize;

   return TRUE;
}

/* The screen is being closed, so clean up any state and free any
 * resources used by the DRI.
 */
void ATIDRICloseScreen( ScreenPtr pScreen )
{
   ScrnInfoPtr pScreenInfo = xf86Screens[pScreen->myNum];
   ATIPtr pATI = ATIPTR(pScreenInfo);
   ATIDRIServerInfoPtr pATIDRIServer = pATI->pDRIServerInfo;

   /* De-allocate DMA buffers */
   if ( pATIDRIServer->drmBuffers ) {
      drmUnmapBufs( pATIDRIServer->drmBuffers );
      pATIDRIServer->drmBuffers = NULL;
   }

   /* De-allocate all kernel resources */
   drmMach64CleanupDMA( pATI->drmFD );

   /* De-allocate all AGP resources */
   if ( pATIDRIServer->bufferMap ) {
      drmUnmap( pATIDRIServer->bufferMap, pATIDRIServer->bufferSize );
      pATIDRIServer->bufferMap = NULL;
   }
   if ( pATIDRIServer->agpHandle ) {
      drmAgpUnbind( pATI->drmFD, pATIDRIServer->agpHandle );
      drmAgpFree( pATI->drmFD, pATIDRIServer->agpHandle );
      pATIDRIServer->agpHandle = 0;
      drmAgpRelease( pATI->drmFD );
   }
   if ( pATIDRIServer->pciHandle ) {
      drmScatterGatherFree( pATI->drmFD, pATIDRIServer->pciHandle );
      pATIDRIServer->pciHandle = 0;
   }

   /* De-allocate all DRI resources */
   DRICloseScreen( pScreen );

   /* De-allocate all DRI data structures */
   if ( pATI->pDRIInfo ) {
      if ( pATI->pDRIInfo->devPrivate ) {
	 xfree( pATI->pDRIInfo->devPrivate );
	 pATI->pDRIInfo->devPrivate = NULL;
      }
      DRIDestroyInfoRec( pATI->pDRIInfo );
      pATI->pDRIInfo = NULL;
   }
   if ( pATI->pDRIServerInfo ) {
      xfree( pATI->pDRIServerInfo );
      pATI->pDRIServerInfo = NULL;
   }
   if ( pATI->pVisualConfigs ) {
      xfree( pATI->pVisualConfigs );
      pATI->pVisualConfigs = NULL;
   }
   if ( pATI->pVisualConfigsPriv ) {
      xfree( pATI->pVisualConfigsPriv );
      pATI->pVisualConfigsPriv = NULL;
   }
}
