/*
 * GLX Hardware Device Driver for Matrox Millenium G200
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
/* $XFree86: xc/lib/GL/mesa/src/drv/mga/mgatris.h,v 1.4 2000/08/28 02:43:12 tsi Exp $ */

#ifndef MGATIS_INC
#define MGATIS_INC

#include "types.h"
#include "mgaioctl.h"

extern void mgaDDChooseRenderState(GLcontext *ctx);
extern void mgaDDTrifuncInit( void );


#define MGA_FLAT_BIT	    0x1
#define MGA_OFFSET_BIT	    0x2	
#define MGA_TWOSIDE_BIT	    0x4	
#define MGA_NODRAW_BIT	    0x8
#define MGA_FALLBACK_BIT    0x10

static __inline void mga_draw_triangle( mgaContextPtr mmesa,
				      mgaVertex *v0, 
				      mgaVertex *v1, 
				      mgaVertex *v2 )
{
   GLuint vertsize = mmesa->vertsize;
   GLuint *wv = mgaAllocVertexDwordsInline( mmesa, 3 * vertsize );
   int j;

#if defined (USE_X86_ASM)
   /* GTH: We can safely assume the vertex stride is some number of
    * dwords, and thus a "rep movsd" is okay.  The vb pointer is
    * automagically updated with this instruction, so we don't have
    * to manually take care of incrementing it.
    */
      __asm__ __volatile__( "rep ; movsl"
			    : "=%c" (j)
			    : "0" (vertsize), "D" ((long)wv), "S" ((long)v0)
			    : "memory" );
      __asm__ __volatile__( "rep ; movsl"
			    : "=%c" (j)
			    : "0" (vertsize), "S" ((long)v1)
			    : "memory" );
      __asm__ __volatile__( "rep ; movsl"
			    : "=%c" (j)
			    : "0" (vertsize), "S" ((long)v2)
			    : "memory" );
#else
   {
      for (j = 0 ; j < vertsize ; j++) 
	 wv[j] = v0->ui[j];

      wv += vertsize;
      for (j = 0 ; j < vertsize ; j++) 
	 wv[j] = v1->ui[j];

      wv += vertsize;
      for (j = 0 ; j < vertsize ; j++) 
	 wv[j] = v2->ui[j];
   }
#endif
}

#if 0
static __inline void mga_draw_point( mgaContextPtr mmesa,
				   mgaVertex *tmp, const float sz )
{
   GLuint vertsize = mmesa->vertsize - 2;
   GLfloat *wv = (GLfloat *)mgaAllocVertexDwords( mmesa, 6*vertsize);
   GLuint *v0 = ((GLuint *)tmp) + 2;
   const float x = tmp->v.x, y = tmp->v.y;
   int j;


   wv[0] = x + sz;
   wv[1] = y + sz;
   wv += 2;
   __asm__ __volatile__( "rep ; movsl"
			 : "=%c" (j), "=D" (wv)
			 : "0" (vertsize), "D" ((long)(wv)), "S" ((long)v0)
			 : "esi"  );

   wv[0] = x - sz;
   wv[1] = y + sz;
   wv += 2;
   __asm__ __volatile__( "rep ; movsl"
			 : "=%c" (j), "=D" (wv)
			 : "0" (vertsize), "D" ((long)(wv)), "S" ((long)v0)
			 : "esi"  );

   wv[0] = x - sz;
   wv[1] = y - sz;
   wv += 2;
   __asm__ __volatile__( "rep ; movsl"
			 : "=%c" (j), "=D" (wv)
			 : "0" (vertsize), "D" ((long)(wv)), "S" ((long)v0)
			 : "esi"  );

   wv[0] = x - sz;
   wv[1] = y - sz;
   wv += 2;
   __asm__ __volatile__( "rep ; movsl"
			 : "=%c" (j), "=D" (wv)
			 : "0" (vertsize), "D" ((long)(wv)), "S" ((long)v0)
			 : "esi"  );

   wv[0] = x + sz;
   wv[1] = y - sz;
   wv += 2;

   __asm__ __volatile__( "rep ; movsl"
			 : "=%c" (j), "=D" (wv)
			 : "0" (vertsize), "D" ((long)(wv)), "S" ((long)v0)
			 : "esi"  );

   wv[0] = x + sz;
   wv[1] = y + sz;
   wv += 2;
   __asm__ __volatile__( "rep ; movsl"
			 : "=%c" (j), "=D" (wv)
			 : "0" (vertsize), "D" ((long)(wv)), "S" ((long)v0)
			 : "esi"  );

}
#else
static __inline void mga_draw_point( mgaContextPtr mmesa,
				   mgaVertex *tmp, float sz )
{
   GLuint vertsize = mmesa->vertsize;
   GLuint *wv = mgaAllocVertexDwords( mmesa, 6*vertsize);
   const float x = tmp->v.x, y = tmp->v.y;
   int j;

   *(float *)&wv[0] = x - sz;
   *(float *)&wv[1] = y - sz;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x + sz;
   *(float *)&wv[1] = y - sz;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x + sz;
   *(float *)&wv[1] = y + sz;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x + sz;
   *(float *)&wv[1] = y + sz;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x - sz;
   *(float *)&wv[1] = y + sz;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x - sz;
   *(float *)&wv[1] = y - sz;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp->ui[j];
}
#endif

static __inline void mga_draw_line( mgaContextPtr mmesa,
				  const mgaVertex *tmp0, 
				  const mgaVertex *tmp1,
				  float width )
{
   GLuint vertsize = mmesa->vertsize;
   GLuint *wv = mgaAllocVertexDwords( mmesa, 6 * vertsize );
   const float x0 = tmp0->v.x, y0 = tmp0->v.y;
   const float x1 = tmp1->v.x, y1 = tmp1->v.y;
   const float dx = x0 - x1;
   const float dy = y0 - y1;
   float ix, iy;
   int j;


   ix = width * .5; iy = 0;
  
   if ((ix<.5) && (ix>0.1)) ix = .5; /* I want to see lines with width
                                        0.5 also */
  
   if (dx * dx > dy * dy) {
      iy = ix; ix = 0;
   }
  
   *(float *)&wv[0] = x0 - ix;
   *(float *)&wv[1] = y0 - iy;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp0->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x1 + ix;
   *(float *)&wv[1] = y1 + iy;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp1->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x0 + ix;
   *(float *)&wv[1] = y0 + iy;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp0->ui[j];
   wv += vertsize;
	 
   *(float *)&wv[0] = x0 - ix;
   *(float *)&wv[1] = y0 - iy;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp0->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x1 - ix;
   *(float *)&wv[1] = y1 - iy;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp1->ui[j];
   wv += vertsize;

   *(float *)&wv[0] = x1 + ix;
   *(float *)&wv[1] = y1 + iy;
   for (j = 2 ; j < vertsize ; j++) 
      wv[j] = tmp1->ui[j];
   wv += vertsize;
}




#endif
