/* $XFree86$ */
/**************************************************************************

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

#include "ffb_tris.h"
#include "ffb_lines.h"
#include "ffb_points.h"
#include "ffb_state.h"
#include "ffb_vb.h"
#include "ffb_ioctl.h"

static void ffbRenderPrimitive( GLcontext *ctx, GLenum prim );


/***********************************************************************
 *              Build render functions from dd templates               *
 ***********************************************************************/



#define FFB_OFFSET_BIT  	0x01
#define FFB_TWOSIDE_BIT 	0x02
#define FFB_UNFILLED_BIT	0x04
#define FFB_MAX_TRIFUNC 	0x08


static struct {
   points_func	        points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[FFB_MAX_TRIFUNC];


#define DO_OFFSET   (IND & FFB_OFFSET_BIT)
#define DO_UNFILLED (IND & FFB_UNFILLED_BIT)
#define DO_TWOSIDE  (IND & FFB_TWOSIDE_BIT)
#define DO_FLAT      0
#define DO_FULL_QUAD 1

#define QUAD( a, b, c, d ) fmesa->draw_quad( ctx, a, b, c, d )
#define TRI( a, b, c )     fmesa->draw_tri( ctx, a, b, c )
#define LINE( a, b )       fmesa->draw_line( ctx, a, b )
#define POINT( a )         fmesa->draw_point( ctx, a )

#define HAVE_RGBA         1
#define HAVE_SPEC         0
#define HAVE_HW_FLATSHADE 1
#define VERTEX            ffbVertex
#define TAB               rast_tab

#define DEPTH_SCALE       1.0
#define UNFILLED_TRI      unfilled_tri
#define UNFILLED_QUAD     unfilled_quad
#define VERT_X(_v)        FFB_COORD_TO_FLOAT(_v->x)
#define VERT_Y(_v)        FFB_COORD_TO_FLOAT(_v->y)
#define VERT_Z(_v)        FFB_Z_TO_FLOAT(_v->z)
#define VERT_SET_Z(_v,_z) _v->z = FFB_Z_FROM_FLOAT(_z)
#define VERT_Z_ADD(_v,_z) _v->z += FFB_Z_FROM_FLOAT(_z)
#define AREA_IS_CCW( a )  (a > 0)
#define GET_VERTEX(e)     (fmesa->verts[e])

#define VERT_COPY_RGBA1( _v )     _v->color[0] = _v->color[1]
#define VERT_SAVE_RGBA( idx )     color[idx] = v[idx]->color[0]
#define VERT_RESTORE_RGBA( idx )  v[idx]->color[0] = color[idx]   

#define LOCAL_VARS(n)				\
   ffbContextPtr fmesa = FFB_CONTEXT(ctx);	\
   ffb_color color[n];				\
   (void) color;


/***********************************************************************
 *                Helpers for rendering unfilled primitives            *
 ***********************************************************************/

#define RASTERIZE(x) if (fmesa->hw_primitive != hw_prim[x]) \
                        ffbRasterPrimitive( ctx, x, hw_prim[x] )
#define RENDER_PRIMITIVE fmesa->render_primitive
#define TAG(x) x
#include "tnl_dd/t_dd_unfilled.h"

/***********************************************************************
 *                      Generate GL render functions                   *
 ***********************************************************************/

#define IND (0)
#define TAG(x) x
#include "tnl_dd/t_dd_tritmp.h"

#define IND (FFB_OFFSET_BIT)
#define TAG(x) x##_offset
#include "tnl_dd/t_dd_tritmp.h"

#define IND (FFB_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "tnl_dd/t_dd_tritmp.h"

#define IND (FFB_TWOSIDE_BIT|FFB_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "tnl_dd/t_dd_tritmp.h"

#define IND (FFB_UNFILLED_BIT)
#define TAG(x) x##_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (FFB_OFFSET_BIT|FFB_UNFILLED_BIT)
#define TAG(x) x##_offset_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (FFB_TWOSIDE_BIT|FFB_UNFILLED_BIT)
#define TAG(x) x##_twoside_unfilled
#include "tnl_dd/t_dd_tritmp.h"

#define IND (FFB_TWOSIDE_BIT|FFB_OFFSET_BIT|FFB_UNFILLED_BIT)
#define TAG(x) x##_twoside_offset_unfilled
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
}


/**********************************************************************/
/*                    Choose render functions                         */
/**********************************************************************/



#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET|DD_TRI_UNFILLED)

void ffbChooseRenderState(GLcontext *ctx)
{
   ffbContextPtr fmesa = FFB_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;

   /* Per-primitive fallbacks and the selection of fmesa->draw_* are
    * handled elsewhere.
    */
   if (flags & ANY_RASTER_FLAGS) {
      if (flags & DD_TRI_LIGHT_TWOSIDE)       index |= FFB_TWOSIDE_BIT;
      if (flags & DD_TRI_OFFSET)	      index |= FFB_OFFSET_BIT;
      if (flags & DD_TRI_UNFILLED)	      index |= FFB_UNFILLED_BIT;
   }

   if (fmesa->renderindex != index) {
      fmesa->renderindex = index;

      ctx->Driver.PointsFunc = rast_tab[index].points;
      ctx->Driver.LineFunc = rast_tab[index].line;
      ctx->Driver.TriangleFunc = rast_tab[index].triangle;
      ctx->Driver.QuadFunc = rast_tab[index].quad;
   }
}


/**********************************************************************/
/*                            Initialization.                         */
/**********************************************************************/


void ffbInitTriFuncs( GLcontext *ctx )
{
   static int firsttime = 1;

   if (firsttime) {
      init_rast_tab();
      firsttime = 0;
   }

   ctx->Driver.RenderStart = ffbRenderStart;
   ctx->Driver.RenderFinish = ffbRenderFinish; 
   ctx->Driver.RenderPrimitive = ffbRenderPrimitive;
   ctx->Driver.ResetLineStipple = _swrast_ResetLineStipple;
   ctx->Driver.RenderInterp = _swsetup_RenderInterp;
   ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   ctx->Driver.BuildProjectedVertices = ffbValidateBuildProjVerts;
   ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
   ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
   ctx->Driver.RenderClippedLine = ffbRenderClippedLine;
   ctx->Driver.RenderClippedPolygon = ffbRenderClippedPoly;
}


/**********************************************************************/
/*           Transition to/from hardware rasterization.               */
/**********************************************************************/


void ffbFallback( ffbContextPtr fmesa, GLuint bit, GLboolean mode )
{
   GLcontext *ctx = fmesa->glCtx;
   GLuint oldfallback = fmesa->Fallback;

/*     fprintf(stderr, "%s old %x bit %x mode %d\n", __FUNCTION__, */
/*  	   fmesa->Fallback, bit, mode ); */

   if (mode) {
      fmesa->Fallback |= bit;
      if (oldfallback == 0) {
	 FFB_FIREVERTICES(fmesa);
	 ctx->Driver.PointsFunc = _swsetup_Points;
	 ctx->Driver.LineFunc = _swsetup_Line;
	 ctx->Driver.TriangleFunc = _swsetup_Triangle;
	 ctx->Driver.QuadFunc = _swsetup_Quad;
	 ctx->Driver.BuildProjectedVertices = _swsetup_BuildProjectedVertices;
	 ctx->Driver.RenderStart = _swsetup_RenderStart;
	 ctx->Driver.RenderFinish = _swsetup_RenderFinish;
	 ctx->Driver.RenderPrimitive = _swsetup_RenderPrimitive;
	 ctx->Driver.RenderInterp = _swsetup_RenderInterp;
	 ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
	 ctx->Driver.RenderClippedLine = _swsetup_RenderClippedLine;
	 ctx->Driver.RenderClippedPolygon = _swsetup_RenderClippedPolygon;
	 fmesa->renderindex = ~0;
      }
   }
   else {
      fmesa->Fallback &= ~bit;
      if (oldfallback == bit) {
	 _swrast_flush( ctx );
	 ctx->Driver.RenderStart = ffbRenderStart;
	 ctx->Driver.RenderPrimitive = ffbRenderPrimitive;
	 ctx->Driver.RenderFinish = ffbRenderFinish;
	 ctx->Driver.BuildProjectedVertices = ffbValidateBuildProjVerts;
	 fmesa->new_state |= _FFB_NEW_RENDERSTATE;
      }
   }
}



void ffbInitDDRenderFuncs( GLcontext *ctx )
{
   static int firsttime = 1;

   if (firsttime) {
      init_rast_tab();
      firsttime = 0;
   }

   ctx->Driver.RenderStart = ffbRenderStart;
   ctx->Driver.RenderFinish = ffbRenderFinish; 
   ctx->Driver.RenderPrimitive = ffbRenderPrimitive;
   ctx->Driver.ResetLineStipple = _swrast_ResetLineStipple;
   ctx->Driver.RenderInterp = _swsetup_RenderInterp;
   ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
   ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
   ctx->Driver.BuildProjectedVertices = ffbValidateBuildProjVerts;
}
