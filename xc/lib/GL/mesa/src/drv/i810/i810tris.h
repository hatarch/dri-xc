/*
 * GLX Hardware Device Driver for Intel i810
 * Copyright (C) 1999 Keith Whitwell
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
 * KEITH WHITWELL, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 *
 */
/* $XFree86: xc/lib/GL/mesa/src/drv/i810/i810tris.h,v 1.8 2000/12/04 19:21:43 dawes Exp $ */

#ifndef I810TRIS_INC
#define I810TRIS_INC

#include "mtypes.h"
#include "i810ioctl.h"
#include "i810vb.h"

extern void i810PrintRenderState( const char *msg, GLuint state );
extern void i810DDChooseRenderState( GLcontext *ctx );
extern void i810DDTrifuncInit( void );


#define I810_UNFILLED_BIT    0x1
#define I810_OFFSET_BIT	     0x2
#define I810_TWOSIDE_BIT     0x4
#define I810_FALLBACK_BIT    0x8
#define I810_MAX_TRIFUNC     0x10


static void __inline__ i810_draw_triangle( i810ContextPtr imesa,
					   i810VertexPtr v0,
					   i810VertexPtr v1,
					   i810VertexPtr v2 )
{
   GLuint vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, 3 * vertsize );
   int j;

#if defined(USE_X86_ASM)
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v0)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v1)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v2)
			  : "esi" );
#else
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v0->ui[j];

   vb += vertsize;
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v1->ui[j];

   vb += vertsize;
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v2->ui[j];
#endif
}


static void __inline__ i810_draw_quad( i810ContextPtr imesa,
				       i810VertexPtr v0,
				       i810VertexPtr v1,
				       i810VertexPtr v2,
				       i810VertexPtr v3 )
{
   GLuint vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, 6 * vertsize );
   int j;

#if defined(USE_X86_ASM)
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v0)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v1)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v3)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v1)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v2)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v3)
			  : "esi" );
#else
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v0->ui[j];

   vb += vertsize;
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v1->ui[j];

   vb += vertsize;
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v2->ui[j];
#endif
}


static void __inline__ i810_emit_vertices( i810ContextPtr imesa,
					   const GLuint *elts,
					   GLuint count )
{
   GLuint vertsize = imesa->vertsize;
   GLuint shift = imesa->vertex_stride_shift;
   GLubyte *i810verts = (GLubyte *)imesa->verts;
   GLuint *vb = i810AllocDwordsInline( imesa, count * vertsize );
   int i, j;

   for (i = 0 ; i < count ; i++ ) {
      GLuint *ui = (GLuint *)(i810verts + (elts[i] << shift));
#if defined(USE_X86_ASM)
      __asm__ __volatile__( "rep ; movsl"
			    : "=%c" (j), "=D" (vb)
			    : "0" (vertsize), "D" ((long)vb), "S" ((long)ui)
			    : "esi" );
#else
      for (j = 0 ; j < vertsize ; j++)
	 vb[j] = ui[j];
      vb += vertsize;
#endif
   }

}


static __inline__ void i810_draw_point( i810ContextPtr imesa,
					i810VertexPtr tmp )
{
   GLfloat sz = imesa->glCtx->Point._Size * .5;
   int vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, 6 * vertsize );
   int j;

   *(float *)&vb[0] = tmp->v.x - sz;
   *(float *)&vb[1] = tmp->v.y - sz;
   for (j = 2 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;

   *(float *)&vb[0] = tmp->v.x + sz;
   *(float *)&vb[1] = tmp->v.y - sz;
   for (j = 2 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;

   *(float *)&vb[0] = tmp->v.x + sz;
   *(float *)&vb[1] = tmp->v.y + sz;
   for (j = 2 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;

   *(float *)&vb[0] = tmp->v.x + sz;
   *(float *)&vb[1] = tmp->v.y + sz;
   for (j = 2 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;

   *(float *)&vb[0] = tmp->v.x - sz;
   *(float *)&vb[1] = tmp->v.y + sz;
   for (j = 2 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;

   *(float *)&vb[0] = tmp->v.x - sz;
   *(float *)&vb[1] = tmp->v.y - sz;
   for (j = 2 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
}


static __inline__ void i810_draw_line( i810ContextPtr imesa,
				       i810VertexPtr v0,
				       i810VertexPtr v1 )
{
   GLuint vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, 2 * vertsize );
   int j;

#if defined(USE_X86_ASM)
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v0)
			  : "esi" );
    __asm__ __volatile__( "rep ; movsl"
			  : "=%c" (j), "=D" (vb)
			  : "0" (vertsize), "D" ((long)vb), "S" ((long)v1)
			  : "esi" );
#else
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v0->ui[j];

   vb += vertsize;
   for (j = 0 ; j < vertsize ; j++)
      vb[j] = v1->ui[j];
#endif
}


#define _I810_NEW_RENDERSTATE (_I810_NEW_FALLBACK |		\
			       _DD_NEW_LINE_STIPPLE |		\
			       _DD_NEW_TRI_UNFILLED |		\
			       _DD_NEW_TRI_LIGHT_TWOSIDE |	\
			       _DD_NEW_TRI_OFFSET |		\
			       _DD_NEW_TRI_STIPPLE |		\
			       _NEW_POLYGONSTIPPLE)



#endif
