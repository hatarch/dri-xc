/*
 * Copyright 2001 by Alan Hourihane.
 *
 * Permission to use, copy, modify, distribute, and sell this software and its
 * documentation for any purpose is hereby granted without fee, provided that
 * the above copyright notice appear in all copies and that both that
 * copyright notice and this permission notice appear in supporting
 * documentation, and that the name of Alan Hourihane not be used in
 * advertising or publicity pertaining to distribution of the software without
 * specific, written prior permission.  Alan Hourihane makes no representations
 * about the suitability of this software for any purpose.  It is provided
 * "as is" without express or implied warranty.
 *
 * ALAN HOURIHANE DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE,
 * INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS, IN NO
 * EVENT SHALL ALAN HOURIHANE BE LIABLE FOR ANY SPECIAL, INDIRECT OR
 * CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF USE,
 * DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER
 * TORTIOUS ACTION, ARISING OUT OF OR IN CONNECTION WITH THE USE OR
 * PERFORMANCE OF THIS SOFTWARE.
 *
 * Authors:  Alan Hourihane, <alanh@fairlite.demon.co.uk>
 *
 * 3DLabs Gamma driver.
 */

#include <stdio.h>
#include <stdlib.h>

#include "gamma_context.h"
#include "gamma_vb.h"
#include "gamma_tris.h"
#include "extensions.h"
#include "vb.h"
#include "dd.h"

#define GAMMA_TRI_FLAT_BIT	0x01
#define GAMMA_TRI_ALPHA_BIT	0x02
#define GAMMA_TRI_TEX_BIT	0x04
#define GAMMA_TRI_FALLBACK_BIT	0x20

static line_func gamma_line_tab[0x40];
static triangle_func gamma_tri_tab[0x40];
static quad_func gamma_quad_tab[0x40];

#define IND (0)
#define TAG(x) x
#include "gamma_tritmp.h"

#define IND (GAMMA_TRI_FLAT_BIT)
#define TAG(x) x##_flat
#include "gamma_tritmp.h"

#define IND (GAMMA_TRI_ALPHA_BIT)
#define TAG(x) x##_alpha
#include "gamma_tritmp.h"

#define IND (GAMMA_TRI_ALPHA_BIT|GAMMA_TRI_FLAT_BIT)
#define TAG(x) x##_alpha_flat
#include "gamma_tritmp.h"

#define IND (GAMMA_TRI_TEX_BIT)
#define TAG(x) x##_tex
#include "gamma_tritmp.h"

#define IND (GAMMA_TRI_FLAT_BIT|GAMMA_TRI_TEX_BIT)
#define TAG(x) x##_flat_tex
#include "gamma_tritmp.h"

#define IND (GAMMA_TRI_ALPHA_BIT|GAMMA_TRI_TEX_BIT)
#define TAG(x) x##_alpha_tex
#include "gamma_tritmp.h"

#define IND (GAMMA_TRI_ALPHA_BIT|GAMMA_TRI_FLAT_BIT|GAMMA_TRI_TEX_BIT)
#define TAG(x) x##_alpha_flat_tex
#include "gamma_tritmp.h"


void gammaDDTriangleFuncsInit()
{
	init();
	init_flat();
	init_alpha();
	init_alpha_flat();
	init_tex();
	init_flat_tex();
	init_alpha_tex();
	init_alpha_flat_tex();
}

#define ALL_FALLBACK	(DD_MULTIDRAW | DD_SELECT | DD_FEEDBACK | DD_STENCIL)
#define POINT_FALLBACK	(ALL_FALLBACK | DD_POINT_SMOOTH | DD_POINT_ATTEN)
#define LINE_FALLBACK	(ALL_FALLBACK | DD_LINE_SMOOTH | DD_LINE_STIPPLE)
#define TRI_FALLBACK	(ALL_FALLBACK | DD_TRI_SMOOTH | DD_TRI_STIPPLE | DD_TRI_UNFILLED)
#define ANY_FALLBACK	(POINT_FALLBACK | LINE_FALLBACK | TRI_FALLBACK)
#define ANY_RASTER_FLAGS (DD_TRI_LIGHT_TWOSIDE | DD_TRI_OFFSET | DD_Z_NEVER)

void gammaDDChooseTriRenderState(GLcontext *ctx)
{
	gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
	GLuint flags = ctx->TriangleCaps;
	GLuint ind = 0;

	if (!flags) {
		gmesa->LineFunc = gamma_line_tab[0];
		gmesa->TriangleFunc = gamma_tri_tab[0];
		gmesa->QuadFunc = gamma_quad_tab[0];
		return;
	}

#if 0
   	if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 ) {
      		ind |= GAMMA_TRI_TEX_BIT;
		gmesa->Begin |= B_TextureEnable;
	} else
		gmesa->Begin &= ~B_TextureEnable;
#endif

	if (flags & DD_TRI_STIPPLE)
		gmesa->Begin |= B_AreaStippleEnable;
	else
		gmesa->Begin &= ~B_AreaStippleEnable;

	if (ctx->Fog.Enabled) 
		gmesa->Begin |= B_FogEnable;
	else
		gmesa->Begin &= ~B_FogEnable;

	if (flags & DD_FLATSHADE)
		ind |= GAMMA_TRI_FLAT_BIT;

	/* If blending or the alpha test is enabled we need to
	 * provide alpha components to the chip, else we can
	 * do without it and thus feed vertex data to the chip
	 * more efficiently.
	 */
	if (ctx->Color.BlendEnabled || ctx->Color.AlphaEnabled)
		ind |= GAMMA_TRI_ALPHA_BIT;

	gmesa->LineFunc = gamma_line_tab[ind];
	gmesa->TriangleFunc = gamma_tri_tab[ind];
	gmesa->QuadFunc = gamma_quad_tab[ind];

	gmesa->PointsFunc = 0;
	gmesa->IndirectTriangles |= DD_POINT_SW_RASTERIZE;
}
