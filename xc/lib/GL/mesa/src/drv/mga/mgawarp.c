/*
 * GLX Hardware Device Driver for Matrox G200/G400
 * warp engine interface
 * Copyright (c) 1999 Ralph Giles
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
 * MATROX GRAPHICS INC., OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM, 
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR 
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE 
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 * 
 * original by Ralph Giles <giles@ashlu.bc.ca> 1999 July 27
 * 
 */

#include "mgacommon.h"
#include "warp.h"	/* matrox microcode */
#include "mgawarp.h"
#include "os.h" /* ErrorF */
#include "mm.h"
#include "mgadma.h"
#include "mgadirect.h"
#include "mgalog.h"
#include "glx_config.h"
#include <assert.h>
#include <stdlib.h>
#include "mgalib.h"

#include "xsmesaP.h"

/* The warp microcode routines are defined separately in warp.h
 * these get loaded into the setup engine(s) to do the triangle
 * transforms. the extension specifies the enabled path:
 *
 *  t is for single-stage textured
 *  t2 is for two-stage textured (G400 only)
 *  g is for Gouraud color interpolation (always on)
 *  z for Z buffer interpolated
 *  s is for specular hilight
 *  a is for alpha blended (?)
 *  f is for fogged
 *
 *  fill in null values in the vertex structure for features you're
 *  not using.
 */

/*
  Warp microcode stuff - The array is large because the ordering of
  the flags used to index it isn't appropriate - fix this.
*/
static struct {
  void *Physaddr;  /* Phys addr for bus mastering, zero for direct access */
  void *Virtaddr;  /* Virt addr for direct access, unused for bus mastering */
  int size;        /* only for direct access */
} mgaWarpIndex[0x80];







/* Flush the current buffer of warp vertices.  Called before any before
 * any rasterization state change, and when flushing dma.
 */
void mgaWarpFinishSerie( void ) 
{
   mgaUI32 *start = mgaglx.warp_serieStart;
   mgaUI32 *pos = (dma_buffer->virtualAddress + 
		   dma_buffer->maxPrimaryDwords + 
		   dma_buffer->secondaryDwords);

   if ( start && pos > start ) {
      mgaglx.warp_serieStart = pos;
      mgaSecondaryDma( TT_VERTEX, start, pos - start );
   }
}





void mgaWarpUpdateState( GLcontext *ctx )
{
   mgaContextPtr mmesa = MGA_CONTEXT( ctx );
   int index = mmesa->setupindex;
 
   index &= ~(MGA_WIN_BIT|MGA_TEX0_BIT|MGA_RGBA_BIT);
   index |= (mgaglx.warp_residual_pipe & MGA_ALPHA_BIT);
   mgaglx.warp_residual_pipe |= index;

   if (mgaglx.warp_no_pipe_swaps)
      index = MGA_WARP_TGZA;

   /* Select new WARP pipe and set warp pipe options */
   if (index != mgaglx.warp_index)
   {
      void *code;
      DMALOCALS;

      mgaWarpFinishSerie();

      mgaMsg( 15, "Switching to warp pipe %i\n", index );
      
      if (0) mgaPrintSetupFlags("setting warp pipe", index); 

      mgaglx.warp_index = index;

      code = mgaWarpIndex[index].Physaddr;

      if (!code) {
	 mgaPrintSetupFlags("Invalid warp code selected", index);

	 code = mgaWarpIndex[0].Physaddr;

	 if (!code) { 
	    fprintf(stderr, "No warp pipes loaded?\n");
	    exit(1);
	 }
      } 

      MGADMAGETPTR(100);
     
      if (MGA_IS_G200()) { 
	 DMAOUTREG(MGAREG_WIADDR, WIA_wmode_suspend);
	 DMAOUTREG(MGAREG_WVRTXSZ, 7);
	 DMAOUTREG(MGAREG_WFLAG, 0);  // FIXME! Read before write ?
	 DMAOUTREG(0x2d00 + 24*4, 0); // tex w/h
    
	 DMAOUTREG(0x2d00 + 25*4, 0x100);
	 DMAOUTREG(0x2d00 + 34*4, 0); // tex w/h
	 DMAOUTREG(0x2d00 + 42*4, 0xFFFF);
	 DMAOUTREG(0x2d00 + 60*4, 0xFFFF);

	 /* Attention! dma pading required due to hw bug (see specs) */
	 DMAOUTREG(MGAREG_DMAPAD, 0xffffffff);
	 DMAOUTREG(MGAREG_DMAPAD, 0xffffffff);
	 DMAOUTREG(MGAREG_DMAPAD, 0xffffffff);
	 DMAOUTREG(MGAREG_WIADDR,(unsigned long)(code) | WIA_wmode_start |
		   (mgaglx.use_agp ? WIA_wagp_agp : WIA_wagp_pci));
      }
      else {
	 float fParam = 12800.0f;

	 DMAOUTREG(MGAREG_WIADDR2, WIA_wmode_suspend);

	 if (index & MGA_TEX1_BIT) {
	    DMAOUTREG(MGAREG_WVRTXSZ, 0x00001e09);
	    DMAOUTREG(MGAREG_WACCEPTSEQ, 0x1e000000);
	 } else {
	    DMAOUTREG(MGAREG_WVRTXSZ, 0x00001807);
	    DMAOUTREG(MGAREG_WACCEPTSEQ, 0x18000000);
	 }

	 DMAOUTREG(MGAREG_WFLAG, 0);
	 DMAOUTREG(MGAREG_WFLAG1, 0);
       
	 DMAOUTREG(0x2d00 + 56*4, *((mgaUI32 *)(&fParam)));
	 DMAOUTREG(MGAREG_DMAPAD, 0);
	 DMAOUTREG(MGAREG_DMAPAD, 0);

	 /* Perhaps only the registers for the Tex Stage 1 should
	  * be set on the microcode that does multitex, however it
	  * makes no difference :(
	  */       
	 DMAOUTREG(0x2d00 + 49*4, 0);  /* Tex stage 0 */
	 DMAOUTREG(0x2d00 + 57*4, 0);  /* Tex stage 0 */
	 DMAOUTREG(0x2d00 + 53*4, 0);  /* Tex stage 1 */
	 DMAOUTREG(0x2d00 + 61*4, 0);  /* Tex stage 1 */

	 DMAOUTREG(0x2d00 + 54*4, 0x40); /* Tex stage 0 : w */
	 DMAOUTREG(0x2d00 + 62*4, 0x40); /* Tex stage 0 : h */
	 DMAOUTREG(0x2d00 + 52*4, 0x40); /* Tex stage 1 : w */
	 DMAOUTREG(0x2d00 + 60*4, 0x40); /* Tex stage 1 : h */
       
	 /* Attention! dma pading required due to hw bug (see specs) */
	 DMAOUTREG(MGAREG_DMAPAD, 0xffffffff);
	 DMAOUTREG(MGAREG_DMAPAD, 0xffffffff);
	 DMAOUTREG(MGAREG_DMAPAD, 0xffffffff);
	 DMAOUTREG(MGAREG_WIADDR2,(unsigned long)(code) | WIA_wmode_start |
		   (mgaglx.use_agp ? WIA_wagp_agp : WIA_wagp_pci));
      }
      DMAADVANCE();

      mmesa->new_state |= MGA_NEW_WARP;
   }
}


int mgaWarpInit(void)
{
   mgaglx.warp_serieStart = 0;
   mgaglx.warp_index = -1;	
}
