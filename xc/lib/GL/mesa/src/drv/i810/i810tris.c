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
/* $XFree86: xc/lib/GL/mesa/src/drv/i810/i810tris.c,v 1.5 2000/09/24 13:51:04 alanh Exp $ */

#include <stdio.h>
#include <math.h>

#include "glheader.h"
#include "mtypes.h"
#include "macros.h"

#include "swrast/swrast.h"
#include "swrast_setup/swrast_setup.h"
#include "tnl/t_context.h"
#include "tnl/t_pipeline.h"

#include "i810tris.h"
#include "i810state.h"
#include "i810vb.h"

/* Used in i810tritmp.h
 */
#define I810_COLOR(to, from) {			\
   GLubyte *tmp = (GLubyte *)&(to);		\
   tmp[0] = from[2];				\
   tmp[1] = from[1];				\
   tmp[2] = from[0];				\
   tmp[3] = from[3];				\
}

#define I810_COPY_COLOR(to, from) *(GLuint *)&to = *(GLuint *)&from

#define I810_SPEC(to, from) {			\
   GLubyte *tmp = (GLubyte *)&(to->v.specular);	\
   tmp[0] = from[2];				\
   tmp[1] = from[1];				\
   tmp[2] = from[0];				\
}



void i810_print_vertex( GLcontext *ctx, const i810Vertex *v )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );

   if (imesa->vertsize == 4) {
      fprintf(stderr, "x %f y %f z %f\n", v->v.x, v->v.y, v->v.z);
      fprintf(stderr, "r %d g %d b %d a %d\n", 
	      v->tv.color.red,
	      v->tv.color.green,
	      v->tv.color.blue,
	      v->tv.color.alpha);
   } 
   else {
      fprintf(stderr, "x %f y %f z %f oow %f\n", 
	      v->v.x, v->v.y, v->v.z, v->v.oow);
      fprintf(stderr, "r %d g %d b %d a %d\n", 
	      v->v.color.red,
	      v->v.color.green,
	      v->v.color.blue,
	      v->v.color.alpha);
   }
   
   fprintf(stderr, "\n");
}

#if defined (USE_X86_ASM)
#define EMIT_VERT( j, vb, vertsize, v )		\
   __asm__ __volatile__( "rep ; movsl"		\
			 : "=%c" (j), "=D" (vb)	\
			 : "0" (vertsize), 	\
			   "D" ((long)vb), 	\
			   "S" ((long)v)	\
			 : "esi" )
#else
#define EMIT_VERT( j, vb, vertsize, v )		\
do {						\
   for ( j = 0 ; j < vertsize ; j++ )		\
      vb[j] = v->ui[j];				\
   vb += vertsize;				\
} while (0)
#endif

static void __inline__ i810_draw_triangle( i810ContextPtr imesa,
					   i810VertexPtr v0,
					   i810VertexPtr v1,
					   i810VertexPtr v2 )
{
   GLuint vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, 3 * vertsize );
   int j;

/*     fprintf(stderr, "%s %d\n", __FUNCTION__, vertsize); */
   EMIT_VERT( j, vb, vertsize, v0 );
   EMIT_VERT( j, vb, vertsize, v1 );
   EMIT_VERT( j, vb, vertsize, v2 );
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

/*     fprintf(stderr, "%s %d %d %d %d\n", __FUNCTION__, v0, v1, v2, v3);  */
   EMIT_VERT( j, vb, vertsize, v0 );
   EMIT_VERT( j, vb, vertsize, v1 );
   EMIT_VERT( j, vb, vertsize, v3 );
   EMIT_VERT( j, vb, vertsize, v1 );
   EMIT_VERT( j, vb, vertsize, v2 );
   EMIT_VERT( j, vb, vertsize, v3 );
}


static __inline__ void i810_draw_point( i810ContextPtr imesa,
					i810VertexPtr tmp )
{
   GLfloat sz = imesa->glCtx->Point._Size * .5;
   int vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, 2 * vertsize );
   int j;
   
/*     fprintf(stderr, "%s\n", __FUNCTION__); */

   /* Draw a point as a horizontal line.
    */
   *(float *)&vb[0] = tmp->v.x - sz;
   for (j = 1 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;

   *(float *)&vb[0] = tmp->v.x + sz;
   for (j = 1 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;
}


static __inline__ void i810_draw_line( i810ContextPtr imesa,
				       i810VertexPtr v0,
				       i810VertexPtr v1 )
{
   GLuint vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, 2 * vertsize );
   int j;

/*     fprintf(stderr, "%s\n", __FUNCTION__); */
/*     i810_print_vertex( imesa->glCtx, v0 ); */
/*     i810_print_vertex( imesa->glCtx, v1 ); */

   EMIT_VERT( j, vb, vertsize, v0 );
   EMIT_VERT( j, vb, vertsize, v1 );
}


static void i810_unfilled_tri( GLcontext *ctx, 
			       GLenum mode,
			       GLuint e0, GLuint e1, GLuint e2 )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *ef = VB->EdgeFlag;
   GLubyte *i810verts = (GLubyte *)imesa->verts;
   GLuint shift = imesa->vertex_stride_shift;
   i810Vertex *v0 = (i810Vertex *)(i810verts + (e0 << shift));
   i810Vertex *v1 = (i810Vertex *)(i810verts + (e1 << shift));
   i810Vertex *v2 = (i810Vertex *)(i810verts + (e2 << shift));
   GLuint c[2];
   GLuint s[2];
   GLuint coloroffset = 0;

/*     fprintf(stderr, "%s %s %d %d %d (vertsize %d)\n", __FUNCTION__,  */
/*  	   gl_lookup_enum_by_nr(mode), e0, e1, e2, imesa->vertsize); */

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      coloroffset = (imesa->vertsize == 4) ? 3 : 4;
      I810_COPY_COLOR(c[0], v0->ui[coloroffset]);
      I810_COPY_COLOR(c[1], v1->ui[coloroffset]);
      I810_COPY_COLOR(v0->ui[coloroffset], v2->ui[coloroffset]);
      I810_COPY_COLOR(v1->ui[coloroffset], v2->ui[coloroffset]);

      if (coloroffset == 4) {
	 I810_COPY_COLOR(s[0], v0->v.specular);
	 I810_COPY_COLOR(s[1], v1->v.specular);
	 I810_COPY_COLOR(v0->v.specular, v2->v.specular);
	 I810_COPY_COLOR(v1->v.specular, v2->v.specular);
      }
   }

   if (mode == GL_POINT) {
      i810RasterPrimitive( ctx, GL_POINTS, PR_LINES );
      if (ef[e0]) imesa->draw_point( imesa, v0 ); 
      if (ef[e1]) imesa->draw_point( imesa, v1 ); 
      if (ef[e2]) imesa->draw_point( imesa, v2 ); 
   }
   else {
      i810RasterPrimitive( ctx, GL_LINES, PR_LINES );

      if (imesa->render_primitive == GL_POLYGON) {
	 if (ef[e2]) imesa->draw_line( imesa, v2, v0 ); 
	 if (ef[e0]) imesa->draw_line( imesa, v0, v1 ); 
	 if (ef[e1]) imesa->draw_line( imesa, v1, v2 ); 
      } 
      else {
	 if (ef[e0]) imesa->draw_line( imesa, v0, v1 ); 
	 if (ef[e1]) imesa->draw_line( imesa, v1, v2 ); 
	 if (ef[e2]) imesa->draw_line( imesa, v2, v0 ); 
      }
   }

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      I810_COPY_COLOR(v0->ui[coloroffset], c[0]);
      I810_COPY_COLOR(v1->ui[coloroffset], c[1]);
      if (coloroffset == 4) {
	 I810_COPY_COLOR(v0->v.specular, s[0]);
	 I810_COPY_COLOR(v1->v.specular, s[1]);
      }
   }
}


static void i810_unfilled_quad( GLcontext *ctx, 
				GLenum mode,
				GLuint e0, GLuint e1, 
				GLuint e2, GLuint e3 )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *ef = VB->EdgeFlag;
   GLubyte *i810verts = (GLubyte *)imesa->verts;
   GLuint shift = imesa->vertex_stride_shift;
   i810Vertex *v0 = (i810Vertex *)(i810verts + (e0 << shift));
   i810Vertex *v1 = (i810Vertex *)(i810verts + (e1 << shift));
   i810Vertex *v2 = (i810Vertex *)(i810verts + (e2 << shift));
   i810Vertex *v3 = (i810Vertex *)(i810verts + (e3 << shift));
   GLuint c[3];
   GLuint s[3];
   GLuint coloroffset = 0;

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      coloroffset = (imesa->vertsize == 4) ? 3 : 4;

      I810_COPY_COLOR(c[0], v0->ui[coloroffset]);
      I810_COPY_COLOR(c[1], v1->ui[coloroffset]);
      I810_COPY_COLOR(c[2], v2->ui[coloroffset]);
      I810_COPY_COLOR(v0->ui[coloroffset], v3->ui[coloroffset]);
      I810_COPY_COLOR(v1->ui[coloroffset], v3->ui[coloroffset]);
      I810_COPY_COLOR(v2->ui[coloroffset], v3->ui[coloroffset]);
      
      if (coloroffset == 4) {
	 I810_COPY_COLOR(s[0], v0->v.specular);
	 I810_COPY_COLOR(s[1], v1->v.specular);
	 I810_COPY_COLOR(s[2], v2->v.specular);
	 I810_COPY_COLOR(v0->v.specular, v3->v.specular);
	 I810_COPY_COLOR(v1->v.specular, v3->v.specular);
	 I810_COPY_COLOR(v2->v.specular, v3->v.specular);
      }
   }

   if (mode == GL_POINT) {
      if (imesa->reduced_primitive != GL_POINTS)
	 i810RasterPrimitive( ctx, GL_POINTS, PR_LINES );

      if (ef[e0]) imesa->draw_point( imesa, v0 ); 
      if (ef[e1]) imesa->draw_point( imesa, v1 ); 
      if (ef[e2]) imesa->draw_point( imesa, v2 ); 
      if (ef[e3]) imesa->draw_point( imesa, v3 ); 
   }
   else {
      if (imesa->reduced_primitive != GL_LINES)
	 i810RasterPrimitive( ctx, GL_LINES, PR_LINES );

      if (ef[e0]) imesa->draw_line( imesa, v0, v1 ); 
      if (ef[e1]) imesa->draw_line( imesa, v1, v2 ); 
      if (ef[e2]) imesa->draw_line( imesa, v2, v3 ); 
      if (ef[e3]) imesa->draw_line( imesa, v3, v0 ); 
   }

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      I810_COPY_COLOR(v0->ui[coloroffset], c[0]);
      I810_COPY_COLOR(v1->ui[coloroffset], c[1]);
      I810_COPY_COLOR(v2->ui[coloroffset], c[2]);
      if (coloroffset == 4) {
	 I810_COPY_COLOR(v0->v.specular, s[0]);
	 I810_COPY_COLOR(v1->v.specular, s[1]);
	 I810_COPY_COLOR(v2->v.specular, s[2]);
      }
   }
}



static struct {
   points_func	        points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[I810_MAX_TRIFUNC];


#define IND (0)
#define TAG(x) x
#include "i810tritmp.h"

#define IND (I810_OFFSET_BIT)
#define TAG(x) x##_offset
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT|I810_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "i810tritmp.h"

#define IND (I810_UNFILLED_BIT)
#define TAG(x) x##_unfilled
#include "i810tritmp.h"

#define IND (I810_OFFSET_BIT|I810_UNFILLED_BIT)
#define TAG(x) x##_offset_unfilled
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT|I810_UNFILLED_BIT)
#define TAG(x) x##_twoside_unfilled
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT|I810_OFFSET_BIT|I810_UNFILLED_BIT)
#define TAG(x) x##_twoside_offset_unfilled
#include "i810tritmp.h"

#define IND (I810_FALLBACK_BIT)
#define TAG(x) x##_fallback
#include "i810tritmp.h"

#define IND (I810_OFFSET_BIT|I810_FALLBACK_BIT)
#define TAG(x) x##_offset_fallback
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT|I810_FALLBACK_BIT)
#define TAG(x) x##_twoside_fallback
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT|I810_OFFSET_BIT|I810_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_fallback
#include "i810tritmp.h"

#define IND (I810_UNFILLED_BIT|I810_FALLBACK_BIT)
#define TAG(x) x##_unfilled_fallback
#include "i810tritmp.h"

#define IND (I810_OFFSET_BIT|I810_UNFILLED_BIT|I810_FALLBACK_BIT)
#define TAG(x) x##_offset_unfilled_fallback
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT|I810_UNFILLED_BIT|I810_FALLBACK_BIT)
#define TAG(x) x##_twoside_unfilled_fallback
#include "i810tritmp.h"

#define IND (I810_TWOSIDE_BIT|I810_OFFSET_BIT|I810_UNFILLED_BIT| \
	     I810_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_unfilled_fallback
#include "i810tritmp.h"


void i810TrifuncInit()
{
   init();
   init_offset();
   init_twoside();
   init_twoside_offset();
   init_unfilled();
   init_offset_unfilled();
   init_twoside_unfilled();
   init_twoside_offset_unfilled();
   init_fallback();
   init_offset_fallback();
   init_twoside_fallback();
   init_twoside_offset_fallback();
   init_unfilled_fallback();
   init_offset_unfilled_fallback();
   init_twoside_unfilled_fallback();
   init_twoside_offset_unfilled_fallback();
}




/* Build an SWvertex from an i810Vertex.  This is workable because in
 * states where the GrVertex is insufficent (eg seperate-specular),
 * the driver initiates a total fallback, and builds SWvertices
 * directly -- it recognizes that it will never have use for the
 * i810Vertex. 
 *
 * This code is hit only when a mix of accelerated and unaccelerated
 * primitives are being drawn, and only for the unaccelerated
 * primitives. 
 */
static void 
i810_translate_vertex(GLcontext *ctx, const i810Vertex *src, SWvertex *dst)
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   
   if (imesa->vertsize == 4) {
      dst->win[0] =   src->tv.x + .5;
      dst->win[1] = - src->tv.y + imesa->driDrawable->h - .5;
      dst->win[2] =   src->tv.z * (GLfloat)0x10000;
      dst->win[3] =   1.0;
      
      dst->color[0] = src->tv.color.red;
      dst->color[1] = src->tv.color.green;
      dst->color[2] = src->tv.color.blue;
      dst->color[3] = src->tv.color.alpha;
   } 
   else {
      dst->win[0] =   src->v.x + .5;
      dst->win[1] = - src->v.y + imesa->driDrawable->h - .5;
      dst->win[2] =   src->v.z * (GLfloat)0x10000;
      dst->win[3] =   src->v.oow;

      if (imesa->Setup[I810_CTXREG_VF] & VF_RGBA_ENABLE) {
	 dst->color[0] = src->v.color.red;
	 dst->color[1] = src->v.color.green;
	 dst->color[2] = src->v.color.blue;
	 dst->color[3] = src->v.color.alpha;
	 
	 dst->specular[0] = src->v.specular.red;
	 dst->specular[1] = src->v.specular.green;
	 dst->specular[2] = src->v.specular.blue;
      
	 dst->fog = src->v.color.alpha/255.0;

	 dst->texcoord[0][0] = src->v.tu0;
	 dst->texcoord[0][1] = src->v.tv0;
	 dst->texcoord[0][3] = 1.0;
	 
	 dst->texcoord[1][0] = src->v.tu1;
	 dst->texcoord[1][1] = src->v.tv1;
	 dst->texcoord[1][3] = 1.0;
      } else {
	 dst->fog = 0.0;

	 dst->texcoord[0][0] = src->cv.tu0;
	 dst->texcoord[0][1] = src->cv.tv0;
	 dst->texcoord[0][3] = 1.0;
	 
	 dst->texcoord[1][0] = src->cv.tu1;
	 dst->texcoord[1][1] = src->cv.tv1;
	 dst->texcoord[1][3] = 1.0;
      }
   }

   dst->pointSize = ctx->Point._Size;
}


static void 
i810_fallback_tri( i810ContextPtr imesa, 
		   i810Vertex *v0, 
		   i810Vertex *v1, 
		   i810Vertex *v2 )
{
   GLcontext *ctx = imesa->glCtx;
   SWvertex v[3];
   i810_translate_vertex( ctx, v0, &v[0] );
   i810_translate_vertex( ctx, v1, &v[1] );
   i810_translate_vertex( ctx, v2, &v[2] );
   _swrast_Triangle( ctx, &v[0], &v[1], &v[2] );
}


static void 
i810_fallback_line( i810ContextPtr imesa,
		    i810Vertex *v0,
		    i810Vertex *v1 )
{
   GLcontext *ctx = imesa->glCtx;
   SWvertex v[2];
   i810_translate_vertex( ctx, v0, &v[0] );
   i810_translate_vertex( ctx, v1, &v[1] );
   _swrast_Line( ctx, &v[0], &v[1] );
}


static void 
i810_fallback_point( i810ContextPtr imesa, 
		     i810Vertex *v0 )
{
   GLcontext *ctx = imesa->glCtx;
   SWvertex v[1];
   i810_translate_vertex( ctx, v0, &v[0] );
   _swrast_Point( ctx, &v[0] );
}



/**********************************************************************/
/*                 Render whole begin/end objects                     */
/**********************************************************************/


/* Accelerate vertex buffer rendering when renderindex == 0 and
 * there is no clipping.
 *
 * Could take this a *lot* further by emiting strips directly as
 * strips, doing rastersetup directly into dma buffers, etc.  See
 * i810render.c for an implementation.
 */


/* Vertices, no clipping.
 */
#define VERT(x) (i810Vertex *)(vertptr + ((x)<<vertshift))

#define RENDER_POINTS( start, count )		\
   for ( ; start < count ; start++)		\
      i810_draw_point( imesa, VERT(ELT(start)) );

#define RENDER_LINE( v0, v1 ) \
   i810_draw_line( imesa, VERT(v0), VERT(v1) )

#define RENDER_TRI( v0, v1, v2 )  \
   i810_draw_triangle( imesa, VERT(v0), VERT(v1), VERT(v2) )

#define RENDER_QUAD( v0, v1, v2, v3 ) \
   i810_draw_quad( imesa, VERT(v0), VERT(v1), VERT(v2), VERT(v3) )


#define INIT(x) i810RenderPrimitive( ctx, x )

#define LOCAL_VARS						\
    i810ContextPtr imesa = I810_CONTEXT(ctx);			\
    GLubyte *vertptr = (GLubyte *)imesa->verts;			\
    const GLuint vertshift = imesa->vertex_stride_shift;       	\
    const GLuint * const elt = TNL_CONTEXT(ctx)->vb.Elts;	\
    (void) elt;

#define RESET_STIPPLE 
#define RESET_OCCLUSION 
#define PRESERVE_VB_DEFS

/* Verts, no clipping.
 */
#define ELT(x) x
#define TAG(x) i810_##x##_verts
#include "tnl/t_vb_rendertmp.h"


/* Elts, no clipping.
 */
#undef ELT
#undef TAG
#define TAG(x) i810_##x##_elts
#define ELT(x) elt[x]
#include "tnl/t_vb_rendertmp.h"



/**********************************************************************/
/*                   Render clipped primitives                        */
/**********************************************************************/



void i810RenderClippedPoly( GLcontext *ctx, const GLuint *elts, GLuint n )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLuint prim = imesa->render_primitive;

   if (ctx->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderProjectInterpVerts( ctx );

   /* Render the new vertices as an unclipped polygon. 
    */
   {
      GLuint *tmp = VB->Elts;
      VB->Elts = (GLuint *)elts;
      ctx->Driver.RenderTabElts[GL_POLYGON]( ctx, 0, n, PRIM_BEGIN|PRIM_END );
      VB->Elts = tmp;
   }

   /* Restore the render primitive
    */
   if (prim != GL_POLYGON)
      ctx->Driver.RenderPrimitive( ctx, prim );
}

void i810RenderClippedLine( GLcontext *ctx, GLuint ii, GLuint jj )
{
   if (ctx->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderProjectInterpVerts( ctx );
   ctx->Driver.LineFunc( ctx, ii, jj );
}

static void i810FastRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				       GLuint n )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   GLuint vertsize = imesa->vertsize;
   GLuint *vb = i810AllocDwordsInline( imesa, (n-2) * 3 * vertsize );
   GLubyte *vertptr = (GLubyte *)imesa->verts;			
   const GLuint vertshift = imesa->vertex_stride_shift;       	
   const GLuint *start = (const GLuint *)VERT(elts[0]);
   int i,j;

   for (i = 2 ; i < n ; i++) {
      EMIT_VERT( j, vb, vertsize, start );
      EMIT_VERT( j, vb, vertsize, VERT(elts[i-1]) );
      EMIT_VERT( j, vb, vertsize, VERT(elts[i]) );
   }
}

/**********************************************************************/
/*                    Choose render functions                         */
/**********************************************************************/


#define POINT_FALLBACK (0)
#define LINE_FALLBACK (DD_LINE_STIPPLE)
#define TRI_FALLBACK (0)
#define ANY_FALLBACK_FLAGS (POINT_FALLBACK|LINE_FALLBACK|TRI_FALLBACK)
#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET|DD_TRI_UNFILLED)



void i810ChooseRenderState(GLcontext *ctx)
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;

   if (flags & (ANY_FALLBACK_FLAGS|ANY_RASTER_FLAGS)) {
      if (flags & ANY_RASTER_FLAGS) {
	 if (flags & DD_TRI_LIGHT_TWOSIDE)    index |= I810_TWOSIDE_BIT;
	 if (flags & DD_TRI_OFFSET)	      index |= I810_OFFSET_BIT;
	 if (flags & DD_TRI_UNFILLED)	      index |= I810_UNFILLED_BIT;
      }

      imesa->draw_point = i810_draw_point;
      imesa->draw_line = i810_draw_line;
      imesa->draw_tri = i810_draw_triangle;

      /* Hook in fallbacks for specific primitives.
       */
      if (flags & (POINT_FALLBACK|
		   LINE_FALLBACK|
		   TRI_FALLBACK|
		   DD_TRI_STIPPLE))
      {
	 if (flags & POINT_FALLBACK) 
	    imesa->draw_point = i810_fallback_point;
	 
	 if (flags & LINE_FALLBACK) 
	    imesa->draw_line = i810_fallback_line;
	 
	 if (flags & TRI_FALLBACK) 
	    imesa->draw_tri = i810_fallback_tri;
	 
	 if ((flags & DD_TRI_STIPPLE) && !imesa->stipple_in_hw)
	    imesa->draw_tri = i810_fallback_tri;
      
	 index |= I810_FALLBACK_BIT;
      }
   }

   if (imesa->renderindex != index) {
      imesa->renderindex = index;

      ctx->Driver.PointsFunc = rast_tab[index].points;
      ctx->Driver.LineFunc = rast_tab[index].line;
      ctx->Driver.TriangleFunc = rast_tab[index].triangle;
      ctx->Driver.QuadFunc = rast_tab[index].quad;
         
      if (index == 0) {
	 ctx->Driver.RenderTabVerts = i810_render_tab_verts;
	 ctx->Driver.RenderTabElts = i810_render_tab_elts;
	 ctx->Driver.RenderClippedLine = line; /* from tritmp.h */
	 ctx->Driver.RenderClippedPolygon = i810FastRenderClippedPoly;
      } else {
	 ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
	 ctx->Driver.RenderClippedLine = i810RenderClippedLine;
	 ctx->Driver.RenderClippedPolygon = i810RenderClippedPoly;
      }
   }
}

static GLenum reduced_prim[GL_POLYGON+1] = {
   GL_POINTS,
   GL_LINES,
   GL_LINES,
   GL_LINES,
   GL_TRIANGLES,
   GL_TRIANGLES,
   GL_TRIANGLES,
   GL_TRIANGLES,
   GL_TRIANGLES,
   GL_TRIANGLES
};

static GLuint hw_prim[GL_POLYGON+1] = {
   PR_LINES,
   PR_LINES,
   PR_LINES,
   PR_LINES,
   PR_TRIANGLES,
   PR_TRIANGLES,
   PR_TRIANGLES,
   PR_TRIANGLES,
   PR_TRIANGLES,
   PR_TRIANGLES
};




/* Determine the rasterized primitive when not drawing unfilled 
 * polygons.
 *
 * Used only for the default render stage which always decomposes
 * primitives to trianges/lines/points.  For the accelerated stage,
 * which renders strips as strips, the equivalent calculations are
 * performed in i810render.c.
 */
void i810RenderPrimitive( GLcontext *ctx, GLenum prim )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint rprim = reduced_prim[prim];

   imesa->render_primitive = prim;

   if (rprim == GL_TRIANGLES && (ctx->_TriangleCaps & DD_TRI_UNFILLED))
      return;
       
   if (imesa->reduced_primitive != rprim ||
       hw_prim[prim] != imesa->hw_primitive) {
      i810RasterPrimitive( ctx, rprim, hw_prim[prim] );
   }
}

void i810RenderStart( GLcontext *ctx )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint new_state = imesa->new_state;

   if (new_state) {
      if (imesa->new_state & _NEW_TEXTURE) {
	 i810UpdateTextureState( ctx );
	 if (imesa->Fallback) {
	    _swsetup_RenderStart( ctx );
	    return;
	 }
      }
    
      if (imesa->new_state & _I810_NEW_RASTERSETUP)
	 ctx->Driver.BuildProjectedVertices = i810ValidateBuildProjVerts;
      
      if (imesa->new_state & _I810_NEW_RENDERSTATE)
	 i810ChooseRenderState( ctx );
      
      imesa->new_state = 0;
   }

   /* If using old interp, may need to import data, etc.
    */
   if (ctx->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderStart( ctx );

   ASSERT(!imesa->Fallback);
}

void i810RenderFinish( GLcontext *ctx )
{
   _swrast_flush( ctx );
}

