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
#include "tnl/tnl.h"
#include "tnl/t_context.h"
#include "tnl/t_pipeline.h"

#include "radeon_tris.h"
#include "radeon_state.h"
#include "radeon_tex.h"
#include "radeon_vb.h"
#include "radeon_ioctl.h"

static const GLuint hw_prim[GL_POLYGON+1] = {
   RADEON_CP_VC_CNTL_PRIM_TYPE_POINT,
   RADEON_CP_VC_CNTL_PRIM_TYPE_LINE,
   RADEON_CP_VC_CNTL_PRIM_TYPE_LINE,
   RADEON_CP_VC_CNTL_PRIM_TYPE_LINE,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST,
   RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST
};

static void radeonRasterPrimitive( GLcontext *ctx, GLuint hwprim );
static void radeonRenderPrimitive( GLcontext *ctx, GLenum prim );


/***********************************************************************
 *                    Emit primitives as inline vertices               *
 ***********************************************************************/


#if (defined (USE_X86_ASM))
#define COPY_DWORDS( j, vb, vertsize, v )	\
   __asm__ __volatile__( "rep ; movsl"		\
			 : "=%c" (j), "=D" (vb)	\
			 : "0" (vertsize),	\
			   "D" ((long)vb),	\
			   "S" ((long)v)	\
			 : "esi" )
#else
#define COPY_DWORDS( j, vb, vertsize, v )	\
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
   GLuint vertsize = rmesa->vertex_size;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, 6 * vertsize * 4,
					     __FUNCTION__);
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
   GLuint vertsize = rmesa->vertex_size;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, 3 * vertsize * 4,
					     __FUNCTION__);
   GLuint j;

   /*
   printf("radeon_draw_triangle\n");
   radeon_print_vertex(rmesa->glCtx, v0);
   radeon_print_vertex(rmesa->glCtx, v1);
   radeon_print_vertex(rmesa->glCtx, v2);
   */
   rmesa->num_verts += 3;
   COPY_DWORDS( j, vb, vertsize, v0 );
   COPY_DWORDS( j, vb, vertsize, v1 );
   COPY_DWORDS( j, vb, vertsize, v2 );
}

static __inline void radeon_draw_line( radeonContextPtr rmesa,
				       radeonVertexPtr v0,
				       radeonVertexPtr v1 )
{
   GLuint vertsize = rmesa->vertex_size;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, 2 * vertsize * 4,
					     __FUNCTION__);
   GLuint j;

   rmesa->num_verts += 2;
   COPY_DWORDS( j, vb, vertsize, v0 );
   COPY_DWORDS( j, vb, vertsize, v1 );
}

static __inline void radeon_draw_point( radeonContextPtr rmesa,
					radeonVertexPtr v0 )
{
   int vertsize = rmesa->vertex_size;
   GLuint *vb = (GLuint *)radeonAllocDmaLow( rmesa, vertsize * 4, 
					     __FUNCTION__);
   int j;

   /*
   printf("radeon_draw_point\n");
   radeon_print_vertex(rmesa->glCtx, v0);
   */
   rmesa->num_verts += 1;
   COPY_DWORDS( j, vb, vertsize, v0 );
}

/***********************************************************************
 *          Macros for t_dd_tritmp.h to draw basic primitives          *
 ***********************************************************************/

#define TRI( a, b, c )				\
do {						\
   if (DO_FALLBACK)				\
      rmesa->draw_tri( rmesa, a, b, c );	\
   else						\
      radeon_draw_triangle( rmesa, a, b, c );	\
} while (0)

#define QUAD( a, b, c, d )			\
do {						\
   if (DO_FALLBACK) {				\
      rmesa->draw_tri( rmesa, a, b, d );	\
      rmesa->draw_tri( rmesa, b, c, d );	\
   } else 					\
      radeon_draw_quad( rmesa, a, b, c, d );	\
} while (0)

#define LINE( v0, v1 )				\
do {						\
   if (DO_FALLBACK)				\
      rmesa->draw_line( rmesa, v0, v1 );	\
   else 					\
      radeon_draw_line( rmesa, v0, v1 );	\
} while (0)

#define POINT( v0 )				\
do {						\
   if (DO_FALLBACK)				\
      rmesa->draw_point( rmesa, v0 );		\
   else 					\
      radeon_draw_point( rmesa, v0 );		\
} while (0)


/***********************************************************************
 *              Build render functions from dd templates               *
 ***********************************************************************/

#define RADEON_OFFSET_BIT	0x01
#define RADEON_TWOSIDE_BIT	0x02
#define RADEON_UNFILLED_BIT	0x04
#define RADEON_FALLBACK_BIT	0x08
#define RADEON_MAX_TRIFUNC	0x10


static struct {
   points_func	        points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[RADEON_MAX_TRIFUNC];


#define DO_FALLBACK (IND & RADEON_FALLBACK_BIT)
#define DO_OFFSET   (IND & RADEON_OFFSET_BIT)
#define DO_UNFILLED (IND & RADEON_UNFILLED_BIT)
#define DO_TWOSIDE  (IND & RADEON_TWOSIDE_BIT)
#define DO_FLAT      0
#define DO_TRI       1
#define DO_QUAD      1
#define DO_LINE      1
#define DO_POINTS    1
#define DO_FULL_QUAD 1

#define HAVE_RGBA   1
#define HAVE_SPEC   1
#define HAVE_BACK_COLORS  0
#define HAVE_HW_FLATSHADE 1
#define VERTEX radeonVertex
#define TAB rast_tab

#define DEPTH_SCALE 1.0
#define UNFILLED_TRI unfilled_tri
#define UNFILLED_QUAD unfilled_quad
#define VERT_X(_v) _v->v.x
#define VERT_Y(_v) _v->v.y
#define VERT_Z(_v) _v->v.z
#define AREA_IS_CCW( a ) (a < 0)
#define GET_VERTEX(e) (rmesa->verts + (e<<rmesa->vertex_stride_shift))

#define VERT_SET_RGBA( v, c )    v->ui[coloroffset] = *(GLuint *)c
#define VERT_COPY_RGBA( v0, v1 ) v0->ui[coloroffset] = v1->ui[coloroffset]
#define VERT_SAVE_RGBA( idx )    color[idx] = v[idx]->ui[coloroffset]
#define VERT_RESTORE_RGBA( idx ) v[idx]->ui[coloroffset] = color[idx]   

#define VERT_SET_SPEC( v, c )    COPY_3V( v->ub4[5], c )
#define VERT_COPY_SPEC( v0, v1 ) if (specoffset) v0->ui[specoffset] = v1->ui[specoffset];
#define VERT_SAVE_SPEC( idx )    spec[idx] = v[idx]->ui[5]
#define VERT_RESTORE_SPEC( idx ) v[idx]->ui[5] = spec[idx]   

#define LOCAL_VARS(n)						\
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);		\
   GLuint color[n], spec[n];					\
   GLuint coloroffset = (rmesa->vertex_size == 4 ? 3 : 4);	\
   GLuint specoffset = (rmesa->vertex_size == 4 ? 0 : 5);	\
   (void) color; (void) spec; (void) coloroffset; (void) specoffset;

/***********************************************************************
 *                Helpers for rendering unfilled primitives            *
 ***********************************************************************/

#define RASTERIZE(x) if (rmesa->hw_primitive != hw_prim[x]) \
                        radeonRasterPrimitive( ctx, hw_prim[x] )
#define RENDER_PRIMITIVE rmesa->render_primitive
#define IND RADEON_FALLBACK_BIT
#define TAG(x) x
#include "tnl_dd/t_dd_unfilled.h"
#undef IND


/***********************************************************************
 *                      Generate GL render functions                   *
 ***********************************************************************/


#define IND (0)
#define TAG(x) x
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_OFFSET_BIT)
#define TAG(x) x##_offset
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_UNFILLED_BIT)
#define TAG(x) x##_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT)
#define TAG(x) x##_offset_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_UNFILLED_BIT)
#define TAG(x) x##_twoside_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT)
#define TAG(x) x##_twoside_offset_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_FALLBACK_BIT)
#define TAG(x) x##_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_OFFSET_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_offset_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_UNFILLED_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_unfilled_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_offset_unfilled_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_UNFILLED_BIT|RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_unfilled_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (RADEON_TWOSIDE_BIT|RADEON_OFFSET_BIT|RADEON_UNFILLED_BIT| \
	     RADEON_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_unfilled_fallback
#include "tnl_dd/t_dd_tritmp.h"


static void init_rast_tab( void )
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


/* This code is hit only when a mix of accelerated and unaccelerated
 * primitives are being drawn, and only for the unaccelerated
 * primitives.  
 */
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
   printf("%s  sz %g\n", __FUNCTION__, v[0].pointSize);
}



/**********************************************************************/
/*               Render unclipped begin/end objects                   */
/**********************************************************************/

#define VERT(x) (radeonVertex *)(radeonverts + (x << shift))
#define RENDER_POINTS( start, count )		\
   for ( ; start < count ; start++)		\
      radeon_draw_point( rmesa, VERT(start) )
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
#undef LOCAL_VARS
#define LOCAL_VARS						\
    radeonContextPtr rmesa = RADEON_CONTEXT(ctx);		\
    const GLuint shift = rmesa->vertex_stride_shift;		\
    const char *radeonverts = (char *)rmesa->verts;		\
    const GLuint * const elt = TNL_CONTEXT(ctx)->vb.Elts;	\
    (void) elt;
#define RESET_STIPPLE 
#define RESET_OCCLUSION 
#define PRESERVE_VB_DEFS
#define ELT(x) (x)
#define TAG(x) radeon_##x##_verts
#include "tnl/t_vb_rendertmp.h"
#undef ELT
#undef TAG
#define TAG(x) radeon_##x##_elts
#define ELT(x) elt[x]
#include "tnl/t_vb_rendertmp.h"


/**********************************************************************/
/*                    Render clipped primitives                       */
/**********************************************************************/

static void radeonRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				     GLuint n )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   struct vertex_buffer *VB = &tnl->vb;

   if (tnl->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderProjectInterpVerts( ctx );

   /* Render the new vertices as an unclipped polygon. 
    */
   {
      GLuint *tmp = VB->Elts;
      VB->Elts = (GLuint *)elts;
      tnl->Driver.RenderTabElts[GL_POLYGON]( ctx, 0, n, PRIM_BEGIN|PRIM_END );
      VB->Elts = tmp;
   }
}

static void radeonRenderClippedLine( GLcontext *ctx, GLuint ii, GLuint jj )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   if (tnl->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderProjectInterpVerts( ctx );
   tnl->Driver.LineFunc( ctx, ii, jj );
}

static void radeonFastRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
					 GLuint n )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLuint vertsize = rmesa->vertex_size;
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




/**********************************************************************/
/*                    Choose render functions                         */
/**********************************************************************/

#define _RADEON_NEW_RENDER_STATE (_DD_NEW_LINE_STIPPLE |	\
			          _DD_NEW_LINE_SMOOTH |		\
			          _DD_NEW_POINT_SMOOTH |	\
			          _DD_NEW_TRI_SMOOTH |		\
			          _DD_NEW_TRI_UNFILLED |	\
			          _DD_NEW_TRI_LIGHT_TWOSIDE |	\
			          _DD_NEW_TRI_OFFSET)		\


#define POINT_FALLBACK (DD_POINT_SMOOTH)
#define LINE_FALLBACK (DD_LINE_STIPPLE|DD_LINE_SMOOTH)
#define TRI_FALLBACK (DD_TRI_SMOOTH)
#define ANY_FALLBACK_FLAGS (POINT_FALLBACK|LINE_FALLBACK|TRI_FALLBACK)
#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET|DD_TRI_UNFILLED)


static void radeonChooseRenderState(GLcontext *ctx)
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;
    
   if (flags & (ANY_RASTER_FLAGS|ANY_FALLBACK_FLAGS)) {
      rmesa->draw_point = radeon_draw_point;
      rmesa->draw_line = radeon_draw_line;
      rmesa->draw_tri = radeon_draw_triangle;

      if (flags & ANY_RASTER_FLAGS) {
	 if (flags & DD_TRI_LIGHT_TWOSIDE) index |= RADEON_TWOSIDE_BIT;
	 if (flags & DD_TRI_OFFSET)        index |= RADEON_OFFSET_BIT;
	 if (flags & DD_TRI_UNFILLED)      index |= RADEON_UNFILLED_BIT;
      }

      /* Hook in fallbacks for specific primitives.
       */
      if (flags & (POINT_FALLBACK|LINE_FALLBACK|TRI_FALLBACK)) {
	 if (flags & POINT_FALLBACK) rmesa->draw_point = radeon_fallback_point;
	 if (flags & LINE_FALLBACK)  rmesa->draw_line = radeon_fallback_line;
	 if (flags & TRI_FALLBACK)   rmesa->draw_tri = radeon_fallback_tri;
	 index |= RADEON_FALLBACK_BIT;
      }
   }

   if (index != rmesa->RenderIndex) {
      tnl->Driver.PointsFunc = rast_tab[index].points;
      tnl->Driver.LineFunc = rast_tab[index].line;
      tnl->Driver.TriangleFunc = rast_tab[index].triangle;
      tnl->Driver.QuadFunc = rast_tab[index].quad;

      if (index == 0) {
	 tnl->Driver.RenderTabVerts = radeon_render_tab_verts;
	 tnl->Driver.RenderTabElts = radeon_render_tab_elts;
	 tnl->Driver.RenderClippedLine = tnl->Driver.LineFunc;
	 tnl->Driver.RenderClippedPolygon = radeonFastRenderClippedPoly;
      } else {
	 tnl->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 tnl->Driver.RenderTabElts = _tnl_render_tab_elts;
	 tnl->Driver.RenderClippedLine = radeonRenderClippedLine;
	 tnl->Driver.RenderClippedPolygon = radeonRenderClippedPoly;
      }

      rmesa->RenderIndex = index;
   }
}

/**********************************************************************/
/*                 Validate state at pipeline start                   */
/**********************************************************************/

static void radeonPipelineStart( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   if (rmesa->NewGLState) {
      if (rmesa->NewGLState & _RADEON_NEW_VERTEX_STATE)
	 radeonChooseVertexState( ctx );

      if (rmesa->NewGLState & _RADEON_NEW_RENDER_STATE)
	 radeonChooseRenderState( ctx );

      if (rmesa->NewGLState & _NEW_TEXTURE) 
	 radeonUpdateTextureState( ctx ); /* do last -- fallbacks */

      rmesa->NewGLState = 0;
   }
}

/**********************************************************************/
/*                 High level hooks for t_vb_render.c                 */
/**********************************************************************/


static void radeonRasterPrimitive( GLcontext *ctx, GLuint hwprim )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   if (rmesa->hw_primitive != hwprim) {
      RADEON_STATECHANGE( rmesa, 0 );
      rmesa->hw_primitive = hwprim;
   }
}

static void radeonRenderPrimitive( GLcontext *ctx, GLenum prim )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint hw = hw_prim[prim];
   rmesa->render_primitive = prim;
   if (prim >= GL_TRIANGLES && (ctx->_TriangleCaps & DD_TRI_UNFILLED))
      return;   
   radeonRasterPrimitive( ctx, hw );
}


static void radeonRenderStart( GLcontext *ctx )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);

   /* Check for projective texturing.  Make sure all texcoord
    * pointers point to something.  (fix in mesa?)  
    */
   radeonCheckTexSizes( ctx );

   /* If using old interp, may need to import data, etc.
    */
   if (tnl->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderStart( ctx );
}

static void radeonRenderFinish( GLcontext *ctx )
{
   _swrast_flush( ctx );
}

static void radeonResetLineStipple( GLcontext *ctx )
{
   _swrast_ResetLineStipple( ctx );
}


/**********************************************************************/
/*           Transition to/from hardware rasterization.               */
/**********************************************************************/

void radeonFallback( GLcontext *ctx, GLuint bit, GLboolean mode )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   GLuint oldfallback = rmesa->Fallback;

   if (mode) {
      rmesa->Fallback |= bit;
      if (oldfallback == 0) {
	 RADEON_FIREVERTICES( rmesa );
	 tnl->Driver.PointsFunc = _swsetup_Points;
	 tnl->Driver.LineFunc = _swsetup_Line;
	 tnl->Driver.TriangleFunc = _swsetup_Triangle;
	 tnl->Driver.QuadFunc = _swsetup_Quad;
	 tnl->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 tnl->Driver.RenderTabElts = _tnl_render_tab_elts;
	 tnl->Driver.BuildProjectedVertices = _swsetup_BuildProjectedVertices;
         tnl->Driver.PipelineStart = NULL;
	 tnl->Driver.RenderStart = _swsetup_RenderStart;
	 tnl->Driver.RenderFinish = _swsetup_RenderFinish;
	 tnl->Driver.RenderPrimitive = _swsetup_RenderPrimitive;
	 tnl->Driver.RenderInterp = _swsetup_RenderInterp;
	 tnl->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
	 tnl->Driver.RenderClippedPolygon = _swsetup_RenderClippedPolygon;
	 tnl->Driver.RenderClippedLine = _swsetup_RenderClippedLine;
	 _tnl_need_projected_coords( ctx, GL_TRUE );
	 rmesa->RenderIndex = ~0;
      }
   }
   else {
      rmesa->Fallback &= ~bit;
      if (oldfallback == bit) {
	 _swrast_flush( ctx );
         tnl->Driver.PipelineStart = radeonPipelineStart;
	 tnl->Driver.RenderStart = radeonRenderStart;
	 tnl->Driver.RenderPrimitive = radeonRenderPrimitive;
	 tnl->Driver.RenderFinish = radeonRenderFinish;
	 tnl->Driver.BuildProjectedVertices = radeonBuildVertices; 
	 radeonChooseVertexState( ctx );
	 radeonChooseRenderState( ctx );
      }
   }
}


/**********************************************************************/
/*                            Initialization.                         */
/**********************************************************************/

void radeonInitTriFuncs( GLcontext *ctx )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);

   static int firsttime = 1;

   if (firsttime) {
      init_rast_tab();
      firsttime = 0;
   }

   tnl->Driver.PipelineStart = radeonPipelineStart;
   tnl->Driver.RenderStart = radeonRenderStart;
   tnl->Driver.RenderFinish = radeonRenderFinish; 
   tnl->Driver.RenderPrimitive = radeonRenderPrimitive;
   tnl->Driver.ResetLineStipple = radeonResetLineStipple;
   tnl->Driver.RenderInterp = _swsetup_RenderInterp;
   tnl->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   tnl->Driver.BuildProjectedVertices = radeonBuildVertices;
}
