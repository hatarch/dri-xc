/* $XFree86$ */
/**************************************************************************

Copyright 2000, 2001 ATI Technologies Inc., Ontario, Canada, and
                     VA Linux Systems Inc., Fremont, California.

All Rights Reserved.

Permission is hereby granted, free of charge, to any person obtaining a
copy of this software and associated documentation files (the "Software"),
to deal in the Software without restriction, including without limitation
on the rights to use, copy, modify, merge, publish, distribute, sub
license, and/or sell copies of the Software, and to permit persons to whom
the Software is furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice (including the next
paragraph) shall be included in all copies or substantial portions of the
Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT. IN NO EVENT SHALL
ATI, VA LINUX SYSTEMS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Keith Whitwell <keithw@valinux.com>
 *
 */

#include <stdio.h>
#include <math.h>

#include "glheader.h"
#include "mtypes.h"
#include "macros.h"

#include "swrast/swrast.h"
#include "swrast_setup/swrast_setup.h"
#include "tnl/t_context.h"
#include "tnl/t_pipeline.h"

#include "radeon_tris.h"
#include "radeon_state.h"
#include "radeon_vb.h"

/* Used in radeontritmp.h
 */
#define RADEON_COLOR( to, from )		\
do {						\
   *(GLuint *)(to) = *(GLuint *)(from);		\
} while (0)

#define RADEON_SPEC(to, from) {			\
   GLubyte *tmp = (GLubyte *)&(to->v.specular);	\
   tmp[0] = from[0];				\
   tmp[1] = from[1];				\
   tmp[2] = from[2];				\
}



static struct {
   points_func	        points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[RADEON_MAX_TRIFUNC];


#define IND (0)
#define TAG(x) x
#include "radeon_tritmp.h"

#define IND (RADEON_OFFSET_BIT)
#define TAG(x) x##_offset
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "radeon_tritmp.h"

#define IND (RADEON_UNFILLED_BIT)
#define TAG(x) x##_unfilled
#include "radeon_tritmp.h"

#define IND (RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT)
#define TAG(x) x##_offset_unfilled
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_UNFILLED_BIT)
#define TAG(x) x##_twoside_unfilled
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT)
#define TAG(x) x##_twoside_offset_unfilled
#include "radeon_tritmp.h"

#define IND (RADEON_FALLBACK_BIT)
#define TAG(x) x##_fallback
#include "radeon_tritmp.h"

#define IND (RADEON_OFFSET_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_offset_fallback
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_fallback
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_fallback
#include "radeon_tritmp.h"

#define IND (RADEON_UNFILLED_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_unfilled_fallback
#include "radeon_tritmp.h"

#define IND (RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_offset_unfilled_fallback
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_UNFILLED_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_unfilled_fallback
#include "radeon_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT| \
	     RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_unfilled_fallback
#include "radeon_tritmp.h"


void radeonTriangleFuncsInit( void )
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




/* Build an SWvertex from a radeonVertex. 
 *
 * This code is hit only when a mix of accelerated and unaccelerated
 * primitives are being drawn, and only for the unaccelerated
 * primitives.  
 */
static void 
radeon_translate_vertex(GLcontext *ctx, const radeonVertex *src, SWvertex *dst)
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLfloat *s = ctx->Viewport._WindowMap.m;

   if (rmesa->vertsize == 4) {
      dst->win[0] =   s[0]  * src->v.x + s[12];
      dst->win[1] =   s[5]  * src->v.y + s[13];
      dst->win[2] =   s[10] * src->v.z + s[14];
      dst->win[3] =   1.0;
      
      dst->color[0] = src->tv.color.red;
      dst->color[1] = src->tv.color.green;
      dst->color[2] = src->tv.color.blue;
      dst->color[3] = src->tv.color.alpha;
   } 
   else {
      GLuint oow = 1.0 / src->v.rhw;

      dst->win[0] =   s[0]  * src->v.x * oow + s[12];
      dst->win[1] =   s[5]  * src->v.y * oow + s[13];
      dst->win[2] =   s[10] * src->v.z * oow + s[14];
      dst->win[3] =   oow;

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
radeon_fallback_tri( radeonContextPtr rmesa, 
		   radeonVertex *v0, 
		   radeonVertex *v1, 
		   radeonVertex *v2 )
{
   GLcontext *ctx = rmesa->glCtx;
   SWvertex v[3];
   radeon_translate_vertex( ctx, v0, &v[0] );
   radeon_translate_vertex( ctx, v1, &v[1] );
   radeon_translate_vertex( ctx, v2, &v[2] );
   _swrast_Triangle( ctx, &v[0], &v[1], &v[2] );
}


static void 
radeon_fallback_line( radeonContextPtr rmesa,
		    radeonVertex *v0,
		    radeonVertex *v1 )
{
   GLcontext *ctx = rmesa->glCtx;
   SWvertex v[2];
   radeon_translate_vertex( ctx, v0, &v[0] );
   radeon_translate_vertex( ctx, v1, &v[1] );
   _swrast_Line( ctx, &v[0], &v[1] );
}


static void 
radeon_fallback_point( radeonContextPtr rmesa, 
		     radeonVertex *v0 )
{
   GLcontext *ctx = rmesa->glCtx;
   SWvertex v[1];
   radeon_translate_vertex( ctx, v0, &v[0] );
   _swrast_Point( ctx, &v[0] );
}



/**********************************************************************/
/*                 Render whole begin/end objects                     */
/**********************************************************************/


/* Accelerate vertex buffer rendering when renderindex == 0 and there
 * is no clipping.  The radeon render stage takes this a lot further.
 */


/* Vertices, no clipping.
 */
#define VERT(x) (radeonVertex *)(vertptr + ((x)<<vertshift))

#define RENDER_POINTS( start, count )		\
   for ( ; start < count ; start++)		\
      radeon_draw_point( rmesa, VERT(ELT(start)) );

#define RENDER_LINE( v0, v1 ) \
   radeon_draw_line( rmesa, VERT(v0), VERT(v1) )

#define RENDER_TRI( v0, v1, v2 )  \
   radeon_draw_triangle( rmesa, VERT(v0), VERT(v1), VERT(v2) )

#define RENDER_QUAD( v0, v1, v2, v3 )			\
   radeon_draw_triangle( rmesa, VERT(v0), VERT(v1), VERT(v3) );	\
   radeon_draw_triangle( rmesa, VERT(v1), VERT(v2), VERT(v3) )

#define INIT(x) radeonRasterPrimitiveChange( ctx, x )

#define LOCAL_VARS						\
    radeonContextPtr rmesa = RADEON_CONTEXT(ctx);			\
    GLubyte *vertptr = (GLubyte *)rmesa->verts;			\
    const GLuint vertshift = rmesa->vertex_stride_shift;       	\
    const GLuint * const elt = TNL_CONTEXT(ctx)->vb.Elts;	\
    (void) elt;

#define RESET_STIPPLE 
#define RESET_OCCLUSION 
#define PRESERVE_VB_DEFS

/* Verts, no clipping.
 */
#define ELT(x) x
#define TAG(x) radeon_##x##_verts
#include "tnl/t_vb_rendertmp.h"


/* Elts, no clipping.
 */
#undef ELT
#undef TAG
#define TAG(x) radeon_##x##_elts
#define ELT(x) elt[x]
#include "tnl/t_vb_rendertmp.h"



/**********************************************************************/
/*                    Choose render functions                         */
/**********************************************************************/


#define POINT_FALLBACK (DD_POINT_SMOOTH)
#define LINE_FALLBACK (DD_LINE_STIPPLE|DD_LINE_SMOOTH)
#define TRI_FALLBACK (DD_TRI_SMOOTH)
#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET|DD_TRI_UNFILLED)


void radeonChooseRenderState(GLcontext *ctx)
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;

   if (rmesa->Fallback) {
      /* Build software vertices directly.  No acceleration is
       * possible. 
       */
      ctx->Driver.PointsFunc = _swsetup_Points;
      ctx->Driver.LineFunc = _swsetup_Line;
      ctx->Driver.TriangleFunc = _swsetup_Triangle;
      ctx->Driver.QuadFunc = _swsetup_Quad;
      ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
      ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
      
      rmesa->RenderIndex = RADEON_FALLBACK_BIT;
      return;
   }
    
   if (flags & ANY_RASTER_FLAGS) {
      if (flags & DD_TRI_LIGHT_TWOSIDE)       index |= RADEON_TWOSIDE_BIT;
      if (flags & DD_TRI_OFFSET)	      index |= RADEON_OFFSET_BIT;
      if (flags & DD_TRI_UNFILLED)	      index |= RADEON_UNFILLED_BIT;
   }

   /* Hook in fallbacks for specific primitives.
    */
   if (flags & (POINT_FALLBACK|
		LINE_FALLBACK|
		TRI_FALLBACK))
   {
      rmesa->draw_point = radeon_draw_point;
      rmesa->draw_line = radeon_draw_line;
      rmesa->draw_tri = radeon_draw_triangle;

      if (flags & POINT_FALLBACK) 
	 rmesa->draw_point = radeon_fallback_point;
	    
      if (flags & LINE_FALLBACK) 
	 rmesa->draw_line = radeon_fallback_line;

      if (flags & TRI_FALLBACK) 
	 rmesa->draw_tri = radeon_fallback_tri;
      
      index |= RADEON_FALLBACK_BIT;
   }
       
   ctx->Driver.PointsFunc = rast_tab[index].points;
   ctx->Driver.LineFunc = rast_tab[index].line;
   ctx->Driver.TriangleFunc = rast_tab[index].triangle;
   ctx->Driver.QuadFunc = rast_tab[index].quad;
   
   rmesa->RenderIndex = index;
 
   if (rmesa->RenderIndex == 0) {
      ctx->Driver.RenderTabVerts = radeon_render_tab_verts;
      ctx->Driver.RenderTabElts = radeon_render_tab_elts;
   } else {
      ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
      ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
   }
}



