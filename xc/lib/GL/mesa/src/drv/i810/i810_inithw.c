/**************************************************************************

Copyright 1998-1999 Precision Insight, Inc., Cedar Park, Texas.
All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the
"Software"), to deal in the Software without restriction, including
without limitation the rights to use, copy, modify, merge, publish,
distribute, sub license, and/or sell copies of the Software, and to
permit persons to whom the Software is furnished to do so, subject to
the following conditions:

The above copyright notice and this permission notice (including the
next paragraph) shall be included in all copies or substantial portions
of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT.
IN NO EVENT SHALL PRECISION INSIGHT AND/OR ITS SUPPLIERS BE LIABLE FOR
ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT,
TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE
SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Daryll Strauss <daryll@precisioninsight.com>
 *
 * $PI: $
 */

#ifdef GLX_DIRECT_RENDERING

#include "i810_init.h"
#include <glide.h>

GLboolean i810InitHW(XMesaContext c)
{
  /* KW: Would be nice to make one of these a member of the other.
   */
  i810ContextPtr cPriv = (i810ContextPtr)c->private;
  __DRIdrawablePrivate *driDrawPriv = c->driContextPriv->driDrawablePriv;
  __DRIscreenPrivate *driScrnPriv = driDrawPriv->driScreenPriv;
  i810ScreenPrivate *sPriv = (i810ScreenPrivate*)driScrnPriv->private;

#ifdef DEBUG_LOCKING
  fprintf(stderr, "Debug locking enabled\n");
#endif
    
  if (cPriv->initDone) return GL_TRUE;

  cPriv->width=driDrawPriv->w;
  cPriv->height=driDrawPriv->h;

  DRM_LIGHT_LOCK(driScrnPriv->fd, &driScrnPriv->pSAREA->lock, 
		 driDrawPriv->driContextPriv->hHWContext);
  FX_grGlideInit_NoLock();


  if (sPriv->deviceID==0x3)
    cPriv->haveTwoTMUs=GL_FALSE;
  else
    cPriv->haveTwoTMUs=GL_TRUE;

  /* !!! We are forcing these !!! */
  cPriv->haveDoubleBuffer=GL_TRUE; 
  cPriv->haveAlphaBuffer=GL_FALSE; 
  cPriv->haveZBuffer=GL_TRUE;
  cPriv->haveGlobalPaletteTexture=GL_FALSE;

  cPriv->glideContext =  FX_grSstWinOpen_NoLock((FxU32)-1, GR_RESOLUTION_NONE,
						 GR_REFRESH_NONE,
						 GR_COLORFORMAT_ARGB,
						 GR_ORIGIN_LOWER_LEFT, 2, 1);


  grDRIResetSAREA();

  DRM_UNLOCK(driScrnPriv->fd, &driScrnPriv->pSAREA->lock, 
	     driDrawPriv->driContextPriv->hHWContext);

  cPriv->needClip=1;

  if (!fxDDInitFxMesaContext( fxMesa ))
    return GL_FALSE;

  cPriv->initDone=GL_TRUE;
  return GL_TRUE;

}

#endif




