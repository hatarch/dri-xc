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
 *   Keith Whitwell <keithw@precisioninsight.com>
 *
 *   based on tdfx driver by
 *      Daryll Strauss <daryll@precisioninsight.com>
 *
 * $PI: #
 */

#ifdef GLX_DIRECT_RENDERING

#include <X11/Xlibint.h>
#include "xf86dri.h"
#include "i810_dri.h"
#include "i810_init.h"
#include "i810lib.h"

#ifdef DEBUG_LOCKING
char *prevLockFile=0;
int prevLockLine=0;
#endif


GLboolean i810MapAllRegions(__DRIscreenPrivate *sPriv)
{
    i810ScreenPrivate *i810Screen = (i810ScreenPrivate *)sPriv->private;
    I810DRIPtr         gDRIPriv = (I810DRIPtr)sPriv->pDevPriv;

    i810Screen->regs.handle=gDRIPriv->regs;
    i810Screen->regs.size=gDRIPriv->regsSize;
    i810Screen->deviceID=gDRIPriv->deviceID;
    i810Screen->width=gDRIPriv->width;
    i810Screen->height=gDRIPriv->height;
    i810Screen->mem=gDRIPriv->mem;
    i810Screen->cpp=gDRIPriv->cpp;

    i810Screen->fbStride=gDRIPriv->fbStride;
    i810Screen->fbOffset=gDRIPriv->fbOffset;

    if (gDRIPriv->bitsPerPixel == 15) 
       i810Screen->fbFormat = DV_PF_555;
    else
       i810Screen->fbFormat = DV_PF_565;

    i810Screen->backOffset=gDRIPriv->backOffset;
    i810Screen->depthOffset=gDRIPriv->depthOffset;

    i810Screen->auxPitch = gDRIPriv->auxPitch;
    i810Screen->auxPitchBits = gDRIPriv->auxPitchBits;

    i810Screen->textureOffset=gDRIPriv->textureOffset;
    i810Screen->textureSize=gDRIPriv->textureSize;
    
    if (drmMap(sPriv->fd, i810Screen->regs.handle, i810Screen->regs.size, 
	       &i810Screen->regs.map)) {
      return GL_FALSE;
    }


    /* Ditch i810glx in favor of i810Screen?
     */
    memset(&i810glx, 0, sizeof(i810glx));

    i810glx.LpRing.mem.Start = gDRIPriv->ringOffset;
    i810glx.LpRing.mem.Size = gDRIPriv->ringSize;
    i810glx.LpRing.mem.End = gDRIPriv->ringOffset + gDRIPriv->ringSize;
    i810glx.LpRing.virtual_start = sPriv->pFB + i810glx.LpRing.mem.Start;
    i810glx.LpRing.tail_mask = i810glx.LpRing.mem.Size - 1;

    i810glx.MMIOBase = i810Screen->regs.map;
    

    fprintf(stderr, "texture heap size: %d kBytes\n", 
	    i810Screen->textureSize / 1024 );

    i810glx.texHeap = mmInit( 0, i810Screen->textureSize );

    i810glx.texVirtual = sPriv->pFB + i810Screen->textureOffset;

    return GL_TRUE;
}

void i810UnmapAllRegions(__DRIscreenPrivate *driScrnPriv)
{
    i810ScreenPrivate *i810Screen = (i810ScreenPrivate *)driScrnPriv->private;

    drmUnmap(i810Screen->regs.map, i810Screen->regs.size);
}


#endif
