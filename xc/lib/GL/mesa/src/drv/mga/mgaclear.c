#include "types.h"
#include "vbrender.h"

#include <stdio.h>

#include "mm.h"
#include "mgalib.h"
#include "mgadd.h"
#include "mgaclear.h"
#include "mgastate.h"



/*
 * mgaClear
 * perform hardware accelerated clearing of the color and/or depth
 * buffer.  Software may still clear stencil buffers.
 * If all==GL_TRUE, clear whole buffer, else just clear region defined
 * by x,y,width,height
 */
#define MGA_CLEAR_COLOR 1
#define MGA_CLEAR_Z     2
#define MGA_CLEAR_ALL   MGA_CLEAR_COLOR|MGA_CLEAR_Z

GLbitfield mgaClear( GLcontext *ctx, GLbitfield mask, GLboolean all,
		     GLint x, GLint y, GLint width, GLint height ) 
{
   mgaContextPtr mmesa = MGA_CONTEXT( ctx );
   GLubyte *c = mmesa->clearcolor;
   mgaUI32 zval = (mgaUI32) (ctx->Depth.Clear * DEPTH_SCALE);
   mgaUI32 cmd;
   __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
   i810ScreenPrivate *i810Screen = (i810ScreenPrivate *)sPriv->private;
   XF86DRIClipRectRec *boxes = mmesa->sarea->boxes;
   int _nc = dPriv->numClipRects;


   mgaMsg( 10, "mgaClear( %i, %i, %i, %i, %i )\n", 
	   mask, x, y, width, height );



   /* make sure all triangles are flushed before we reprogram some regs */	
   mmesa->new_state |= MGA_NEW_CONTEXT;
   mgaDDUpdateHwState( ctx );
   
	
   /* flip top to bottom */
   y = dPriv->h-y-height;
	
   for (nc = 0 ; nc < dPriv->numClipRects ; ) { 
	 
      if (mmesa->sarea->ClipRectOwner != MGA_ME() ||
	  dPriv->numClipRects > MGA_NR_CLIPRECTS) 
      {
	 int nr = MIN2(nc + MGA_NR_CLIPRECTS, dPriv->numClipRects);
	 XF86DRIClipRectRec *b = boxes;
	 
	 for ( ; nc < nr ; nc++, b++) 
	    *b = dPriv->pClipRects[_nc];

	 mmesa->sarea->NewState |= MGASAREA_NEW_CLIPRECTS;
	 newstate = MGASAREA_NEW_CLIPRECTS;
      }


      /* Can't trust the client to do this in userland - we'd end
       * up having to parse the buffer in the kernel, so really we
       * might as well emit the blits in kernel space.
       */
      if (mask & GL_COLOR_BUFFER_BIT)
	 mga_clear_backbuf_ioctl( mask, all, x, y, width, height, pixel );
      
      if (ctx->Depth.Mask && (mask & GL_DEPTH_BUFFER_BIT))
	 mga_clear_depthbuf_ioctl( mask, all, x, y, width, height, zval );
   }

   mask &= ~GL_COLOR_BUFFER_BIT;
   if (ctx->Depth.Mask) mask &= ~GL_DEPTH_BUFFER_BIT;

   /* If we've had to cycle through the x
    */
   if (dPriv->numClipRects < MGA_NR_CLIPRECTS)
      mmesa->sarea->ClipRectOwner = MGA_ME();

   return mask;
}


