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

/* Draw a triangle from the vertices in the vertex buffer */
void r128DrawTriangle(r128ContextPtr r128ctx,
		      r128_vertex *v0,
		      r128_vertex *v1,
		      r128_vertex *v2)
{
#if USE_VERTEX_BUFFERS
    r128_vertex *vbptr = r128CCEAllocVBSpace(r128ctx, 3);

    *vbptr++ = *v0;
    *vbptr++ = *v1;
    *vbptr++ = *v2;
#else
    unsigned char *R128MMIO = r128ctx->r128Screen->mmio;

    BEGIN_CLIP_LOOP(r128ctx);

#if USE_RHW2
    R128CCE_WAIT_LOCKED(36);
    R128CCE3(R128_CCE_PACKET3_3D_RNDR_GEN_PRIM, 34);
#else
    R128CCE_WAIT_LOCKED(33);
    R128CCE3(R128_CCE_PACKET3_3D_RNDR_GEN_PRIM, 31);
#endif
    R128CCE(R128_FULL_VERTEX_FORMAT);
    R128CCE(R128_CCE_VC_CNTL_PRIM_TYPE_TRI_LIST |
	    R128_CCE_VC_CNTL_PRIM_WALK_RING     |
	    (3 << R128_CCE_VC_CNTL_NUM_SHIFT));

    R128CCE_SEND_VERTEX(v0);
    R128CCE_SEND_VERTEX(v1);
    R128CCE_SEND_VERTEX(v2);

    R128CCE_END_LOCKED();

    END_CLIP_LOOP(r128ctx);
#endif
}

/* Draw a line from the vertices in the vertex buffer */
void r128DrawLine(r128ContextPtr r128ctx,
		  r128_vertex *tmp0, r128_vertex *tmp1,
		  float width)
{
    /* FIXME */
}

/* Draw a point from the vertices in the vertex buffer */
void r128DrawPoint(r128ContextPtr r128ctx,
		   r128_vertex *tmp, float size)
{
    /* FIXME */
}

#define R128_COLOR(to, from)                                                \
do {                                                                        \
    (to)[0] = (from)[2];                                                    \
    (to)[1] = (from)[1];                                                    \
    (to)[2] = (from)[0];                                                    \
    (to)[3] = (from)[3];                                                    \
} while (0)

#define IND (0)
#define TAG(x) x
#include "r128_tritmp.h"

#define IND (R128_FLAT_BIT)
#define TAG(x) x##_flat
#include "r128_tritmp.h"

#define IND (R128_OFFSET_BIT)
#define TAG(x) x##_offset
#include "r128_tritmp.h"

#define IND (R128_OFFSET_BIT | R128_FLAT_BIT)
#define TAG(x) x##_offset_flat
#include "r128_tritmp.h"

#define IND (R128_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "r128_tritmp.h"

#define IND (R128_TWOSIDE_BIT | R128_FLAT_BIT)
#define TAG(x) x##_twoside_flat
#include "r128_tritmp.h"

#define IND (R128_TWOSIDE_BIT | R128_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "r128_tritmp.h"

#define IND (R128_TWOSIDE_BIT | R128_OFFSET_BIT | R128_FLAT_BIT)
#define TAG(x) x##_twoside_offset_flat
#include "r128_tritmp.h"

/* Initialize the table of points, line and triangle drawing functions */
void r128TriangleFuncsInit(void)
{
    init();
    init_flat();
    init_offset();
    init_offset_flat();
    init_twoside();
    init_twoside_flat();
    init_twoside_offset();
    init_twoside_offset_flat();
}

/* Setup the Point, Line, Triangle and Quad functions based on the
   current rendering state.  Wherever possible, use the hardware to
   render the primitive.  Otherwise, fallback to software rendering. */
void r128ChooseRenderState(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);
    GLuint         flags   = ctx->TriangleCaps;

    if (r128ctx->SWonly) {
	r128ctx->IndirectTriangles = DD_SW_RASTERIZE;
	r128ctx->PointsFunc   = NULL;
	r128ctx->LineFunc     = NULL;
	r128ctx->TriangleFunc = NULL;
	r128ctx->QuadFunc     = NULL;
	return;
    } else {
	r128ctx->IndirectTriangles = 0;
    }

#if 1
    /* FIXME: Only triangles are currently supported in hardware */
    if (!r128ctx->SWfallbackDisable) {
	/* Force SW rendering of points and lines */
	/* NOTE: This will disable the fast path code */
	flags |= DD_POINT_SMOOTH | DD_LINE_SMOOTH;
    }
#endif
    if (flags) {
	CARD32 index    = 0;
	CARD32 shared   = 0;
	CARD32 fallback = R128_FALLBACK_BIT;

	if (r128ctx->SWfallbackDisable) fallback = 0; /* No fallbacks */
	if (r128ctx->SWonly) shared = fallback; /* Everything's a fallback */

	if (flags & DD_FLATSHADE)               shared |= R128_FLAT_BIT;
	if (flags & DD_MULTIDRAW)               shared |= fallback;
	if (flags & DD_SELECT)                  shared |= R128_FALLBACK_BIT;
	if (flags & DD_FEEDBACK)                shared |= R128_FALLBACK_BIT;

	/* Setup PointFunc */
	index = shared;
	if (flags & DD_POINT_SMOOTH)            index  |= fallback;
	if (flags & DD_POINT_ATTEN)             index  |= fallback;

	r128ctx->RenderIndex = index;
	r128ctx->PointsFunc  = points_tab[index];
	if (index & R128_FALLBACK_BIT)
	    r128ctx->IndirectTriangles |= DD_POINT_SW_RASTERIZE;

	/* Setup LineFunc */
	index = shared;
	if (flags & DD_LINE_SMOOTH)             index  |= fallback;
	if (flags & DD_LINE_STIPPLE)            index  |= fallback;

	r128ctx->RenderIndex |= index;
	r128ctx->LineFunc     = line_tab[index];
	if (index & R128_FALLBACK_BIT)
	    r128ctx->IndirectTriangles |= DD_LINE_SW_RASTERIZE;

	/* Setup TriangleFunc and QuadFunc */
	index = shared;
	if (flags & DD_TRI_SMOOTH)              index  |= fallback;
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
