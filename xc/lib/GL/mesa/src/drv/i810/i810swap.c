

#include "types.h"
#include "vbrender.h"
#include "i810log.h"

#include <stdio.h>
#include <stdlib.h>

#include "mm.h"
#include "i810lib.h"
#include "i810dd.h"
#include "i810state.h"
#include "i810swap.h"
#include "i810dma.h"

/*
 * i810BackToFront
 *
 * Blit the visible rectangles from the back buffer to the screen
 * Can't really do this from a direct context - don't have the clip
 * info, and getting it would be a lot slower than just sending a
 * request to the server to do the blit there.
 *
 * drawable -- front buffer 
 * buf      -- back buffer
 */
static int i810BackToFront( i810ContextPtr imesa ) 
{
   __DRIdrawablePrivate *dPriv = imesa->driDrawable;
   i810ScreenPrivate *i810Screen = imesa->i810Screen;

   XF86DRIClipRectPtr pbox = dPriv->pClipRects;
   int nbox = dPriv->numClipRects;

   if( nbox ) 
   {
      int i;
      int xorg = dPriv->x;
      int yorg = dPriv->y;
      int pitch = i810Screen->auxPitch;
      int ofs = i810Screen->backOffset; 
      unsigned int BR13 = ((i810Screen->width * i810Screen->cpp) |
			   (0xCC << 16));


      for (i=0; i < nbox; i++, pbox++) {
	 int x = pbox->x1 - xorg;
	 int y = pbox->y1 - yorg;
	 int w = pbox->x2 - pbox->x1;
	 int h = pbox->y2 - pbox->y1;

	 int start = ofs + x*i810Screen->cpp + y*pitch;
	 int dst = pbox->x1*i810Screen->cpp + pbox->y1*i810Screen->fbStride;

	 fprintf(stderr, "i810BackToFront %d,%d-%dx%d to %d,%d\n",
		 x,y,w,h,pbox->x1,pbox->y1);

	 {
	    BEGIN_BATCH( 6 );
	    OUT_BATCH( BR00_BITBLT_CLIENT | BR00_OP_SRC_COPY_BLT | 0x4 );
	    OUT_BATCH( BR13 );	/* dest pitch, rop */

	    OUT_BATCH( (h << 16) | (w * i810Screen->cpp));
	    OUT_BATCH( dst );

	    OUT_BATCH( pitch );	/* src pitch */
	    OUT_BATCH( start );
	    ADVANCE_BATCH();
	 }
      }
   }
  
   return Success;   
}


/*
 * ClearBox
 * Add hardware commands to draw a filled box for the
 * debugging display.
 */
static void ClearBox( i810ContextPtr imesa,
		      int cx, int cy, int cwidth, int cheight, 
		      int r, int g, int b ) 
{
   __DRIdrawablePrivate *dPriv = imesa->driDrawable;
   i810ScreenPrivate *i810Screen = imesa->i810Screen;

   int _nc = dPriv->numClipRects;
      
   while (_nc--) {
      GLint x, y, width, height;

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
	 int start = (i810Screen->backOffset + 
		      y * i810Screen->auxPitch + 
		      x * i810Screen->cpp);

	 BEGIN_BATCH(6);
   
	 OUT_BATCH( BR00_BITBLT_CLIENT | BR00_OP_COLOR_BLT | 0x3 );
	 OUT_BATCH( BR13_SOLID_PATTERN | 
		    (0xF0 << 16) |
		    i810Screen->auxPitch );
	 OUT_BATCH( (height << 16) | (width * i810Screen->cpp));
	 OUT_BATCH( start );
	 OUT_BATCH( i810PackColor( i810Screen->fbFormat, r, g, b, 0 ) );
	 OUT_BATCH( 0 );

	 if (0) 
	    fprintf(stderr, "box %d,%x %dx%d col %x (%d,%d,%d)\n", 
		    (int)x,(int)y, (int)width,(int)height,
		    (int)i810PackColor( i810Screen->fbFormat, r, g, b, 0 ), 
		    (int)r, (int)g, (int)b);
	 
	 ADVANCE_BATCH();
      }
   }
}


/*
 * performanceBoxes
 * Draw some small boxesin the corner of the buffer
 * based on some performance information
 */
static void i810PerformanceBoxes( i810ContextPtr imesa ) {
	

   /* draw a box to show we are active, so if it is't seen it means
      that it is completely software based.  Purple is traditional for
      direct rendering */
   ClearBox( imesa, 4, 4, 8, 8, 255, 0, 255 );
	
   /* draw a red box if we had to wait for drawing to complete 
      (software render or texture swap) */
   if ( i810glx.c_drawWaits ) {
      ClearBox( imesa, 16, 4, 8, 8, 255, 0, 0 );
      i810glx.c_drawWaits = 0;
   }
	
   /* draw a blue box if the 3d context was lost
    */
   if ( i810glx.c_ctxlost ) {
      ClearBox( imesa, 28, 4, 8, 8, 0, 0, 255 );
      i810glx.c_ctxlost = 0;
   }
	
   /* draw an orange box if texture state was stomped */
   if ( i810glx.c_texlost ) {
      ClearBox( imesa, 40, 4, 8, 8, 255, 128, 0 );
      i810glx.c_texlost = 0;
   }

   /* draw a yellow box if textures were swapped */
   if ( i810glx.c_textureSwaps ) {
      ClearBox( imesa, 56, 4, 8, 8, 255, 255, 0 );
      i810glx.c_textureSwaps = 0;
   }
		
   /* draw a green box if we had to wait for dma to complete (full utilization) 
      on the previous frame */
   if ( !i810glx.hardwareWentIdle ) {
      ClearBox( imesa, 72, 4, 8, 8, 0, 255, 0 );
   }
   i810glx.hardwareWentIdle = 0;
	
#if 0
   /* show buffer utilization */
   if ( i810glx.c_dmaFlush > 1 ) {
      /* draw a solid bar if we flushed more than one buffer */
      ClearBox( imesa, 4, 16, 252, 4, 255, 32, 32 );
   } else {
      /* draw bars to represent the utilization of primary and
         secondary buffers */
      ClearBox( imesa, 4, 16, 252, 4, 32, 32, 32 );
      t = i810glx.dma_buffer->mem.Size;
      w = 252 * i810glx.dma_buffer->head / t;
      if ( w < 1 ) {
	 w = 1;
      }
      ClearBox( imesa, 4, 16, w, 4, 196, 128, 128 );
   }
#endif

   i810glx.c_dmaFlush = 0;
}


static void i810SendDmaFlush( void )
{
   BEGIN_BATCH(2);
   OUT_BATCH( INST_PARSER_CLIENT | INST_OP_FLUSH );
   OUT_BATCH( 0 );
   ADVANCE_BATCH();
}

void i810SwapBuffers( i810ContextPtr imesa )
{
   LOCK_HARDWARE(0);

   i810SendDmaFlush();

   if ( i810glx.boxes ) 
      i810PerformanceBoxes( imesa );

   i810BackToFront( imesa );

/*     i810DmaFlush(); */

   _I810Sync();			/* why not... */

   UNLOCK_HARDWARE();
}
