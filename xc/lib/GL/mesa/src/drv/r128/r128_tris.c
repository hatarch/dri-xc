/* $XFree86$ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas. 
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
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#include "r128_init.h"
#include "r128_mesa.h"
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_reg.h"
#include "r128_cce.h"
#include "r128_vb.h"
#include "r128_tris.h"
#include "r128_state.h"

static triangle_func tri_tab[0x40];    /* only 0x20 actually used */
static quad_func     quad_tab[0x40];   /* only 0x20 actually used */
static line_func     line_tab[0x40];   /* less than 0x20 used */
static points_func   points_tab[0x40]; /* less than 0x20 used */

static void r128DrawTriangle(r128ContextPtr r128ctx,
			     r128_vertex *v0,
			     r128_vertex *v1,
			     r128_vertex *v2)
{
}

static void r128DrawLine(r128ContextPtr r128ctx,
			 r128_vertex *tmp0, r128_vertex *tmp1,
			 float width)
{
}

static void r128DrawPoint(r128ContextPtr r128ctx,
			  r128_vertex *tmp, float sz)
{
}

#define IND (0)
#define TAG(x) x
#include "r128_tritmp.h"

#define IND (R128_FLAT_BIT)
#define TAG(x) x##_flat
#include "r128_tritmp.h"

void r128TriangleFuncsInit(void)
{
    init();
    init_flat();
}

void r128ChooseRenderState(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    GLuint         flags   = ctx->TriangleCaps;

    r128ctx->IndirectTriangles = 0;

    if (flags) {
	CARD32 index    = 0;
	CARD32 shared   = 0;
	CARD32 fallback = R128_FALLBACK_BIT;

#if 0
	shared = fallback; /* Make everything a fallback */
#endif

#if 0
	fallback = 0; /* Turn off all fallbacks */
#endif

	if (flags & DD_FLATSHADE)               shared |= R128_FLAT_BIT;
	if (flags & DD_MULTIDRAW)               shared |= fallback;
	if (flags & DD_SELECT)                  shared |= R128_FALLBACK_BIT;
	if (flags & DD_FEEDBACK)                shared |= R128_FALLBACK_BIT;

	index = shared;
#if 1
	if (flags & DD_POINT_SMOOTH)            index  |= fallback;
#else
	if (flags & DD_POINT_SMOOTH)            index  |= R128_ANTIALIAS_BIT;
#endif
	if (flags & DD_POINT_ATTEN)             index  |= fallback;

	r128ctx->RenderIndex = index;
	r128ctx->PointsFunc  = points_tab[index];
	if (index & R128_FALLBACK_BIT)
	    r128ctx->IndirectTriangles |= DD_POINT_SW_RASTERIZE;

	index = shared;
#if 1
	if (flags & DD_LINE_SMOOTH)             index  |= fallback;
#else
	if (flags & DD_LINE_SMOOTH)             index  |= R128_ANTIALIAS_BIT;
#endif
	if (flags & DD_LINE_STIPPLE)            index  |= fallback;

	r128ctx->RenderIndex |= index;
	r128ctx->LineFunc     = line_tab[index];
	if (index & R128_FALLBACK_BIT)
	    r128ctx->IndirectTriangles |= DD_LINE_SW_RASTERIZE;

	index = shared;
#if 1
	if (flags & DD_TRI_SMOOTH)              index  |= fallback;
#else
	if (flags & DD_TRI_SMOOTH)              index  |= R128_ANTIALIAS_BIT;
#endif
	if (flags & DD_TRI_OFFSET)              index  |= R128_OFFSET_BIT;
	if (flags & DD_TRI_LIGHT_TWOSIDE)       index  |= R128_TWOSIDE_BIT;
	if (flags & DD_TRI_UNFILLED)            index  |= fallback;
	if (flags & DD_TRI_STIPPLE)             index  |= fallback;

	r128ctx->RenderIndex  |= index;
	r128ctx->TriangleFunc  = tri_tab[index];
	r128ctx->QuadFunc      = quad_tab[index];
	if (index & R128_FALLBACK_BIT)
	    r128ctx->IndirectTriangles |= (DD_TRI_SW_RASTERIZE |
					   DD_QUAD_SW_RASTERIZE);
    } else if (r128ctx->RenderIndex) {
	r128ctx->RenderIndex  = 0;
	r128ctx->PointsFunc   = points_tab[0];
	r128ctx->LineFunc     = line_tab[0];
	r128ctx->TriangleFunc = tri_tab[0];
	r128ctx->QuadFunc     = quad_tab[0];
    }
}
