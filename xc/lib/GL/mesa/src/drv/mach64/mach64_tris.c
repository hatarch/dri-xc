/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 Gareth Hughes
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * GARETH HUGHES BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */
/* $XFree86$ */

/*
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *
 */

#include "mach64_context.h"
#include "mach64_ioctl.h"
#include "mach64_state.h"
#include "mach64_tris.h"
#include "mach64_vb.h"

#include "pipeline.h"
#include "vbindirect.h"

static struct {
   points_func		points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[MACH64_MAX_TRIFUNC];

#define MACH64_COLOR( to, from )					\
do {									\
   (to)[0] = (from)[2];							\
   (to)[1] = (from)[1];							\
   (to)[2] = (from)[0];							\
   (to)[3] = (from)[3];							\
} while (0)


static void mach64_null_line( GLcontext *ctx, GLuint v1, GLuint v2, GLuint pv )
{
}

static void mach64_null_points( GLcontext *ctx, GLuint first, GLuint last )
{
}

static void mach64_null_triangle( GLcontext *ctx, GLuint v0, GLuint v1,
				  GLuint v2, GLuint pv )
{
}

static void mach64_null_quad( GLcontext *ctx, GLuint v0, GLuint v1,
			      GLuint v2, GLuint v3, GLuint pv )
{
}


static void mach64PrintRenderState( const char *msg, GLuint state )
{
   fprintf( stderr, "%s: (0x%x) %s%s%s%s%s\n",
	    msg, state,
	    (state & MACH64_FLAT_BIT)       ? "flat, "       : "",
	    (state & MACH64_OFFSET_BIT)     ? "offset, "     : "",
	    (state & MACH64_TWOSIDE_BIT)    ? "twoside, "    : "",
	    (state & MACH64_NODRAW_BIT)     ? "no-draw, "    : "",
	    (state & MACH64_FALLBACK_BIT)   ? "fallback"     : "" );
}

#define IND (0)
#define TAG(x) x
#include "mach64_tritmp.h"

#define IND (MACH64_FLAT_BIT)
#define TAG(x) x##_flat
#include "mach64_tritmp.h"

#define IND (MACH64_OFFSET_BIT)
#define TAG(x) x##_offset
#include "mach64_tritmp.h"

#define IND (MACH64_OFFSET_BIT | MACH64_FLAT_BIT)
#define TAG(x) x##_offset_flat
#include "mach64_tritmp.h"

#define IND (MACH64_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "mach64_tritmp.h"

#define IND (MACH64_TWOSIDE_BIT | MACH64_FLAT_BIT)
#define TAG(x) x##_twoside_flat
#include "mach64_tritmp.h"

#define IND (MACH64_TWOSIDE_BIT | MACH64_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "mach64_tritmp.h"

#define IND (MACH64_TWOSIDE_BIT | MACH64_OFFSET_BIT | MACH64_FLAT_BIT)
#define TAG(x) x##_twoside_offset_flat
#include "mach64_tritmp.h"


void mach64DDTriangleFuncsInit( void )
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

   for ( i = 0 ; i < MACH64_MAX_TRIFUNC ; i++ ) {
      if ( i & MACH64_NODRAW_BIT ) {
	 rast_tab[i].points	= mach64_null_points;
	 rast_tab[i].line	= mach64_null_line;
	 rast_tab[i].triangle	= mach64_null_triangle;
	 rast_tab[i].quad	= mach64_null_quad;
      }
   }
}


#define ALL_FALLBACK	(DD_MULTIDRAW | DD_SELECT | DD_FEEDBACK | DD_STENCIL)
#define POINT_FALLBACK	(ALL_FALLBACK | DD_POINT_SMOOTH | DD_POINT_ATTEN)
#define LINE_FALLBACK	(ALL_FALLBACK | DD_LINE_SMOOTH | DD_LINE_STIPPLE)
#define TRI_FALLBACK	(ALL_FALLBACK | DD_TRI_SMOOTH | DD_TRI_STIPPLE | DD_TRI_UNFILLED)
#define ANY_FALLBACK	(POINT_FALLBACK | LINE_FALLBACK | TRI_FALLBACK)
#define ANY_RASTER_FLAGS (/*DD_FLATSHADE |*/ DD_TRI_LIGHT_TWOSIDE | DD_TRI_OFFSET | DD_Z_NEVER)

/* Setup the Point, Line, Triangle and Quad functions based on the
 * current rendering state.  Wherever possible, use the hardware to
 * render the primitive.  Otherwise, fallback to software rendering.
 */
void mach64DDChooseRenderState( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   GLuint flags = ctx->TriangleCaps;
   CARD32 index = 0;

   if ( mmesa->Fallback ) {
      mmesa->RenderIndex = MACH64_FALLBACK_BIT;
      return;
   }

   if ( flags & ANY_RASTER_FLAGS ) {
      if ( flags & DD_FLATSHADE )		index |= MACH64_FLAT_BIT;
      if ( flags & DD_TRI_LIGHT_TWOSIDE )	index |= MACH64_TWOSIDE_BIT;
      if ( flags & DD_TRI_OFFSET )		index |= MACH64_OFFSET_BIT;
      if ( flags & DD_Z_NEVER )			index |= MACH64_NODRAW_BIT;
   }

   mmesa->PointsFunc	= rast_tab[index].points;
   mmesa->LineFunc	= rast_tab[index].line;
   mmesa->TriangleFunc	= rast_tab[index].triangle;
   mmesa->QuadFunc	= rast_tab[index].quad;

   mmesa->RenderIndex = index;
   mmesa->IndirectTriangles = 0;

   if ( flags & ANY_FALLBACK ) {
      mmesa->RenderIndex |= MACH64_FALLBACK_BIT;

      if ( flags & POINT_FALLBACK ) {
	 mmesa->PointsFunc = 0;
	 mmesa->IndirectTriangles |= DD_POINT_SW_RASTERIZE;
      }

      if ( flags & LINE_FALLBACK ) {
	 mmesa->LineFunc = 0;
	 mmesa->IndirectTriangles |= DD_LINE_SW_RASTERIZE;
      }

      if ( flags & TRI_FALLBACK ) {
	 mmesa->TriangleFunc = 0;
	 mmesa->QuadFunc = 0;
	 mmesa->IndirectTriangles |= (DD_TRI_SW_RASTERIZE |
				      DD_QUAD_SW_RASTERIZE);
      }
   }

   if ( 0 ) {
      gl_print_tri_caps( "tricaps", ctx->TriangleCaps );
      mach64PrintRenderState( "mach64 render state", mmesa->RenderIndex );
   }
}
