

#include "types.h"
#include "vbrender.h"
#include "i810log.h"

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#include "mm.h"
#include "i810lib.h"
#include "i810dd.h"
#include "i810clear.h"
#include "i810state.h"
#include "i810tris.h"



/*
 * i810Clear
 * perform hardware accelerated clearing of the color and/or depth
 * buffer.  Software may still clear stencil buffers.
 * If all==GL_TRUE, clear whole buffer, else just clear region defined
 * by x,y,width,height
 */


GLbitfield i810Clear( GLcontext *ctx, GLbitfield mask, GLboolean all,
		      GLint cx, GLint cy, GLint cwidth, GLint cheight ) 
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   GLushort c;
   GLuint zval;

   static GLushort ccol = 0;


   if (0)
      if (!ccol) {
	 srand((int)getpid());
	 ccol = 1+(int) (65535.0*rand()/(RAND_MAX+1.0));
      }

   if (I810_DEBUG&DEBUG_VERBOSE_API)
      fprintf(stderr, "i810Clear( %d, %d, %d, %d, %d )\n",
	      (int)mask, (int)cx, (int)cy, (int)cwidth, (int)cheight );
	
   c = imesa->ClearColor;
   c = ccol;
   zval = (GLuint) (ctx->Depth.Clear * DEPTH_SCALE);


   do {
      __DRIdrawablePrivate *dPriv = imesa->driDrawable;
      i810ScreenPrivate *i810Screen = imesa->i810Screen;
      int _nc = dPriv->numClipRects;
      
      /* The cliprects have window origin or screen origin???
       */

      /* flip top to bottom */
      cy = dPriv->h-cy-cheight;

      cx += dPriv->x;
      cy += dPriv->y;
   
      
      LOCK_HARDWARE(0);

      if (1)
      {
	 BEGIN_BATCH(2);   
	 OUT_BATCH( INST_PARSER_CLIENT | INST_OP_FLUSH );
	 OUT_BATCH( 0 );
	 ADVANCE_BATCH();      
      }

      while (_nc--) {	 
	 GLint x = dPriv->pClipRects[_nc].x1;
	 GLint width = dPriv->pClipRects[_nc].x2 - x;
	 GLint y = dPriv->pClipRects[_nc].y1;
	 GLint height = dPriv->pClipRects[_nc].y2 - y;

	 /* Need to intersect cliprect with rectangle supplied by
	  * calling function.
	  */
	 if (!all) {
	    if ( x < cx ) width -= cx - x, x = cx; 
	    if ( y < cy ) height -= cy - y, y = cy;
	    if ( x + width > cx + cwidth ) width = cx + cwidth - x;
	    if ( y + height > cy + cheight ) height = cy + cheight - y;

	    if (I810_DEBUG&DEBUG_VERBOSE_2D) 
	       fprintf(stderr, "clear clipped rect %d,%d %dx%d\n", 
		       (int) x, (int) y, (int) width, (int) height);

	    if (width <= 0 || height <= 0)
	       continue;

	 }
	 else if (I810_DEBUG&DEBUG_VERBOSE_2D) 
	    fprintf(stderr, "clear rect %d,%d %dx%d\n", 
		       (int) x, (int) y, (int) width, (int) height);


	 if (0) {
	    fprintf(stderr, "clear whole 640x480 screen\n");
	    x = 0; y = 0; width = 640; height = 480; _nc = 0;
	 }

	 /* color buffer */
	 if (mask & GL_COLOR_BUFFER_BIT) 
	 {
	    int start = (imesa->drawOffset +  
			 y * i810Screen->auxPitch + 
			 x * i810Screen->cpp);
	    
	    BEGIN_BATCH(6);
	    
	    OUT_BATCH( BR00_BITBLT_CLIENT | BR00_OP_COLOR_BLT | 0x3 );
	    OUT_BATCH( BR13_SOLID_PATTERN | 
		       (0xF0 << 16) |
		       i810Screen->auxPitch );
	    OUT_BATCH( (height << 16) | (width * i810Screen->cpp));
	    OUT_BATCH( start );
	    OUT_BATCH( c );
	    OUT_BATCH( 0 );

	    ADVANCE_BATCH();
	 }

	 /* depth buffer */
	 if ( (mask & GL_DEPTH_BUFFER_BIT) && ctx->Depth.Mask ) 
	 {
	    int start = (i810Screen->depthOffset + 
			 y * i810Screen->auxPitch + 
			 x * 2);
	    
	    BEGIN_BATCH(6);
   
	    OUT_BATCH( BR00_BITBLT_CLIENT | BR00_OP_COLOR_BLT | 0x3 );
	    OUT_BATCH( BR13_SOLID_PATTERN | 
		       (0xF0 << 16) |
		       i810Screen->auxPitch );
	    OUT_BATCH( (height << 16) | (width * 2));
	    OUT_BATCH( start );
	    OUT_BATCH( zval );
	    OUT_BATCH( 0 );

	    ADVANCE_BATCH();   
	    
	 }
      }

      if (1)
      {
	 BEGIN_BATCH(2);   
	 OUT_BATCH( INST_PARSER_CLIENT | INST_OP_FLUSH );
	 OUT_BATCH( 0 );		/* pad to quadword */
	 ADVANCE_BATCH();      
      }

      UNLOCK_HARDWARE();

   } while (0);
      
   mask &= ~GL_COLOR_BUFFER_BIT;

   if (ctx->Depth.Mask)
      mask &= ~GL_DEPTH_BUFFER_BIT;
	    
   return mask;
}


