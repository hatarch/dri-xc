/* $XFree86$ */
/**************************************************************************
 *
 Copyright 2001 VA Linux Systems Inc., Fremont, California.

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

#include "sis_tris.h"
#include "sis_state.h"
#include "sis_vb.h"

static void sisRenderPrimitive( GLcontext *ctx, GLenum prim );

/***********************************************************************
 *                    Emit primitives as inline vertices               *
 ***********************************************************************/


static void
SIS_TAG (sis_agp_tri) (GLcontext * ctx, GLuint v0, GLuint v1,
		       GLuint v2, GLuint pv)
{
  XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
  __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;

  struct vertex_buffer *VB = ctx->VB;

  DWORD dcSARGB;

  STEREO_SAMPLE(v0);

  /* delete if VB size <= AGP_ALLOC_SIZE */
#if 0
  if ((DWORD) AGP_CurrentPtr - (DWORD) AGP_StartPtr >= (AGP_ALLOC_SIZE - 0x10))
    {
      sis_FlushAGP (ctx);
      sis_StartAGP (ctx);
    }
#endif

#define FIRST_VERTEX 1
  SIS_AGP_WRITE_VERTEX (v0);
#undef FIRST_VERTEX
#define FIRST_VERTEX 0
  SIS_AGP_WRITE_VERTEX (v1);
  SIS_AGP_WRITE_VERTEX (v2);
#undef FIRST_VERTEX
}

static void
SIS_TAG (sis_agp_line) (GLcontext * ctx, GLuint vert0, GLuint vert1,
			GLuint pv)
{
  XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
  __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;

  struct vertex_buffer *VB = ctx->VB;

  DWORD dcSARGB;

  STEREO_SAMPLE(vert0);

#if 0
  if ((DWORD) AGP_CurrentPtr - (DWORD) AGP_StartPtr >= (AGP_ALLOC_SIZE - 0x10))
    {
      sis_FlushAGP (ctx);
      sis_StartAGP (ctx);
    }
#endif

#define FIRST_VERTEX 1
  SIS_AGP_WRITE_VERTEX (vert0);
#undef FIRST_VERTEX
#define FIRST_VERTEX 0
  SIS_AGP_WRITE_VERTEX (vert1);
#undef FIRST_VERTEX
}



/* TODO: get another path if not clipped */
static void
sis_line_clip( GLcontext * ctx,
	       sisVertexPtr *v0,
	       sisVertexPtr *v1 )
{
   XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
   __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;

   BoxPtr pExtents;
   int count;
   GLuint x, y;
  
   sis_get_drawable_origin (xmesa, &x, &y);
   sis_get_clip_rects (xmesa, &pExtents, &count);

   while (count--)
   {
      DWORD clipTopBottom, clipLeftRight;

      clipTopBottom = ((pExtents->y1 - y) << 13) | (pExtents->y2 - y - 1);
      clipLeftRight = ((pExtents->x1 - x) << 13) | (pExtents->x2 - x - 1);

      mWait3DCmdQueue (5);

      MMIO (REG_3D_ClipTopBottom, clipTopBottom);
      MMIO (REG_3D_ClipLeftRight, clipLeftRight);

      hwcx->LineFunc(ctx, v0, v1);
      mEndPrimitive ();

      pExtents++;
   }
   hwcx->GlobalFlag |= GFLAG_CLIPPING;
}



static void
sis_tri_clip (GLcontext * ctx,
	      sisVertexPtr v0,
	      sisVertexPtr v1,
	      sisVertexPtr v2)
{
   XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
   __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;

   BoxPtr pExtents;
   int count;
   GLuint x, y;

   sis_get_drawable_origin (xmesa, &x, &y);
   sis_get_clip_rects (xmesa, &pExtents, &count);

   while (count--)
   {
      DWORD clipTopBottom, clipLeftRight;

      clipTopBottom = ((pExtents->y1 - y) << 13) | (pExtents->y2 - y - 1);
      clipLeftRight = ((pExtents->x1 - x) << 13) | (pExtents->x2 - x - 1);

      mWait3DCmdQueue (5);

      MMIO (REG_3D_ClipTopBottom, clipTopBottom);
      MMIO (REG_3D_ClipLeftRight, clipLeftRight);

      hwcx->TriangleFunc(ctx, v0, v1, v2);
      mEndPrimitive ();

      pExtents++;
   }
   hwcx->GlobalFlag |= GFLAG_CLIPPING;
}

static __inline__ void sis_draw_point( GLcontext *ctx,
				       sisVertexPtr tmp )
{
   GLfloat sz = imesa->glCtx->Point._Size * .5;
   int vertsize = imesa->vertex_size;
   GLuint *vb = sisAllocDmaLow( imesa, 2 * 4 * vertsize );
   int j;
   
   /* Draw a point as a horizontal line.
    */
   *(float *)&vb[0] = tmp->v.x - sz + 0.125;
   for (j = 1 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;

   *(float *)&vb[0] = tmp->v.x + sz + 0.125;
   for (j = 1 ; j < vertsize ; j++)
      vb[j] = tmp->ui[j];
   vb += vertsize;
}



/***********************************************************************
 *          Macros for t_dd_tritmp.h to draw basic primitives          *
 ***********************************************************************/

#define TRI( a, b, c )				\
do { 						\
   if (0) fprintf(stderr, "hw TRI\n");		\
   if (DO_FALLBACK)				\
      imesa->draw_tri( imesa, a, b, c );	\
   else						\
      sis_draw_triangle( imesa, a, b, c );	\
} while (0)

#define QUAD( a, b, c, d )			\
do { 						\
   if (0) fprintf(stderr, "hw QUAD\n");		\
   if (DO_FALLBACK) {				\
      imesa->draw_tri( imesa, a, b, d );	\
      imesa->draw_tri( imesa, b, c, d );	\
   } else					\
      sis_draw_quad( imesa, a, b, c, d );	\
} while (0)

#define LINE( v0, v1 )				\
do { 						\
   if (0) fprintf(stderr, "hw LINE\n");		\
   if (DO_FALLBACK)				\
      imesa->draw_line( imesa, v0, v1 );	\
   else						\
      sis_draw_line( imesa, v0, v1 );		\
} while (0)

#define POINT( v0 )				\
do { 						\
   if (0) fprintf(stderr, "hw POINT\n");	\
   if (DO_FALLBACK)				\
      imesa->draw_point( imesa, v0 );		\
   else						\
      sis_draw_point( imesa, v0 );		\
} while (0)


/***********************************************************************
 *              Build render functions from dd templates               *
 ***********************************************************************/

#define SIS_OFFSET_BIT 	0x01
#define SIS_TWOSIDE_BIT	0x02
#define SIS_UNFILLED_BIT	0x04
#define SIS_FALLBACK_BIT	0x08
#define SIS_MAX_TRIFUNC	0x10


static struct {
   points_func	        points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[SIS_MAX_TRIFUNC];


#define DO_FALLBACK (IND & SIS_FALLBACK_BIT)
#define DO_OFFSET   (IND & SIS_OFFSET_BIT)
#define DO_UNFILLED (IND & SIS_UNFILLED_BIT)
#define DO_TWOSIDE  (IND & SIS_TWOSIDE_BIT)
#define DO_FLAT      0
#define DO_TRI       1
#define DO_QUAD      1
#define DO_LINE      1
#define DO_POINTS    1
#define DO_FULL_QUAD 1

#define HAVE_RGBA         1
#define HAVE_SPEC         1
#define HAVE_BACK_COLORS  0
#define HAVE_HW_FLATSHADE 1
#define VERTEX            sisVertex
#define TAB               rast_tab

#define SIS_COLOR(to, from) {			\
   to[0] = from[2];				\
   to[1] = from[1];				\
   to[2] = from[0];				\
   to[3] = from[3];				\
}

#define SIS_SPEC(to, from) {			\
   to[0] = from[2];				\
   to[1] = from[1];				\
   to[2] = from[0];				\
}

#define DEPTH_SCALE (1.0/0xffff)
#define UNFILLED_TRI unfilled_tri
#define UNFILLED_QUAD unfilled_quad
#define VERT_X(_v) _v->v.x
#define VERT_Y(_v) _v->v.y
#define VERT_Z(_v) _v->v.z
#define AREA_IS_CCW( a ) (a > 0)
#define GET_VERTEX(e) (imesa->verts + (e<<imesa->vertex_stride_shift))

#define VERT_SET_RGBA( v, c )    SIS_COLOR( v->ub4[coloroffset], c ) 
#define VERT_COPY_RGBA( v0, v1 ) v0->ui[coloroffset] = v1->ui[coloroffset]
#define VERT_SAVE_RGBA( idx )    color[idx] = v[idx]->ui[coloroffset]
#define VERT_RESTORE_RGBA( idx ) v[idx]->ui[coloroffset] = color[idx]   

#define VERT_SET_SPEC( v, c )    if (havespec) SIS_SPEC( v->ub4[5], c )
#define VERT_COPY_SPEC( v0, v1 ) if (havespec) COPY_3V(v0->ub4[5], v1->ub4[5])
#define VERT_SAVE_SPEC( idx )    if (havespec) spec[idx] = v[idx]->ui[5]
#define VERT_RESTORE_SPEC( idx ) if (havespec) v[idx]->ui[5] = spec[idx]

#define LOCAL_VARS(n)							\
   sisContextPtr imesa = SIS_CONTEXT(ctx);				\
   GLuint color[n], spec[n];						\
   GLuint coloroffset = (imesa->vertex_size == 4 ? 3 : 4);		\
   GLboolean havespec = (imesa->vertex_size > 4);			\
   (void) color; (void) spec; (void) coloroffset; (void) havespec;


/***********************************************************************
 *                Helpers for rendering unfilled primitives            *
 ***********************************************************************/

static const GLuint hw_prim[GL_POLYGON+1] = {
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

#define RASTERIZE(x) if (imesa->hw_primitive != hw_prim[x]) \
                        sisRasterPrimitive( ctx, x, hw_prim[x] )
#define RENDER_PRIMITIVE imesa->render_primitive
#define TAG(x) x
#define IND SIS_FALLBACK_BIT
#include "tnl_dd/t_dd_unfilled.h"
#undef IND

/***********************************************************************
 *                      Generate GL render functions                   *
 ***********************************************************************/

#define IND (0)
#define TAG(x) x
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_OFFSET_BIT)
#define TAG(x) x##_offset
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT|SIS_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_UNFILLED_BIT)
#define TAG(x) x##_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_OFFSET_BIT|SIS_UNFILLED_BIT)
#define TAG(x) x##_offset_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT|SIS_UNFILLED_BIT)
#define TAG(x) x##_twoside_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT|SIS_OFFSET_BIT|SIS_UNFILLED_BIT)
#define TAG(x) x##_twoside_offset_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_FALLBACK_BIT)
#define TAG(x) x##_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_OFFSET_BIT|SIS_FALLBACK_BIT)
#define TAG(x) x##_offset_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT|SIS_FALLBACK_BIT)
#define TAG(x) x##_twoside_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT|SIS_OFFSET_BIT|SIS_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_UNFILLED_BIT|SIS_FALLBACK_BIT)
#define TAG(x) x##_unfilled_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_OFFSET_BIT|SIS_UNFILLED_BIT|SIS_FALLBACK_BIT)
#define TAG(x) x##_offset_unfilled_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT|SIS_UNFILLED_BIT|SIS_FALLBACK_BIT)
#define TAG(x) x##_twoside_unfilled_fallback
#include "tnl_dd/t_dd_tritmp.h"

#define IND (SIS_TWOSIDE_BIT|SIS_OFFSET_BIT|SIS_UNFILLED_BIT| \
	     SIS_FALLBACK_BIT)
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
sis_fallback_tri( sisContextPtr imesa, 
		  sisVertex *v0, 
		  sisVertex *v1, 
		  sisVertex *v2 )
{
   GLcontext *ctx = imesa->glCtx;
   SWvertex v[3];
   sis_translate_vertex( ctx, v0, &v[0] );
   sis_translate_vertex( ctx, v1, &v[1] );
   sis_translate_vertex( ctx, v2, &v[2] );
   _swrast_Triangle( ctx, &v[0], &v[1], &v[2] );
}


static void 
sis_fallback_line( sisContextPtr imesa,
		   sisVertex *v0,
		   sisVertex *v1 )
{
   GLcontext *ctx = imesa->glCtx;
   SWvertex v[2];
   sis_translate_vertex( ctx, v0, &v[0] );
   sis_translate_vertex( ctx, v1, &v[1] );
   _swrast_Line( ctx, &v[0], &v[1] );
}


static void 
sis_fallback_point( sisContextPtr imesa, 
		    sisVertex *v0 )
{
   GLcontext *ctx = imesa->glCtx;
   SWvertex v[1];
   sis_translate_vertex( ctx, v0, &v[0] );
   _swrast_Point( ctx, &v[0] );
}



/**********************************************************************/
/*               Render unclipped begin/end objects                   */
/**********************************************************************/

#define IND 0
#define V(x) (sisVertex *)(vertptr + ((x)<<vertshift))
#define RENDER_POINTS( start, count )	\
   for ( ; start < count ; start++) POINT( V(ELT(start)) );
#define RENDER_LINE( v0, v1 )         LINE( V(v0), V(v1) )
#define RENDER_TRI(  v0, v1, v2 )     TRI(  V(v0), V(v1), V(v2) )
#define RENDER_QUAD( v0, v1, v2, v3 ) QUAD( V(v0), V(v1), V(v2), V(v3) )
#define INIT(x) sisRenderPrimitive( ctx, x )
#undef LOCAL_VARS
#define LOCAL_VARS						\
    sisContextPtr imesa = SIS_CONTEXT(ctx);			\
    GLubyte *vertptr = (GLubyte *)imesa->verts;			\
    const GLuint vertshift = imesa->vertex_stride_shift;       	\
    const GLuint * const elt = TNL_CONTEXT(ctx)->vb.Elts;	\
    (void) elt;
#define RESET_STIPPLE 
#define RESET_OCCLUSION 
#define PRESERVE_VB_DEFS
#define ELT(x) x
#define TAG(x) sis_##x##_verts
#include "tnl/t_vb_rendertmp.h"
#undef ELT
#undef TAG
#define TAG(x) sis_##x##_elts
#define ELT(x) elt[x]
#include "tnl/t_vb_rendertmp.h"

/**********************************************************************/
/*                   Render clipped primitives                        */
/**********************************************************************/



static void sisRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				  GLuint n )
{
   sisContextPtr imesa = SIS_CONTEXT(ctx);
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLuint prim = imesa->render_primitive;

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

   /* Restore the render primitive
    */
   if (prim != GL_POLYGON)
      tnl->Driver.RenderPrimitive( ctx, prim );
}

static void sisRenderClippedLine( GLcontext *ctx, GLuint ii, GLuint jj )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   if (tnl->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderProjectInterpVerts( ctx );
   tnl->Driver.LineFunc( ctx, ii, jj );
}

static void sisFastRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				      GLuint n )
{
   sisContextPtr imesa = SIS_CONTEXT( ctx );
   GLuint vertsize = imesa->vertex_size;
   GLuint *vb = sisAllocDmaLow( imesa, (n-2) * 3 * 4 * vertsize );
   GLubyte *vertptr = (GLubyte *)imesa->verts;			
   const GLuint vertshift = imesa->vertex_stride_shift;       	
   const GLuint *start = (const GLuint *)V(elts[0]);
   int i,j;

   for (i = 2 ; i < n ; i++) {
      COPY_DWORDS( j, vb, vertsize, start );
      COPY_DWORDS( j, vb, vertsize, V(elts[i-1]) );
      COPY_DWORDS( j, vb, vertsize, V(elts[i]) );
   }
}

/**********************************************************************/
/*                    Choose render functions                         */
/**********************************************************************/



#define _SIS_NEW_RENDERSTATE (_DD_NEW_LINE_STIPPLE |		\
			       _DD_NEW_TRI_UNFILLED |		\
			       _DD_NEW_TRI_LIGHT_TWOSIDE |	\
			       _DD_NEW_TRI_OFFSET |		\
			       _DD_NEW_TRI_STIPPLE |		\
			       _NEW_POLYGONSTIPPLE)

#define POINT_FALLBACK (0)
#define LINE_FALLBACK (DD_LINE_STIPPLE)
#define TRI_FALLBACK (0)
#define ANY_FALLBACK_FLAGS (POINT_FALLBACK|LINE_FALLBACK|TRI_FALLBACK|\
                            DD_TRI_STIPPLE)
#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET|DD_TRI_UNFILLED)

static void sisChooseRenderState(GLcontext *ctx)
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   sisContextPtr imesa = SIS_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;

   if (flags & (ANY_FALLBACK_FLAGS|ANY_RASTER_FLAGS)) {
      if (flags & ANY_RASTER_FLAGS) {
	 if (flags & DD_TRI_LIGHT_TWOSIDE)    index |= SIS_TWOSIDE_BIT;
	 if (flags & DD_TRI_OFFSET)	      index |= SIS_OFFSET_BIT;
	 if (flags & DD_TRI_UNFILLED)	      index |= SIS_UNFILLED_BIT;
      }

      imesa->draw_point = sis_draw_point;
      imesa->draw_line = sis_draw_line;
      imesa->draw_tri = sis_draw_triangle;

      /* Hook in fallbacks for specific primitives.
       */
      if (flags & ANY_FALLBACK_FLAGS)
      {
	 if (flags & POINT_FALLBACK) 
	    imesa->draw_point = sis_fallback_point;
	 
	 if (flags & LINE_FALLBACK) 
	    imesa->draw_line = sis_fallback_line;
	 
	 if (flags & TRI_FALLBACK) 
	    imesa->draw_tri = sis_fallback_tri;
	 
	 if ((flags & DD_TRI_STIPPLE) && !imesa->stipple_in_hw)
	    imesa->draw_tri = sis_fallback_tri;
      
	 index |= SIS_FALLBACK_BIT;
      }
   }

   if (imesa->renderindex != index) {
      imesa->renderindex = index;

      tnl->Driver.PointsFunc = rast_tab[index].points;
      tnl->Driver.LineFunc = rast_tab[index].line;
      tnl->Driver.TriangleFunc = rast_tab[index].triangle;
      tnl->Driver.QuadFunc = rast_tab[index].quad;
         
      if (index == 0) {
	 tnl->Driver.RenderTabVerts = sis_render_tab_verts;
	 tnl->Driver.RenderTabElts = sis_render_tab_elts;
	 tnl->Driver.RenderClippedLine = line; /* from tritmp.h */
	 tnl->Driver.RenderClippedPolygon = sisFastRenderClippedPoly;
      } else {
	 tnl->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 tnl->Driver.RenderTabElts = _tnl_render_tab_elts;
	 tnl->Driver.RenderClippedLine = sisRenderClippedLine;
	 tnl->Driver.RenderClippedPolygon = sisRenderClippedPoly;
      }
   }
}

static const GLenum reduced_prim[GL_POLYGON+1] = {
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


/**********************************************************************/
/*                 High level hooks for t_vb_render.c                 */
/**********************************************************************/



/* Determine the rasterized primitive when not drawing unfilled 
 * polygons.
 *
 * Used only for the default render stage which always decomposes
 * primitives to trianges/lines/points.  For the accelerated stage,
 * which renders strips as strips, the equivalent calculations are
 * performed in sisrender.c.
 */
static void sisRenderPrimitive( GLcontext *ctx, GLenum prim )
{
   sisContextPtr imesa = SIS_CONTEXT(ctx);
   GLuint rprim = reduced_prim[prim];

   imesa->render_primitive = prim;

   if (rprim == GL_TRIANGLES && (ctx->_TriangleCaps & DD_TRI_UNFILLED))
      return;
       
   if (imesa->reduced_primitive != rprim ||
       hw_prim[prim] != imesa->hw_primitive) {
      sisRasterPrimitive( ctx, rprim, hw_prim[prim] );
   }
}


void
sis_RenderStart (GLcontext * ctx)
{
  XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
  __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;

  LOCK_HARDWARE ();

  if (hwcx->Primitive & hwcx->swRenderFlag)
    {
      WaitEngIdle (hwcx);
    }

  if (ctx->Texture.ReallyEnabled)
    {
      sis_validate_texture (ctx);
      if (hwcx->swRenderFlag & SIS_SW_TEXTURE)
        {
          hwcx->swForceRender = GL_TRUE;
          gl_update_state(ctx);
          hwcx->swForceRender = GL_FALSE;
        }
      else
        {
          if (hwcx->GlobalFlag & GFLAG_TEXTURE_STATES)
            sis_update_texture_state (hwcx);
        }
    }

  if (hwcx->GlobalFlag & GFLAG_RENDER_STATES)
    {
      sis_update_render_state (hwcx, 0);
    }

  if (hwcx->UseAGPCmdMode)
    {
      sis_StartAGP (ctx);
    }
  
#if defined(SIS_DUMP)
   d2f_once (ctx);
#endif
}

void
sis_RenderFinish (GLcontext * ctx)
{
  XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
  __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;

  if (hwcx->UseAGPCmdMode)
    {
      sis_FlushAGP (ctx);
    }

  UNLOCK_HARDWARE ();
}

void
sis_ReducedPrimitiveChange (GLcontext * ctx, GLenum primitive)
{
  XMesaContext xmesa = (XMesaContext) ctx->DriverCtx;
  __GLSiScontext *hwcx = (__GLSiScontext *) xmesa->private;
  
  /* it is possible several primitive types per VB */
  if (hwcx->UseAGPCmdMode)
    {
      sis_FlushAGP (ctx);
      sis_StartAGP (ctx);
    }
  else
    {
      mEndPrimitive();
      
      /* 
       * do nothing now because each hw's primitive-type will be set 
       * per primitive 
       */
      
      /* TODO: if above rule changes, remember to modify */
    }

  hwcx->AGPParseSet &= ~0xf;
  switch (primitive)
    {
    case GL_POINT:
    case GL_POINTS:
      hwcx->Primitive = SIS_SW_POINT;
      hwcx->AGPParseSet |= 0x0;
      break;
    case GL_LINE:
    case GL_LINES:
      hwcx->Primitive = SIS_SW_LINE;
      hwcx->AGPParseSet |= 0x4;
      break;
    case GL_POLYGON:
      hwcx->Primitive = SIS_SW_TRIANGLE;
      hwcx->AGPParseSet |= 0x8;
      break;
    }
}



static void sisRunPipeline( GLcontext *ctx )
{
   sisContextPtr imesa = SIS_CONTEXT(ctx);

   if (imesa->new_state) {
      if (imesa->new_state & _NEW_TEXTURE) 
	 sisUpdateTextureState( ctx );	/* may modify imesa->new_state */

      if (!imesa->Fallback) {
	 if (imesa->new_state & _SIS_NEW_VERTEX)
	    sisChooseVertexState( ctx );
      
	 if (imesa->new_state & _SIS_NEW_RENDERSTATE)
	    sisChooseRenderState( ctx );
      }

      imesa->new_state = 0;
   }
   
   _tnl_run_pipeline( ctx );
}

static void sisRenderStart( GLcontext *ctx )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);

   /* Check for projective textureing.  Make sure all texcoord
    * pointers point to something.  (fix in mesa?)  
    */
   sisCheckTexSizes( ctx );

   /* If using old interp, may need to import data, etc.
    */
   if (tnl->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderStart( ctx );
}

static void sisRenderFinish( GLcontext *ctx )
{
   if (SIS_CONTEXT(ctx)->RenderIndex & SIS_FALLBACK_BIT)
      _swrast_flush( ctx );
}




/* System to flush dma and emit state changes based on the rasterized
 * primitive.
 */
void sisRasterPrimitive( GLcontext *ctx, 
			 GLenum rprim,
			 GLuint hwprim )
{
   sisContextPtr imesa = SIS_CONTEXT(ctx);

   switch (rprim) {
   case GL_TRIANGLES:
      break;
   case GL_LINES:
      break;
   case GL_POINTS:
      break;
   default:
      return;
   }

   imesa->reduced_primitive = rprim;

   if (hwprim != imesa->hw_primitive) {
      SIS_STATECHANGE(imesa, 0);
      imesa->hw_primitive = hwprim;
   }
}

/**********************************************************************/
/*           Transition to/from hardware rasterization.               */
/**********************************************************************/


void sisFallback( sisContextPtr imesa, GLuint bit, GLboolean mode )
{
   GLcontext *ctx = imesa->glCtx;
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   GLuint oldfallback = imesa->Fallback;

   if (0) fprintf(stderr, "%s old %x bit %x mode %d\n", __FUNCTION__,
		  imesa->Fallback, bit, mode );

   if (mode) {
      imesa->Fallback |= bit;
      if (oldfallback == 0) {
	 if (0) fprintf(stderr, "ENTER FALLBACK\n");
	 SIS_FIREVERTICES(imesa);
	 tnl->Driver.PointsFunc = _swsetup_Points;
	 tnl->Driver.LineFunc = _swsetup_Line;
	 tnl->Driver.TriangleFunc = _swsetup_Triangle;
	 tnl->Driver.QuadFunc = _swsetup_Quad;
	 tnl->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 tnl->Driver.RenderTabElts = _tnl_render_tab_elts;
	 tnl->Driver.BuildProjectedVertices = _swsetup_BuildProjectedVertices;
	 tnl->Driver.RenderStart = _swsetup_RenderStart;
	 tnl->Driver.RenderFinish = _swsetup_RenderFinish;
	 tnl->Driver.RenderPrimitive = _swsetup_RenderPrimitive;
	 tnl->Driver.RenderInterp = _swsetup_RenderInterp;
	 tnl->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
	 tnl->Driver.RenderClippedLine = _swsetup_RenderClippedLine;
	 tnl->Driver.RenderClippedPolygon = _swsetup_RenderClippedPolygon;
	 imesa->renderindex = ~0;
      }
   }
   else {
      imesa->Fallback &= ~bit;
      if (oldfallback == bit) {
	 if (0) fprintf(stderr, "LEAVE FALLBACK\n");
	 _swrast_flush( ctx );
	 tnl->Driver.RenderStart = sisRenderStart;
	 tnl->Driver.RenderPrimitive = sisRenderPrimitive;
	 tnl->Driver.RenderFinish = sisRenderFinish;
	 tnl->Driver.BuildProjectedVertices = sisBuildVertices;
	 imesa->new_state |= (_SIS_NEW_RENDERSTATE|_SIS_NEW_VERTEX);
      }
   }
}


/**********************************************************************/
/*                            Initialization.                         */
/**********************************************************************/


void sisInitTriFuncs( GLcontext *ctx )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   static int firsttime = 1;

   if (firsttime) {
      init_rast_tab();
      firsttime = 0;
   }

   tnl->Driver.RunPipeline = sisRunPipeline;
   tnl->Driver.RenderStart = sisRenderStart;
   tnl->Driver.RenderFinish = sisRenderFinish; 
   tnl->Driver.RenderPrimitive = sisRenderPrimitive;
   tnl->Driver.ResetLineStipple = _swrast_ResetLineStipple;
   tnl->Driver.RenderInterp = _swsetup_RenderInterp;
   tnl->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   tnl->Driver.BuildProjectedVertices = sisBuildVertices;
}
