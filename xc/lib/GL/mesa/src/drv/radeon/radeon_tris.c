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


static struct {
   points_func	        points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[RADEON_MAX_TRIFUNC];


/* Used in radeontritmp.h
 */
#define RADEON_SPEC(to, from) {			\
   GLubyte *tmp = (GLubyte *)&(to);		\
   tmp[0] = from[0];				\
   tmp[1] = from[1];				\
   tmp[2] = from[2];				\
}

#define RADEON_COLOR( to, from )		\
do {						\
   *(GLuint *)&(to) = *(GLuint *)&(from);	\
} while (0)


void 
radeon_print_vertex( GLcontext *ctx, const radeonVertex *v )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );

   if (rmesa->vertsize == 4) {
      fprintf(stderr, "x %f y %f z %f\n", v->v.x, v->v.y, v->v.z);
      fprintf(stderr, "r %d g %d b %d a %d\n", 
	      v->tv.color.red,
	      v->tv.color.green,
	      v->tv.color.blue,
	      v->tv.color.alpha);
   } 
   else {
      fprintf(stderr, "x %f y %f z %f oow %f\n", 
	      v->v.x, v->v.y, v->v.z, v->v.rhw);
      fprintf(stderr, "r %d g %d b %d a %d\n", 
	      v->v.color.red,
	      v->v.color.green,
	      v->v.color.blue,
	      v->v.color.alpha);
   }
   
   fprintf(stderr, "\n");
}



/***********************************************************************
 *                    Emit primitives as inline vertices               *
 ***********************************************************************/


#if (defined (USE_X86_ASM))
#define COPY_DWORDS( j, vb, vertsize, v )		\
   __asm__ __volatile__( "rep ; movsl"		\
			 : "=%c" (j), "=D" (vb)	\
			 : "0" (vertsize), 	\
			   "D" ((long)vb), 	\
			   "S" ((long)v)	\
			 : "esi" )
#else
#define COPY_DWORDS( j, vb, vertsize, v )		\
do {						\
   for ( j = 0 ; j < vertsize ; j++ )		\
      vb[j] = v->ui[j];				\
   vb += vertsize;				\
} while (0)
#endif

static __inline void radeon_draw_quad( radeonContextPtr rmesa,
				       radeonVertexPtr v0,
				       radeonVertexPtr v1,
				       radeonVertexPtr v2,
				       radeonVertexPtr v3 )
{
   GLuint vertsize = rmesa->vertsize;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, 6 * vertsize * 4, __FUNCTION__);
   GLuint j;

   rmesa->num_verts += 6;
   COPY_DWORDS( j, vb, vertsize, v0 );
   COPY_DWORDS( j, vb, vertsize, v1 );
   COPY_DWORDS( j, vb, vertsize, v3 );
   COPY_DWORDS( j, vb, vertsize, v1 );
   COPY_DWORDS( j, vb, vertsize, v2 );
   COPY_DWORDS( j, vb, vertsize, v3 );
}


static __inline void radeon_draw_triangle( radeonContextPtr rmesa,
					   radeonVertexPtr v0,
					   radeonVertexPtr v1,
					   radeonVertexPtr v2 )
{
   GLuint vertsize = rmesa->vertsize;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, 3 * vertsize * 4, __FUNCTION__);
   GLuint j;

/*     radeon_print_vertex( rmesa->glCtx, v0 ); */
/*     radeon_print_vertex( rmesa->glCtx, v1 ); */
/*     radeon_print_vertex( rmesa->glCtx, v2 ); */

   rmesa->num_verts += 3;
   COPY_DWORDS( j, vb, vertsize, v0 );
   COPY_DWORDS( j, vb, vertsize, v1 );
   COPY_DWORDS( j, vb, vertsize, v2 );
}

static __inline void radeon_draw_line( radeonContextPtr rmesa,
				       radeonVertexPtr v0,
				       radeonVertexPtr v1 )
{
   GLuint vertsize = rmesa->vertsize;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, 2 * vertsize * 4, __FUNCTION__);
   GLuint j;

   rmesa->num_verts += 2;
   COPY_DWORDS( j, vb, vertsize, v0 );
   COPY_DWORDS( j, vb, vertsize, v1 );
}

static __inline void radeon_draw_point( radeonContextPtr rmesa,
					radeonVertexPtr v0 )
{
   int vertsize = rmesa->vertsize;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, vertsize * 4, __FUNCTION__);
   int j;

   rmesa->num_verts += 1;
   COPY_DWORDS( j, vb, vertsize, v0 );
}

/***********************************************************************
 *                    Emit primitives with indexed vertices            *
 ***********************************************************************/

/* Todo bench shorts vs. ints & shifts -- alignment issues?
 */
static __inline void radeon_elt_quad( radeonContextPtr rmesa,
				      GLuint v0,
				      GLuint v1,
				      GLuint v2,
				      GLuint v3 )
{
   GLushort *elts = (GLushort *)radeonAllocDmaLow( rmesa, 6 * 2, __FUNCTION__);
   elts[0] = v0;
   elts[1] = v1;
   elts[2] = v3;
   elts[3] = v1;
   elts[4] = v2;
   elts[5] = v3;
}

static __inline void radeon_elt_triangle( radeonContextPtr rmesa,
					  GLuint v0,
					  GLuint v1,
					  GLuint v2 )
{
   GLushort *elts = (GLushort *)radeonAllocDmaLow( rmesa, 3 * 2, __FUNCTION__);
   elts[0] = v0;
   elts[1] = v1;
   elts[2] = v2;
}

static __inline void radeon_elt_line( radeonContextPtr rmesa,
				      GLuint v0,
				      GLuint v1 )
{
   GLushort *elts = (GLushort *)radeonAllocDmaLow( rmesa, 2 * 2, __FUNCTION__);
   elts[0] = v0;
   elts[1] = v1;
}

static __inline void radeon_elt_point( radeonContextPtr rmesa,
					GLuint v0 )
{
   GLushort *elts = (GLushort *)radeonAllocDmaLow( rmesa, 1 * 2, __FUNCTION__);
   elts[0] = (GLushort)v0;
}

/***********************************************************************
 *                Helpers for rendering unfilled primitives            *
 ***********************************************************************/


static void radeon_unfilled_tri( GLcontext *ctx, 
			       GLenum mode,
			       GLuint e0, GLuint e1, GLuint e2 )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *ef = VB->EdgeFlag;
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   GLuint shift = rmesa->vertex_stride_shift;
   radeonVertex *v0 = (radeonVertex *)(radeonverts + (e0 << shift));
   radeonVertex *v1 = (radeonVertex *)(radeonverts + (e1 << shift));
   radeonVertex *v2 = (radeonVertex *)(radeonverts + (e2 << shift));
   GLuint c[2];
   GLuint s[2];
   GLuint coloroffset = 0;

/*     fprintf(stderr, "%s %s %d %d %d (vertsize %d)\n", __FUNCTION__,  */
/*  	   gl_lookup_enum_by_nr(mode), e0, e1, e2, rmesa->vertsize); */

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      coloroffset = (rmesa->vertsize == 4) ? 3 : 4;
      RADEON_COLOR(c[0], v0->ui[coloroffset]);
      RADEON_COLOR(c[1], v1->ui[coloroffset]);
      RADEON_COLOR(v0->ui[coloroffset], v2->ui[coloroffset]);
      RADEON_COLOR(v1->ui[coloroffset], v2->ui[coloroffset]);
      
      if (coloroffset == 4) {
	 RADEON_COLOR(s[0], v0->v.specular);
	 RADEON_COLOR(s[1], v1->v.specular);
	 RADEON_COLOR(v0->v.specular, v2->v.specular);
	 RADEON_COLOR(v1->v.specular, v2->v.specular);
      }
   }

   if (mode == GL_POINT) {
      if (rmesa->hw_primitive != RADEON_CP_VC_CNTL_PRIM_TYPE_POINT)
	 radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_POINT );

      if (ef[e0]) rmesa->draw_point( rmesa, v0 ); 
      if (ef[e1]) rmesa->draw_point( rmesa, v1 ); 
      if (ef[e2]) rmesa->draw_point( rmesa, v2 ); 
   }
   else {
      if (rmesa->hw_primitive != RADEON_CP_VC_CNTL_PRIM_TYPE_LINE)
	 radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_LINE );

      if (rmesa->render_primitive == GL_POLYGON) {
	 if (ef[e2]) rmesa->draw_line( rmesa, v2, v0 ); 
	 if (ef[e0]) rmesa->draw_line( rmesa, v0, v1 ); 
	 if (ef[e1]) rmesa->draw_line( rmesa, v1, v2 ); 
      } 
      else {
	 if (ef[e0]) rmesa->draw_line( rmesa, v0, v1 ); 
	 if (ef[e1]) rmesa->draw_line( rmesa, v1, v2 ); 
	 if (ef[e2]) rmesa->draw_line( rmesa, v2, v0 ); 
      }
   }

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      RADEON_COLOR(v0->ui[coloroffset], c[0]);
      RADEON_COLOR(v1->ui[coloroffset], c[1]);
      if (coloroffset == 4) {
	 RADEON_COLOR(v0->v.specular, s[0]);
	 RADEON_COLOR(v1->v.specular, s[1]);
      }
   }
}


static void radeon_unfilled_quad( GLcontext *ctx, 
				    GLenum mode,
				    GLuint e0, GLuint e1, 
				    GLuint e2, GLuint e3 )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *ef = VB->EdgeFlag;
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   GLuint shift = rmesa->vertex_stride_shift;
   radeonVertex *v0 = (radeonVertex *)(radeonverts + (e0 << shift));
   radeonVertex *v1 = (radeonVertex *)(radeonverts + (e1 << shift));
   radeonVertex *v2 = (radeonVertex *)(radeonverts + (e2 << shift));
   radeonVertex *v3 = (radeonVertex *)(radeonverts + (e3 << shift));
   GLuint c[3];
   GLuint s[3];
   GLuint coloroffset = 0;

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      coloroffset = (rmesa->vertsize == 4) ? 3 : 4;

      RADEON_COLOR(c[0], v0->ui[coloroffset]);
      RADEON_COLOR(c[1], v1->ui[coloroffset]);
      RADEON_COLOR(c[2], v2->ui[coloroffset]);
      RADEON_COLOR(v0->ui[coloroffset], v3->ui[coloroffset]);
      RADEON_COLOR(v1->ui[coloroffset], v3->ui[coloroffset]);
      RADEON_COLOR(v2->ui[coloroffset], v3->ui[coloroffset]);

      if (coloroffset == 4) {
	 RADEON_COLOR(s[0], v0->v.specular);
	 RADEON_COLOR(s[1], v1->v.specular);
	 RADEON_COLOR(s[2], v2->v.specular);
	 RADEON_COLOR(v0->v.specular, v3->v.specular);
	 RADEON_COLOR(v1->v.specular, v3->v.specular);
	 RADEON_COLOR(v2->v.specular, v3->v.specular);
      }
   }

   if (mode == GL_POINT) {
      if (rmesa->hw_primitive != RADEON_CP_VC_CNTL_PRIM_TYPE_POINT)
	 radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_POINT );

      if (ef[e0]) rmesa->draw_point( rmesa, v0 ); 
      if (ef[e1]) rmesa->draw_point( rmesa, v1 ); 
      if (ef[e2]) rmesa->draw_point( rmesa, v2 ); 
      if (ef[e3]) rmesa->draw_point( rmesa, v3 ); 
   }
   else {
      if (rmesa->hw_primitive != RADEON_CP_VC_CNTL_PRIM_TYPE_LINE)
	 radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_LINE );

      if (ef[e0]) rmesa->draw_line( rmesa, v0, v1 ); 
      if (ef[e1]) rmesa->draw_line( rmesa, v1, v2 ); 
      if (ef[e2]) rmesa->draw_line( rmesa, v2, v3 ); 
      if (ef[e3]) rmesa->draw_line( rmesa, v3, v0 ); 
   }

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      RADEON_COLOR(v0->ui[coloroffset], c[0]);
      RADEON_COLOR(v1->ui[coloroffset], c[1]);
      RADEON_COLOR(v2->ui[coloroffset], c[2]);
      if (coloroffset == 4) {
	 RADEON_COLOR(v0->v.specular, s[0]);
	 RADEON_COLOR(v1->v.specular, s[1]);
	 RADEON_COLOR(v2->v.specular, s[2]);
      }
   }
}


/***********************************************************************
 *                    Generate standard render functions               *
 ***********************************************************************/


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



/***********************************************************************
 *                    Rasterization fallback helpers                   *
 ***********************************************************************/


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

   if (rmesa->vc_format == RADEON_TINY_VERTEX_FORMAT) {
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

      if (rmesa->vc_format == RADEON_PROJ_TEX_VERTEX_FORMAT) {
	 dst->texcoord[0][0] = src->pv.tu0;
	 dst->texcoord[0][1] = src->pv.tv0;
	 dst->texcoord[0][3] = src->pv.tq0;

	 dst->texcoord[1][0] = src->pv.tu1;
	 dst->texcoord[1][1] = src->pv.tv1;
	 dst->texcoord[1][3] = src->pv.tq1;
      } else {
	 dst->texcoord[0][0] = src->v.tu0;
	 dst->texcoord[0][1] = src->v.tv0;
	 dst->texcoord[0][3] = 1.0;

	 dst->texcoord[1][0] = src->v.tu1;
	 dst->texcoord[1][1] = src->v.tv1;
	 dst->texcoord[1][3] = 1.0;
      }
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
/*      Render unclipped begin/end objects with indexed vertices      */
/**********************************************************************/

#if defined(RADEON_USE_INDEXED_VERTS)
#define VERT(x) (x)
#define RENDER_POINTS( start, count )		\
   for ( ; start < count ; start++)		\
      radeon_elt_point( rmesa, VERT(ELT(start)) );
#define RENDER_LINE( v0, v1 ) \
   radeon_elt_line( rmesa, VERT(v0), VERT(v1) )
#define RENDER_TRI( v0, v1, v2 )  \
   radeon_elt_triangle( rmesa, VERT(v0), VERT(v1), VERT(v2) )
#define RENDER_QUAD( v0, v1, v2, v3 ) \
   radeon_elt_quad( rmesa, VERT(v0), VERT(v1), VERT(v2), VERT(v3) )
#define INIT(x) radeonRenderPrimitive( ctx, x )
#define LOCAL_VARS						\
    radeonContextPtr rmesa = RADEON_CONTEXT(ctx);		\
    const GLushort firstvert = rmesa->first_vertex_index;	\
    const GLuint * const elt = TNL_CONTEXT(ctx)->vb.Elts;	\
    (void) elt;
#define RESET_STIPPLE 
#define RESET_OCCLUSION 
#define PRESERVE_VB_DEFS
#define ELT(x) x
#define TAG(x) radeon_##x##_verts
#include "tnl/t_vb_rendertmp.h"
#undef ELT
#undef TAG
#define TAG(x) radeon_##x##_elts
#define ELT(x) elt[x]
#include "tnl/t_vb_rendertmp.h"
#endif

/**********************************************************************/
/*               Render unclipped begin/end objects                   */
/**********************************************************************/

#if !defined(RADEON_USE_INDEXED_VERTS)
#define VERT(x) (radeonVertex *)(radeonverts + ((x) << shift))
#define RENDER_POINTS( start, count )		\
   for ( ; start < count ; start++)		\
      radeon_draw_point( rmesa, VERT(ELT(start)) )
#define RENDER_LINE( v0, v1 ) \
   radeon_draw_line( rmesa, VERT(v0), VERT(v1) )
#define RENDER_TRI( v0, v1, v2 )  \
   radeon_draw_triangle( rmesa, VERT(v0), VERT(v1), VERT(v2) )
#define RENDER_QUAD( v0, v1, v2, v3 ) \
   radeon_draw_quad( rmesa, VERT(v0), VERT(v1), VERT(v2), VERT(v3) )
#define INIT(x) do {					\
   if (0) fprintf(stderr, "%s\n", __FUNCTION__);	\
   radeonRenderPrimitive( ctx, x );			\
} while (0)
#define LOCAL_VARS						\
    radeonContextPtr rmesa = RADEON_CONTEXT(ctx);		\
    const GLuint shift = rmesa->vertex_stride_shift;		\
    const char *radeonverts = (char *)rmesa->verts;		\
    const GLuint * const elt = TNL_CONTEXT(ctx)->vb.Elts;	\
    (void) elt;
#define RESET_STIPPLE 
#define RESET_OCCLUSION 
#define PRESERVE_VB_DEFS
#define ELT(x) x
#define TAG(x) radeon_##x##_verts
#include "tnl/t_vb_rendertmp.h"
#undef ELT
#undef TAG
#define TAG(x) radeon_##x##_elts
#define ELT(x) elt[x]
#include "tnl/t_vb_rendertmp.h"
#endif


/**********************************************************************/
/*                    Render clipped primitives                       */
/**********************************************************************/

#if !defined(RADEON_USE_INDEXED_VERTS)
static void radeonRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				     GLuint n )
{
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;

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
}

static void radeonRenderClippedLine( GLcontext *ctx, GLuint ii, GLuint jj )
{
   if (ctx->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderProjectInterpVerts( ctx );
   ctx->Driver.LineFunc( ctx, ii, jj );
}

static void radeonFastRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
					 GLuint n )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLuint vertsize = rmesa->vertsize;
   GLuint *vb = radeonAllocDmaLow( rmesa, (n-2) * 3 * 4 * vertsize, __FUNCTION__);
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;			
   const GLuint shift = rmesa->vertex_stride_shift;       	
   const GLuint *start = (const GLuint *)VERT(elts[0]);
   int i,j;

   rmesa->num_verts += (n-2) * 3;

   for (i = 2 ; i < n ; i++) {
      COPY_DWORDS( j, vb, vertsize, start );
      COPY_DWORDS( j, vb, vertsize, VERT(elts[i-1]) );
      COPY_DWORDS( j, vb, vertsize, VERT(elts[i]) );
   }
}

#endif

/**********************************************************************/
/*        Render clipped primitives with indexed vertices             */
/**********************************************************************/

#if defined(RADEON_USE_INDEXED_VERTS)
static void radeonRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				     GLuint n )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLushort *out = (GLushort *)radeonAllocIndices( rmesa, (n - 2) * 3 * 2 );

   if ( rmesa->buf_low + eltbytes > rmesa->buf_high - vertbytes ||
        rmesa->buf_low + eltbytes > rmesa->buf_flush_elt ) {
      LOCK_HARDWARE( rmesa );
      radeonFlushPrimsLocked( rmesa );
      rmesa->prim_buf = radeonGetBufferLocked( rmesa );
      radeonReemitVertices( rmesa );
      UNLOCK_HARDWARE( rmesa );
   }

   {
      const GLuint first_vertex_index = rmesa->first_vertex_index;
      GLuint i;
      
      emit_vertices();
      
      for (i = 2; i < n; i++, out += 3) {
	 out[0] = first_vertex_index - elts[0];
	 out[1] = first_vertex_index - elts[i-1];
	 out[2] = first_vertex_index - elts[i];
      }

      rmesa->buf_low += eltbytes;
      rmesa->buf_high -= vertbytes;
   }
}

static void radeonRenderClippedLine( GLcontext *ctx, GLuint v0, GLuint v1 )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   if ( rmesa->buf_low + eltbytes > rmesa->buf_high - vertbytes ||
        rmesa->buf_low + eltbytes > rmesa->buf_flush_elt ) {
      LOCK_HARDWARE( rmesa );
      radeonFlushPrimsLocked( rmesa );
      rmesa->prim_buf = radeonGetBufferLocked( rmesa );
      radeonReemitVertices( rmesa );
      UNLOCK_HARDWARE( rmesa );
   }

   {
      const GLuint first_vertex_index = rmesa->first_vertex_index;
      GLushort *out = (GLushort *)radeonAllocIndices( rmesa, 2 * 2 );

      out[0] = first_vertex_index - v0;
      out[1] = first_vertex_index - v1;
      
      rmesa->buf_low += eltbytes;
      rmesa->buf_high -= vertbytes;
   }
}
#endif



/**********************************************************************/
/*                    Choose render functions                         */
/**********************************************************************/


#define POINT_FALLBACK (DD_POINT_SMOOTH)
#define LINE_FALLBACK (DD_LINE_STIPPLE|DD_LINE_SMOOTH)
#define TRI_FALLBACK (DD_TRI_SMOOTH)
#define ANY_FALLBACK_FLAGS (POINT_FALLBACK|LINE_FALLBACK|TRI_FALLBACK)
#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET|DD_TRI_UNFILLED)


void radeonChooseRenderState(GLcontext *ctx)
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;
    
   if (flags & (ANY_RASTER_FLAGS|ANY_FALLBACK_FLAGS)) {
      rmesa->draw_point = radeon_draw_point;
      rmesa->draw_line = radeon_draw_line;
      rmesa->draw_tri = radeon_draw_triangle;

      if (flags & ANY_RASTER_FLAGS) {
	 if (flags & DD_TRI_LIGHT_TWOSIDE)    index |= RADEON_TWOSIDE_BIT;
	 if (flags & DD_TRI_OFFSET)	      index |= RADEON_OFFSET_BIT;
	 if (flags & DD_TRI_UNFILLED)	      index |= RADEON_UNFILLED_BIT;
      }

      /* Hook in fallbacks for specific primitives.
       */
      if (flags & (POINT_FALLBACK|LINE_FALLBACK|TRI_FALLBACK))
      {
	 if (flags & POINT_FALLBACK) 
	    rmesa->draw_point = radeon_fallback_point;
	 
	 if (flags & LINE_FALLBACK) 
	    rmesa->draw_line = radeon_fallback_line;
	 
	 if (flags & TRI_FALLBACK) 
	    rmesa->draw_tri = radeon_fallback_tri;
	 
	 index |= RADEON_FALLBACK_BIT;
      }
   }
   
   if (index != rmesa->RenderIndex) {
      ctx->Driver.PointsFunc = rast_tab[index].points;
      ctx->Driver.LineFunc = rast_tab[index].line;
      ctx->Driver.TriangleFunc = rast_tab[index].triangle;
      ctx->Driver.QuadFunc = rast_tab[index].quad;
   
      if (index == 0) {
	 ctx->Driver.RenderTabVerts = radeon_render_tab_verts;
	 ctx->Driver.RenderTabElts = radeon_render_tab_elts;
	 ctx->Driver.RenderClippedLine = line; /* from tritmp.h */
	 ctx->Driver.RenderClippedPolygon = radeonFastRenderClippedPoly;
      } else {
	 ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
	 ctx->Driver.RenderClippedLine = radeonRenderClippedLine;
	 ctx->Driver.RenderClippedPolygon = radeonRenderClippedPoly;
      }

      rmesa->RenderIndex = index;
   }
}



