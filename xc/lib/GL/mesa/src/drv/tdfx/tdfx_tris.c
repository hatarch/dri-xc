/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "tdfx_context.h"
#include "tdfx_tris.h"

#include "pipeline.h"

static struct {
   points_func		points;
   line_func    	line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[TDFX_MAX_TRIFUNC];

#define TDFX_COLOR( to, from )						\
   do {									\
      (to)[0] = (from)[2];						\
      (to)[1] = (from)[1];						\
      (to)[2] = (from)[0];						\
      (to)[3] = (from)[3];						\
   } while (0)


static void tdfxPrintRenderState( const char *msg, GLuint state )
{
   fprintf( stderr, "%s: (0x%x) %s%s%s%s\n",
	    msg, state,
	    (state & TDFX_FLAT_BIT)       ? "flat, "       : "",
	    (state & TDFX_OFFSET_BIT)     ? "offset, "     : "",
	    (state & TDFX_TWOSIDE_BIT)    ? "twoside, "    : "",
	    (state & TDFX_CLIPRECT_BIT)   ? "cliprects, "  : "");
}


#define IND (0)
#define TAG(x) x
#include "tdfx_tritmp.h"

#define IND (TDFX_FLAT_BIT)
#define TAG(x) x##_flat
#include "tdfx_tritmp.h"

#define IND (TDFX_OFFSET_BIT)
#define TAG(x) x##_offset
#include "tdfx_tritmp.h"

#define IND (TDFX_OFFSET_BIT | TDFX_FLAT_BIT)
#define TAG(x) x##_offset_flat
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT | TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_flat
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT | TDFX_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT | TDFX_OFFSET_BIT | TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_offset_flat
#include "tdfx_tritmp.h"

#define IND (TDFX_CLIPRECT_BIT)
#define TAG(x) x##_cliprect
#include "tdfx_tritmp.h"

#define IND (TDFX_FLAT_BIT | TDFX_CLIPRECT_BIT)
#define TAG(x) x##_flat_cliprect
#include "tdfx_tritmp.h"

#define IND (TDFX_OFFSET_BIT | TDFX_CLIPRECT_BIT)
#define TAG(x) x##_offset_cliprect
#include "tdfx_tritmp.h"

#define IND (TDFX_OFFSET_BIT | TDFX_FLAT_BIT | TDFX_CLIPRECT_BIT)
#define TAG(x) x##_offset_flat_cliprect
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT | TDFX_CLIPRECT_BIT)
#define TAG(x) x##_twoside_cliprect
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT | TDFX_FLAT_BIT | TDFX_CLIPRECT_BIT)
#define TAG(x) x##_twoside_flat_cliprect
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT | TDFX_OFFSET_BIT | TDFX_CLIPRECT_BIT)
#define TAG(x) x##_twoside_offset_cliprect
#include "tdfx_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT | TDFX_OFFSET_BIT | TDFX_FLAT_BIT | TDFX_CLIPRECT_BIT)
#define TAG(x) x##_twoside_offset_flat_cliprect
#include "tdfx_tritmp.h"


void tdfxDDTriangleFuncsInit( void )
{
   init();
   init_flat();
   init_offset();
   init_offset_flat();
   init_twoside();
   init_twoside_flat();
   init_twoside_offset();
   init_twoside_offset_flat();

   init_cliprect();
   init_flat_cliprect();
   init_offset_cliprect();
   init_offset_flat_cliprect();
   init_twoside_cliprect();
   init_twoside_flat_cliprect();
   init_twoside_offset_cliprect();
   init_twoside_offset_flat_cliprect();
}


#define ALL_FALLBACK	(DD_SELECT | DD_FEEDBACK)
#define POINT_FALLBACK	(ALL_FALLBACK | DD_POINT_SMOOTH | DD_POINT_ATTEN)
#define LINE_FALLBACK	(ALL_FALLBACK | DD_LINE_STIPPLE)
#define TRI_FALLBACK	(ALL_FALLBACK | DD_TRI_SMOOTH | DD_TRI_STIPPLE | DD_TRI_UNFILLED)
#define ANY_FALLBACK	(POINT_FALLBACK | LINE_FALLBACK | TRI_FALLBACK | DD_LINE_SMOOTH)

/* Setup the Point, Line, Triangle and Quad functions based on the
 * current rendering state.  Wherever possible, use the hardware to
 * render the primitive.  Otherwise, fallback to software rendering.
 */
void tdfxDDChooseRenderState( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   GLuint flags = ctx->TriangleCaps;
   CARD32 index = 0;

   if ( fxMesa->Fallback ) {
      fxMesa->RenderIndex = TDFX_FALLBACK_BIT;
      return;
   }

   if ( flags & (DD_FLATSHADE | DD_TRI_LIGHT_TWOSIDE | DD_TRI_OFFSET) ) {
      if ( flags & DD_FLATSHADE )		index |= TDFX_FLAT_BIT;
      if ( flags & DD_TRI_LIGHT_TWOSIDE )	index |= TDFX_TWOSIDE_BIT;
      if ( flags & DD_TRI_OFFSET )		index |= TDFX_OFFSET_BIT;
   }

   if ( fxMesa->numClipRects > 1 )
      index |= TDFX_CLIPRECT_BIT;

   fxMesa->PointsFunc	= rast_tab[index].points;
   fxMesa->LineFunc	= rast_tab[index].line;
   fxMesa->TriangleFunc	= rast_tab[index].triangle;
   fxMesa->QuadFunc	= rast_tab[index].quad;
   fxMesa->RenderIndex = index;
   fxMesa->IndirectTriangles = 0;

   if ( flags & ANY_FALLBACK ) {
      if ( flags & POINT_FALLBACK ) {
	 fxMesa->PointsFunc = 0;
	 fxMesa->IndirectTriangles |= DD_POINT_SW_RASTERIZE;
	 fxMesa->RenderIndex |= TDFX_FALLBACK_BIT;
      }

      if ( flags & LINE_FALLBACK ) {
	 fxMesa->LineFunc = 0;
	 fxMesa->IndirectTriangles |= DD_LINE_SW_RASTERIZE;
	 fxMesa->RenderIndex |= TDFX_FALLBACK_BIT;
      }

      if ( flags & TRI_FALLBACK ) {
	 fxMesa->TriangleFunc = 0;
	 fxMesa->QuadFunc = 0;
	 fxMesa->IndirectTriangles |= (DD_TRI_SW_RASTERIZE |
				       DD_QUAD_SW_RASTERIZE);
	 fxMesa->RenderIndex |= TDFX_FALLBACK_BIT;
      }

      /* Special case:  wide, AA lines must be done in software */
      if (flags & DD_LINE_SMOOTH) {
         if (ctx->Line.Width != 1.0) {
            fxMesa->LineFunc = 0;
            fxMesa->IndirectTriangles |= DD_LINE_SW_RASTERIZE;
            fxMesa->RenderIndex |= TDFX_FALLBACK_BIT;
         }
      }
   }

   if ( 0 ) {
      gl_print_tri_caps( "tricaps", ctx->TriangleCaps );
      tdfxPrintRenderState( "tdfx render state", fxMesa->RenderIndex );
   }
}


void tdfxDDToggleTriCliprects( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   int oldidx = fxMesa->RenderIndex;
   int newidx;
       
   if (fxMesa->numClipRects > 1) 
      newidx = (fxMesa->RenderIndex |= TDFX_CLIPRECT_BIT);
   else
      newidx = (fxMesa->RenderIndex &= ~TDFX_CLIPRECT_BIT);

   if (ctx->Driver.TriangleFunc == rast_tab[oldidx].triangle)
      ctx->Driver.TriangleFunc = rast_tab[newidx].triangle;

   if (ctx->Driver.QuadFunc == rast_tab[oldidx].quad)
      ctx->Driver.QuadFunc = rast_tab[newidx].quad;

   if (ctx->Driver.LineFunc == rast_tab[oldidx].line)
      ctx->Driver.LineFunc = rast_tab[newidx].line;

   if (ctx->Driver.PointsFunc == rast_tab[oldidx].points)
      ctx->Driver.PointsFunc = rast_tab[newidx].points;

   if (ctx->TriangleFunc == rast_tab[oldidx].triangle)
      ctx->TriangleFunc = rast_tab[newidx].triangle;

   if (ctx->QuadFunc == rast_tab[oldidx].quad)
      ctx->QuadFunc = rast_tab[newidx].quad;

   if (0)
      tdfxPrintRenderState( "toggle tdfx render state", fxMesa->RenderIndex );
}
