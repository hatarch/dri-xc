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
} rast_tab[0x20];

#define TDFX_COLOR( to, from )						\
   do {									\
      (to)[0] = (from)[2];						\
      (to)[1] = (from)[1];						\
      (to)[2] = (from)[0];						\
      (to)[3] = (from)[3];						\
   } while (0)

static void tdfx_null_quad( GLcontext *ctx, GLuint v0, GLuint v1,
			    GLuint v2, GLuint v3, GLuint pv ) 
{
}
static void tdfx_null_triangle( GLcontext *ctx, GLuint v0,
				GLuint v1, GLuint v2, GLuint pv ) {
}
static void tdfx_null_line( GLcontext *ctx, GLuint v1, GLuint v2, GLuint pv ) {
}

static void tdfx_null_points( GLcontext *ctx, GLuint first, GLuint last ) {
}

static void tdfxPrintRenderState( const char *msg, GLuint state )
{
   fprintf( stderr, "%s: (0x%x) %s%s%s%s%s\n",
	    msg, state,
	    (state & TDFX_FLAT_BIT)       ? "flat, "       : "",
	    (state & TDFX_OFFSET_BIT)     ? "offset, "     : "",
	    (state & TDFX_TWOSIDE_BIT)    ? "twoside, "    : "",
	    (state & TDFX_NODRAW_BIT)     ? "no-draw, "    : "",
	    (state & TDFX_FALLBACK_BIT)   ? "fallback"     : "" );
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


void tdfxDDTriangleFuncsInit( void )
{
   int i;

   init();
   init_flat();
   init_offset();
   init_offset_flat();
   init_twoside();
   init_twoside_flat();
   init_twoside_offset();
   init_twoside_offset_flat();

   for ( i = 0 ; i < Elements(rast_tab) ; i++ ) {
      if ( i & TDFX_NODRAW_BIT ) {
	 rast_tab[i].points	= tdfx_null_points;
	 rast_tab[i].line	= tdfx_null_line;
	 rast_tab[i].triangle	= tdfx_null_triangle;
	 rast_tab[i].quad	= tdfx_null_quad;
      }
   }
}


/* FIXME: Only enable software fallback for stencil in 16 bpp mode after
 * we have hardware stencil support.
 */
#define ALL_FALLBACK	(DD_MULTIDRAW | DD_SELECT | DD_FEEDBACK)
#define POINT_FALLBACK	(ALL_FALLBACK | DD_POINT_SMOOTH)
#define LINE_FALLBACK	(ALL_FALLBACK | DD_LINE_SMOOTH | DD_LINE_STIPPLE)
#define TRI_FALLBACK	(ALL_FALLBACK | DD_TRI_SMOOTH | DD_TRI_STIPPLE | DD_TRI_UNFILLED)
#define ANY_FALLBACK	(POINT_FALLBACK | LINE_FALLBACK | TRI_FALLBACK)

/* Setup the Point, Line, Triangle and Quad functions based on the
 * current rendering state.  Wherever possible, use the hardware to
 * render the primitive.  Otherwise, fallback to software rendering.
 */
void tdfxDDChooseRenderState( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   GLuint flags = ctx->TriangleCaps;
   CARD32 index = 0;
   const GLuint stencilBit = fxMesa->haveHwStencil ? 0 : DD_STENCIL;

   if ( fxMesa->Fallback ) {
      fxMesa->RenderIndex = TDFX_FALLBACK_BIT;
      return;
   }

   /* We CAN do MULTIDRAW if colormask = {false, false, false, false} */
   if (*((GLuint *) ctx->Color.ColorMask) == 0)
      flags &= ~DD_MULTIDRAW;

   if ( flags & (DD_FLATSHADE | DD_TRI_LIGHT_TWOSIDE | DD_TRI_OFFSET) ) {
      if ( flags & DD_FLATSHADE )		index |= TDFX_FLAT_BIT;
      if ( flags & DD_TRI_LIGHT_TWOSIDE )	index |= TDFX_TWOSIDE_BIT;
#if 1
      if ( flags & DD_TRI_OFFSET )		index |= TDFX_OFFSET_BIT;
#endif
   }

   fxMesa->PointsFunc	= rast_tab[index].points;
   fxMesa->LineFunc	= rast_tab[index].line;
   fxMesa->TriangleFunc	= rast_tab[index].triangle;
   fxMesa->QuadFunc	= rast_tab[index].quad;

   fxMesa->RenderIndex = index;
   fxMesa->IndirectTriangles = 0;

   if ( flags & (ANY_FALLBACK | stencilBit) ) {
      fxMesa->RenderIndex |= TDFX_FALLBACK_BIT;

      if ( flags & (POINT_FALLBACK | stencilBit) ) {
	 fxMesa->PointsFunc = 0;
	 fxMesa->IndirectTriangles |= DD_POINT_SW_RASTERIZE;
      }

      if ( flags & (LINE_FALLBACK | stencilBit) ) {
	 fxMesa->LineFunc = 0;
	 fxMesa->IndirectTriangles |= DD_LINE_SW_RASTERIZE;
      }

      if ( flags & (TRI_FALLBACK | stencilBit) ) {
	 fxMesa->TriangleFunc = 0;
	 fxMesa->QuadFunc = 0;
	 fxMesa->IndirectTriangles |= (DD_TRI_SW_RASTERIZE |
				       DD_QUAD_SW_RASTERIZE);
      }
   }

   if ( 0 ) {
      gl_print_tri_caps( "tricaps", ctx->TriangleCaps );
      tdfxPrintRenderState( "tdfx render state", fxMesa->RenderIndex );
   }
}
