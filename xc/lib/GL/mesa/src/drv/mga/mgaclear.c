#include "xsmesaP.h"
#include "types.h"
#include "vbrender.h"
#include "glx_log.h"

#include "vga.h"
#include "vgaPCI.h"

#include <stdio.h>

#include "mm.h"
#include "mgalib.h"
#include "mgadd.h"
#include "mgadirect.h"
#include "mgaglx.h"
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
   DMALOCALS;
	
   mgaMsg( 10, "mgaClear( %i, %i, %i, %i, %i )\n", 
	   mask, x, y, width, height );
	
   do {
      __DRIdrawablePrivate *dPriv = gCC->driContextPriv->driDrawablePriv;
      __DRIscreenPrivate *sPriv = dPriv->driScreenPriv;
      i810ScreenPrivate *i810Screen = (i810ScreenPrivate *)sPriv->private;
      int _nc = dPriv->numClipRects;

      /* The cliprects have window origin or screen origin???
	 cx += dPriv->x;
	 cy += dPriv->y;
      */

      /* make sure all triangles are flushed before we reprogram some regs */	
      mmesa->new_state |= MGA_NEW_CONTEXT;
      mgaDDUpdateHwState( ctx );
	
      /* flip top to bottom */
      y = dPriv->h-y-height;
	
/*        LOCK_HARDWARE(); */
      while (_nc--) {	 
	 GLint x, y, width, height;

	 if (i810Ctx->needClip) {
	    x = dPriv->pClipRects[_nc].x1;
	    width = dPriv->pClipRects[_nc].x2 - x;
	    y = dPriv->pClipRects[_nc].y1;
	    height = dPriv->pClipRects[_nc].y2 - y;
	 } else {
	    x = 0;
	    width = dPriv->w;
	    y = 0;
	    height = dPriv->h;
	 }

	 /* Need to intersect cliprect with rectangle supplied by
	  * calling function.
	  */
	 if (!all) {
	    if ( x < cx ) width -= cx - x, x = cx; 
	    if ( y < cy ) height -= cy - y, y = cy;
	    if ( x + width > cx + cwidth ) width = cx + cwidth - x;
	    if ( y + height > cy + cheight ) height = cy + cheight - y;

	    if (width <= 0 || height <= 0)
	       continue;
	 }
	    

	 /* color buffer */
	 if ( mask & GL_COLOR_BUFFER_BIT ) {
	    cmd = DC_opcod_trap | DC_arzero_enable | DC_sgnzero_enable | 
	       DC_shftzero_enable | (0xC << DC_bop_SHIFT) | DC_clipdis_enable | 
	       DC_solid_enable | DC_transc_enable;
	    
	    /* use SGRAM block clears if possible */
	    if ( mgaglx.nosgram  ) {
	       cmd |= DC_atype_rstr;
	    } else {
	       cmd |= DC_atype_blk;
	    }	

	    mask &= ~GL_COLOR_BUFFER_BIT;
	    
	    BEGIN_CLIP_LOOP() 
	       {
		  MGADMAGETPTR( 5 );
		  DMAOUTREG(MGAREG_FCOL, mgaPackColor(c[0],c[1],c[2],c[3]));
		  DMAOUTREG(MGAREG_YDSTLEN, (y<<16)|height);
		  DMAOUTREG(MGAREG_FXBNDRY, ((x+width)<<16)|x);
		  DMAOUTREG(MGAREG_DWGCTL+MGAREG_MGA_EXEC, cmd);
		  DMAADVANCE();
	       }
	    END_CLIP_LOOP();
	 }
	 
	 /* depth buffer */
	 if ( (mask & GL_DEPTH_BUFFER_BIT) && ctx->Depth.Mask ) 
	 {
	    mgaUI32 maccess = mmesa->Setup[MGA_SETUP_MACCESS];
	    
	    cmd = (DC_opcod_trap | DC_arzero_enable | DC_sgnzero_enable | 
		   DC_shftzero_enable | (0xC << DC_bop_SHIFT) | 
		   DC_clipdis_enable | DC_solid_enable | DC_transc_enable);
	  
	    /* use SGRAM block clears if possible */
	    if ( mgaglx.nosgram ) {
	       cmd |= DC_atype_rstr;
	    } else {
	       cmd |= DC_atype_blk;
	    }

	    BEGIN_CLIP_LOOP() 
	       {
		  MGADMAGETPTR( 10 );
		  DMAOUTREG(MGAREG_DSTORG,
			    mmesa->Setup[MGA_SETUP_ZORG]);
		  if (DEPTH_BITS==16) 
		     MGA_SET_FIELD(maccess,MA_pwidth_MASK,MA_pwidth_16);
		  else
		     MGA_SET_FIELD(maccess,MA_pwidth_MASK,MA_pwidth_32);
		  DMAOUTREG(MGAREG_MACCESS,maccess);
		  DMAOUTREG(MGAREG_FCOL,zval);
		  DMAOUTREG(MGAREG_YDSTLEN, (y<<16)|height);
		  DMAOUTREG(MGAREG_FXBNDRY, x|((x+width)<<16));
		  DMAOUTREG(MGAREG_DWGCTL+MGAREG_MGA_EXEC, cmd);
		  DMAADVANCE();
	       }
	    END_CLIP_LOOP();
	 }
      }
   } while (0);


   mask &= ~GL_COLOR_BUFFER_BIT;

   if (ctx->Depth.Mask)
      mask &= ~GL_DEPTH_BUFFER_BIT;

   /* restore DSTORG, MACCESS, and DWGCTL before drawing again */
   mmesa->new_state |= MGA_NEW_CONTEXT;

   return mask;
}


