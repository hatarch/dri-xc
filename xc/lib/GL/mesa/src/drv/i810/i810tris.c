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
   GLubyte *tmp = (GLubyte *)&(to->v.color);	\
   tmp[0] = from[2];				\
   tmp[1] = from[1];				\
   tmp[2] = from[0];				\
   tmp[3] = from[3];				\
}

#define I810_SPEC(to, from) {			\
   GLubyte *tmp = (GLubyte *)&(to->v.specular);	\
   tmp[0] = from[2];				\
   tmp[1] = from[1];				\
   tmp[2] = from[0];				\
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


void i810DDTrifuncInit()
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
 * strips, doing rastersetup directly into dma buffers, etc.  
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

#define RENDER_QUAD( v0, v1, v2, v3 )			\
   i810_draw_triangle( imesa, VERT(v0), VERT(v1), VERT(v3) );	\
   i810_draw_triangle( imesa, VERT(v1), VERT(v2), VERT(v3) )

#define INIT(x) i810DDRenderPrimitive( ctx, x )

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
/*                    Choose render functions                         */
/**********************************************************************/


#define POINT_FALLBACK (0)
#define LINE_FALLBACK (DD_LINE_STIPPLE)
#define TRI_FALLBACK (0)
#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET|DD_TRI_UNFILLED)



void i810DDChooseRenderState(GLcontext *ctx)
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;

   if (imesa->Fallback) {
      /* Build software vertices directly.  No acceleration is
       * possible. 
       */
      ctx->Driver.PointsFunc = _swsetup_Points;
      ctx->Driver.LineFunc = _swsetup_Line;
      ctx->Driver.TriangleFunc = _swsetup_Triangle;
      ctx->Driver.QuadFunc = _swsetup_Quad;
      ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
      ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
      
      imesa->renderindex = I810_FALLBACK_BIT;
      return;
   }
    
   if (flags & ANY_RASTER_FLAGS) {
      if (flags & DD_TRI_LIGHT_TWOSIDE)       index |= I810_TWOSIDE_BIT;
      if (flags & DD_TRI_OFFSET)	      index |= I810_OFFSET_BIT;
      if (flags & DD_TRI_UNFILLED)	      index |= I810_UNFILLED_BIT;
   }


   /* Hook in fallbacks for specific primitives.
    */
   if (flags & (POINT_FALLBACK|
		LINE_FALLBACK|
		TRI_FALLBACK|
		DD_TRI_STIPPLE))
   {
      imesa->draw_point = i810_draw_point;
      imesa->draw_line = i810_draw_line;
      imesa->draw_tri = i810_draw_triangle;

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
       
   ctx->Driver.PointsFunc = rast_tab[index].points;
   ctx->Driver.LineFunc = rast_tab[index].line;
   ctx->Driver.TriangleFunc = rast_tab[index].triangle;
   ctx->Driver.QuadFunc = rast_tab[index].quad;
   
   imesa->renderindex = index;
 
   if (imesa->renderindex == 0) {
      ctx->Driver.RenderTabVerts = i810_render_tab_verts;
      ctx->Driver.RenderTabElts = i810_render_tab_elts;
   } else {
      ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
      ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
   }
}



