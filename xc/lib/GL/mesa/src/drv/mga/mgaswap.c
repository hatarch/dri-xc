/*
 * GLX Hardware Device Driver for Matrox G200/G400
 * Copyright (C) 1999 Wittawat Yamwong
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * WITTAWAT YAMWONG, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM, 
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR 
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE 
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 *
 *    Wittawat Yamwong <Wittawat.Yamwong@stud.uni-hannover.de>
 */

/* TODO: remove most of these includes that we don't need... */

#include <stdlib.h>

#include "context.h"
#include "depth.h"
#include "macros.h"
#include "texstate.h"
#include "triangle.h"
#include "vb.h"
#include "types.h"

#include "glx_log.h"
#include "context.h"
#include "matrix.h"
#include "types.h"

#include "mga.h"

#include "mm.h"
#include "mgabuf.h"
#include "mgadd.h"
#include "mgalib.h"
#include "mgalog.h"
#include "mgadirect.h"
#include "mgapipeline.h"
#include "mgarender.h"
#include "mgatris.h"



/*
 * mgaBackToFront
 * Blit the visible rectangles from the back buffer to the screen
 * Can't really do this from a direct context - don't have the clip
 * info, and getting it would be a lot slower than just sending a
 * request to the server to do the blit there.
 */
static void mgaBackToFront( void ) {
   __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
   mgaScreenPrivate *mgaScreen = (mgaScreenPrivate *)sPriv->private;

   XF86DRIClipRectPtr pbox = dPriv->pClipRects;
   int nbox = dPriv->numClipRects;

   if( nbox ) 
   {
      int i;
      int xorg, yorg, pitch;
      DMALOCALS;

      xorg = dPriv->x;
      yorg = dPriv->y;
      pitch = mgaScreen->backStride;
	
	
      if (MESA_VERBOSE&VERBOSE_DRIVER)
	 fprintf(stderr, "needEnter3D in mgaBackToFront\n");

      /* add the blit commands to the dma buffer */
      MGADMAGETPTR( 10 + 10 * nbox );

      DMAOUTREG(MGAREG_DSTORG, mgaFrontBuffer->Setup[MGA_SETUP_DSTORG]);
      DMAOUTREG(MGAREG_MACCESS, mgaFrontBuffer->Setup[MGA_SETUP_MACCESS]);
      DMAOUTREG(MGAREG_PITCH, mgaFrontBuffer->Setup[MGA_SETUP_PITCH]);
      DMAOUTREG(MGAREG_SRCORG, buf->Setup[MGA_SETUP_DSTORG]);
      DMAOUTREG(MGAREG_AR5, pitch);
      DMAOUTREG(MGAREG_DWGCTL, (DC_opcod_bitblt | DC_atype_rpl | DC_linear_xy |
				DC_solid_disable | DC_arzero_disable | 
				DC_sgnzero_enable | DC_shftzero_enable | 
				(0xC << DC_bop_SHIFT) | DC_bltmod_bfcol | 
				DC_pattern_disable | DC_transc_disable | 
				DC_clipdis_enable) ); 
	     
      /* xy bitblt each visible rectangle */
      for (i=nbox; i > 0; i--) {
	 int x = pbox->x1 - xorg;
	 int y = pbox->y1 - yorg;
	 int w = pbox->x2 - pbox->x1;
	 int h = pbox->y2 - pbox->y1;
	 int start = x + y*pitch;
	 DMAOUTREG(MGAREG_AR0,start + w - 1);
	 DMAOUTREG(MGAREG_AR3,start);		
	 DMAOUTREG(MGAREG_FXBNDRY, (pbox->x1)|((pbox->x2-1)<<16));
	 DMAOUTREG(MGAREG_YDSTLEN+MGAREG_MGA_EXEC, ((pbox->y1)<<16)|h);
	 pbox++;
      }
  
      DMAOUTREG(MGAREG_SRCORG, 0);
      DMAADVANCE();
   }
}


/*
 * ClearBox
 * Add hardware commands to draw a filled box for the
 * debugging display.
 */
static void ClearBox( int cx, int cy, int cwidth, int cheight, 
		      int r, int g, int b ) 
{
   __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;
   __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
   i810ScreenPrivate *i810Screen = (i810ScreenPrivate *)sPriv->private;

   int _nc = dPriv->numClipRects;
      
   while (_nc--) {

      if (i810Ctx->needClip) {
	 x = dPriv->pClipRects[_nc].x1;
	 y = dPriv->pClipRects[_nc].y1;
	 width = dPriv->pClipRects[_nc].x2 - x;
	 height = dPriv->pClipRects[_nc].y2 - y;

	 if ( x < cx ) width -= cx - x, x = cx;
	 if ( y < cy ) height -= cy - y, y = cy;	 
	 if ( x + width > cx + cwidth ) width = cx + cwidth - x;
	 if ( y + height > cy + cheight ) height = cy + cheight - y;

	 if (width <= 0 || height <= 0)
	    continue;

      } else {
	 x = cx;
	 width = cwidth;
	 y = cy;
	 height = cheight;
      }

      {
	 DMALOCALS;
	 mgaUI32	cmd;

	 MGADMAGETPTR( 32 );

	 cmd = DC_opcod_trap | DC_arzero_enable | DC_sgnzero_enable | 
	    DC_shftzero_enable | (0xC << DC_bop_SHIFT)  | 
	    DC_atype_rstr | DC_solid_enable;

	 DMAOUTREG(MGAREG_FCOL, mgaPackColor(r,g,b,255));
	 DMAOUTREG(MGAREG_YDSTLEN, (y<<16)|h);
	 DMAOUTREG(MGAREG_FXBNDRY, x|((x+w)<<16));
	 DMAOUTREG(MGAREG_DWGCTL+MGAREG_MGA_EXEC, cmd);
	 DMAADVANCE();
      }
   }
}


/*
 * performanceBoxes
 * Draw some small boxesin the corner of the buffer
 * based on some performance information
 */
static void mgaPerformanceBoxes( mgaContextPtr mmesa ) {
   int		w, x, t;
	
  
   {
      /* Make sure we draw into our window: */
      DMALOCALS;
      MGADMAGETPTR( 4 );
      DMAOUTREG(MGAREG_DSTORG, mmesa->Setup[MGA_SETUP_DSTORG]);
      DMAOUTREG(MGAREG_MACCESS, mmesa->Setup[MGA_SETUP_MACCESS]);
      DMAOUTREG(MGAREG_PITCH, mmesa->Setup[MGA_SETUP_PITCH]);
      DMAOUTREG(MGAREG_PLNWT, mmesa->Setup[MGA_SETUP_PLNWT]);
      DMAADVANCE();
   }

   /* draw a box to show we are active, so if it is't seen
      it means that it is completely software based rendering  */
   /* draw a purple box if we are direct rendering */
   ClearBox( 4, 4, 8, 8, 255, 0, 255 );
	
	 
   /* draw a red box if we had to wait for drawing to complete 
      (software render or texture swap) */
   if ( mgaglx.c_drawWaits ) {
      ClearBox( 16, 4, 8, 8, 255, 0, 0 );
      mgaglx.c_drawWaits = 0;
   }
	
   /* draw a blue box if the register protection signal was hit */
   if ( mgaglx.c_signals ) {
      ClearBox( 28, 4, 8, 8, 0, 0, 255 );
      mgaglx.c_signals = 0;
   }
	
   /* draw a yellow box if textures were swapped */
   if ( mgaglx.c_textureSwaps ) {
      ClearBox( 40, 4, 8, 8, 255, 255, 0 );
      mgaglx.c_textureSwaps = 0;
   }
	
   /* draw a green box if we had to wait for dma to complete
      (full utilization) on the previous frame */
   if ( !mgaglx.hardwareWentIdle ) {
      ClearBox( 64, 4, 8, 8, 0, 255, 0 );
   }

   mgaglx.hardwareWentIdle = 0;	
   mgaglx.c_dmaFlush = 0;
}


/*
 * Copy the back buffer to the front buffer. 
 */
void mgaServerSwapBuffers( void ) 
{
   mgaWarpFinishSerie();

   if ( mgaglx.boxes ) 
      mgaPerformanceBoxes( );

   mgaBackToFront( mgaCtx );
   mgaDmaFlush();
}
