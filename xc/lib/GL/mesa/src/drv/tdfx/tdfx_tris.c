/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 VA Linux Systems Inc., Fremont, California.
 *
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
 * VA LINUX SYSTEMS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY,
 * WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF
 * OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 * SOFTWARE.
 */
/* $XFree86: xc/lib/GL/mesa/src/drv/tdfx/tdfxtris.c,v 1.5 2000/09/24 13:51:04 alanh Exp $ */

#include <stdio.h>
#include <math.h>

#include "glheader.h"
#include "mtypes.h"
#include "macros.h"

#include "swrast/swrast.h"
#include "swrast_setup/swrast_setup.h"
#include "tnl/t_context.h"
#include "tnl/t_pipeline.h"

#include "tdfxtris.h"
#include "tdfxstate.h"
#include "tdfxvb.h"

/* Used in tdfxtritmp.h
 */
#define TDFX_COLOR(to, from) {			\
   GLubyte *tmp = (GLubyte *)&(to);		\
   tmp[0] = from[2];				\
   tmp[1] = from[1];				\
   tmp[2] = from[0];				\
   tmp[3] = from[3];				\
}

#define TDFX_COPY_COLOR(to, from) *(GLuint *)&to = *(GLuint *)&from



/***********************************************************************
 *          Macros for t_dd_tritmp.h to draw basic primitives          *
 ***********************************************************************/

#define TRI( a, b, c )				\
do {						\
   if (DO_FALLBACK)				\
      fxMesa->draw_tri( fxMesa, a, b, c );	\
   else						\
      grDrawTriangle( a, b, c );		\
} while (0)

#define QUAD( a, b, c, d )			\
do {						\
   if (DO_FALLBACK) 				\
      fxMesa->draw_quad( ctx, a, b, c );	\
   else {					\
      grDrawTriangle( a, c, d );		\
      grDrawTriangle( c, b, d );		\
   }						\
} while (0)

#define LINE( v0, v1 )				\
do {						\
   if (DO_FALLBACK)				\
      fxMesa->draw_line( ctx, v0, v1 );		\
   else {					\
      v0->v.x += LINE_X_OFFSET - TRI_X_OFFSET;	\
      v0->v.y += LINE_Y_OFFSET - TRI_Y_OFFSET;	\
      v1->v.x += LINE_X_OFFSET - TRI_X_OFFSET;	\
      v1->v.y += LINE_Y_OFFSET - TRI_Y_OFFSET;	\
      grDrawLine( v0, v1 );			\
      v0->v.x -= LINE_X_OFFSET - TRI_X_OFFSET;	\
      v0->v.y -= LINE_Y_OFFSET - TRI_Y_OFFSET;	\
      v1->v.x -= LINE_X_OFFSET - TRI_X_OFFSET;	\
      v1->v.y -= LINE_Y_OFFSET - TRI_Y_OFFSET;	\
   }						\
} while (0)

#define POINT( v0 )				\
do {						\
   if (DO_FALLBACK) 				\
      fxMesa->draw_point( ctx, v0 );		\
   else {					\
      v0->v.x += PNT_X_OFFSET - TRI_X_OFFSET;	\
      v0->v.y += PNT_Y_OFFSET - TRI_Y_OFFSET;	\
      grDrawPoint( v0 );			\
      v0->v.x -= PNT_X_OFFSET - TRI_X_OFFSET;	\
      v0->v.y -= PNT_Y_OFFSET - TRI_Y_OFFSET;	\
   } 						\
} while (0)


/***********************************************************************
 *                 Functions to draw basic primitives                  *
 ***********************************************************************/

/* Build an SWvertex from a hardware vertex. 
 *
 * This code is hit only when a mix of accelerated and unaccelerated
 * primitives are being drawn, and only for the unaccelerated
 * primitives.  
 */
static void 
tdfx_translate_vertex( GLcontext *ctx, const radeonVertex *src, SWvertex *dst)
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLfloat *s = ctx->Viewport._WindowMap.m;


   if (fxMesa->vertexFormat == TDFX_LAYOUT_TINY) {
      dst->win[0] = src->v.x;
      dst->win[1] = src->v.y;
      dst->win[2] = src->v.z;
      dst->win[3] = 1.0;
      
      dst->color[0] = src->tv.color.red;
      dst->color[1] = src->tv.color.green;
      dst->color[2] = src->tv.color.blue;
      dst->color[3] = src->tv.color.alpha;
   } 
   else {
      GLfloat w = 1.0 / src->v.rhw;

      dst->win[0] = src->v.x;
      dst->win[1] = src->v.y;
      dst->win[2] = src->v.z;
      dst->win[3] = src->v.rhw;
      
      dst->color[0] = src->v.color.red;
      dst->color[1] = src->v.color.green;
      dst->color[2] = src->v.color.blue;
      dst->color[3] = src->v.color.alpha;

      if (fxMesa->vertexFormat == TDFX_LAYOUT_PROJECT) {
	 dst->texcoord[0][0] = fxMesa->invUscale[0] * w * src->pv.tu0;
	 dst->texcoord[0][1] = fxMesa->invVscale[0] * w * src->pv.tv0;
	 dst->texcoord[0][3] = w * src->pv.tq0;

	 if (fxMesa->setupindex & TDFX_TEX1_BIT) {
	    dst->texcoord[1][0] = fxMesa->invUscale[1] * w * src->pv.tu1;
	    dst->texcoord[1][1] = fxMesa->invVscale[1] * w * src->pv.tv1;
	    dst->texcoord[1][3] = w * src->pv.tq1;
	 }
      } else {
	 dst->texcoord[0][0] = fxMesa->invUscale[0] * w * src->v.tu0;
	 dst->texcoord[0][1] = fxMesa->invVscale[0] * w * src->v.tv0;
	 dst->texcoord[0][3] = 1.0;

	 if (fxMesa->setupindex & TDFX_TEX1_BIT) {
	    dst->texcoord[1][0] = fxMesa->invUscale[1] * w * src->v.tu1;
	    dst->texcoord[1][1] = fxMesa->invVscale[1] * w * src->v.tv1;
	    dst->texcoord[1][3] = 1.0;
	 }
      }
   }

   dst->pointSize = ctx->Point._Size;
}


static void 
tdfx_fallback_tri( tdfxContextPtr fxMesa, 
		   tdfxVertex *v0, 
		   tdfxVertex *v1, 
		   tdfxVertex *v2 )
{
   GLcontext *ctx = fxMesa->glCtx;
   SWvertex v[3];
   tdfx_translate_vertex( ctx, v0, &v[0] );
   tdfx_translate_vertex( ctx, v1, &v[1] );
   tdfx_translate_vertex( ctx, v2, &v[2] );
   _swrast_Triangle( ctx, &v[0], &v[1], &v[2] );
}


static void 
tdfx_fallback_line( tdfxContextPtr fxMesa,
		    tdfxVertex *v0,
		    tdfxVertex *v1 )
{
   GLcontext *ctx = fxMesa->glCtx;
   SWvertex v[2];
   tdfx_translate_vertex( ctx, v0, &v[0] );
   tdfx_translate_vertex( ctx, v1, &v[1] );
   _swrast_Line( ctx, &v[0], &v[1] );
}


static void 
tdfx_fallback_point( tdfxContextPtr fxMesa, 
		     tdfxVertex *v0 )
{
   GLcontext *ctx = fxMesa->glCtx;
   SWvertex v[1];
   tdfx_translate_vertex( ctx, v0, &v[0] );
   _swrast_Point( ctx, &v[0] );
}

/***********************************************************************
 *                 Functions to draw basic primitives                  *
 ***********************************************************************/

#define DO_FALLBACK 0

/* Need to do clip loop at each triangle when mixing swrast and hw
 * rendering.  These functions are only used when mixed-mode rendering
 * is occurring.
 */
static void tdfx_draw_quad( tdfxContextPtr fxMesa,
			    tdfxVertexPtr v0,
			    tdfxVertexPtr v1,
			    tdfxVertexPtr v2,
			    tdfxVertexPtr v3 )
{
   BEGIN_CLIP_LOOP_LOCKED {
      QUAD( v0, v1, v2, v3 );
   } END_CLIP_LOOP_LOCKED;
}

static void tdfx_draw_triangle( tdfxContextPtr fxMesa,
				tdfxVertexPtr v0,
				tdfxVertexPtr v1,
				tdfxVertexPtr v2 )
{
   BEGIN_CLIP_LOOP_LOCKED {
      TRI( v0, v1, v2 );
   } END_CLIP_LOOP_LOCKED;
}

static void tdfx_draw_line( tdfxContextPtr fxMesa,
			    tdfxVertexPtr v0,
			    tdfxVertexPtr v1 )
{
   BEGIN_CLIP_LOOP_LOCKED {
      LINE( v0, v1 );
   } END_CLIP_LOOP_LOCKED;
}

static void tdfx_draw_point( tdfxContextPtr fxMesa,
			     tdfxVertexPtr v0 )
{
   BEGIN_CLIP_LOOP_LOCKED {
      POINT( v0 );
   } END_CLIP_LOOP_LOCKED;
}

#undef DO_FALLBACK


/***********************************************************************
 *            Functions to draw basic unfilled primitives              *
 ***********************************************************************/

#define TAG(x) x
#define LOCAL_VARS(n)
#define SAVE_COLORS( n )
#define RESTORE_COLORS( n )
#define COPY_COLORS( dst, src )
#include "tnl/t_dd_unfilled.h"


static struct {
   points_func	        points;
   line_func		line;
   triangle_func	triangle;
   quad_func		quad;
} rast_tab[TDFX_MAX_TRIFUNC];


/***********************************************************************
 *                 Functions to draw GL primitives                     *
 ***********************************************************************/

#define DO_FALLBACK (IND & TDFX_FALLBACK_BIT)
#define DO_OFFSET   (IND & TDFX_OFFSET_BIT)
#define DO_UNFILLED (IND & TDFX_UNFILLED_BIT)
#define DO_TWOSIDE  (IND & TDFX_TWOSIDE_BIT)
#define DO_FLAT     (IND & TDFX_FLAT_BIT)


#define IND (0)
#define TAG(x) x
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT)
#define TAG(x) x##_offset
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT)
#define TAG(x) x##_twoside
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT)
#define TAG(x) x##_twoside_offset
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_UNFILLED_BIT)
#define TAG(x) x##_unfilled
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT)
#define TAG(x) x##_offset_unfilled
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_UNFILLED_BIT)
#define TAG(x) x##_twoside_unfilled
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT)
#define TAG(x) x##_twoside_offset_unfilled
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_FALLBACK_BIT)
#define TAG(x) x##_fallback
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT|TDFX_FALLBACK_BIT)
#define TAG(x) x##_offset_fallback
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_FALLBACK_BIT)
#define TAG(x) x##_twoside_fallback
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT|TDFX_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_fallback
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_UNFILLED_BIT|TDFX_FALLBACK_BIT)
#define TAG(x) x##_unfilled_fallback
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT|TDFX_FALLBACK_BIT)
#define TAG(x) x##_offset_unfilled_fallback
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_UNFILLED_BIT|TDFX_FALLBACK_BIT)
#define TAG(x) x##_twoside_unfilled_fallback
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT| \
	     TDFX_FALLBACK_BIT)
#define TAG(x) x##_twoside_offset_unfilled_fallback
#include "tnl/t_dd_tritmp.h"


/* Tdfx doesn't support provoking-vertex flat-shading?
 */
#define IND (TDFX_FLAT_BIT)
#define TAG(x) x##_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_offset_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_offset_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_UNFILLED_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_unfilled_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_offset_unfilled_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_UNFILLED_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_unfilled_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_offset_unfilled_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_fallback_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT|TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_offset_fallback_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_fallback_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT|TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_offset_fallback_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_UNFILLED_BIT|TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_unfilled_fallback_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT|TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_offset_unfilled_fallback_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_UNFILLED_BIT|TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_unfilled_fallback_flat
#include "tnl/t_dd_tritmp.h"

#define IND (TDFX_TWOSIDE_BIT|TDFX_OFFSET_BIT|TDFX_UNFILLED_BIT| \
	     TDFX_FALLBACK_BIT|TDFX_FLAT_BIT)
#define TAG(x) x##_twoside_offset_unfilled_fallback_flat
#include "tnl/t_dd_tritmp.h"


void tdfxTrifuncInit()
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

   init_flat();
   init_offset_flat();
   init_twoside_flat();
   init_twoside_offset_flat();
   init_unfilled_flat();
   init_offset_unfilled_flat();
   init_twoside_unfilled_flat();
   init_twoside_offset_unfilled_flat();
   init_fallback_flat();
   init_offset_fallback_flat();
   init_twoside_fallback_flat();
   init_twoside_offset_fallback_flat();
   init_unfilled_fallback_flat();
   init_offset_unfilled_fallback_flat();
   init_twoside_unfilled_fallback_flat();
   init_twoside_offset_unfilled_fallback_flat();
}


/**********************************************************************/
/*                 Render whole begin/end objects                     */
/**********************************************************************/


/* Accelerate vertex buffer rendering when renderindex == 0 and
 * there is no clipping.
 */

static void tdfx_render_vb_points( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;
   GLint i;
   (void) flags;

   /* Adjust point coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x += PNT_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y += PNT_Y_OFFSET - TRI_Y_OFFSET;
   }

   do {
      grDrawVertexArrayContiguous( GR_POINTS, count-start, fxVB, 1<<shift);
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   /* restore point coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x -= PNT_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y -= PNT_Y_OFFSET - TRI_Y_OFFSET;
   }
}

static void tdfx_render_vb_line_strip( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;
   GLint i;

   (void) flags;
   /* adjust line coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x += LINE_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y += LINE_Y_OFFSET - TRI_Y_OFFSET;
   }

   do {
      grDrawVertexArrayContiguous( GR_LINE_STRIP, count-start, fxVB, 1<<shift);
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   /* restore line coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x -= LINE_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y -= LINE_Y_OFFSET - TRI_Y_OFFSET;
   }
}

static void tdfx_render_vb_line_loop( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;
   GLint i;
   GLint j = start;
   (void) flags;

   if (!(flags & PRIM_BEGIN)) {
      fxVB += (1 << shift);
      j++;
   }

   /* adjust line coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x += LINE_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y += LINE_Y_OFFSET - TRI_Y_OFFSET;
   }

   do {
      grDrawVertexArrayContiguous( GR_LINE_STRIP, count-j, fxVB, 1<<shift);

      if (flags & PRIM_END) 
	 grDrawLine( fxMesa->verts + ((count - 1)<<shift), 
		     fxMesa->verts + (start<<shift) );

   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));


   /* restore line coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x -= LINE_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y -= LINE_Y_OFFSET - TRI_Y_OFFSET;
   }
}

static void tdfx_render_vb_lines( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;
   GLint i;
   (void) flags;

   /* adjust line coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x += LINE_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y += LINE_Y_OFFSET - TRI_Y_OFFSET;
   }

   do {
      grDrawVertexArrayContiguous( GR_LINES, count-start, fxVB, 1<<shift);
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   /* restore line coords */
   for (i = start; i < count; i++) {
      fxVB[i].v.x -= LINE_X_OFFSET - TRI_X_OFFSET;
      fxVB[i].v.y -= LINE_Y_OFFSET - TRI_Y_OFFSET;
   }
}

static void tdfx_render_vb_triangles( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;

   do {
      grDrawVertexArrayContiguous( GR_TRIANGLES, count-start, fxVB, 1<<shift);
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   (void) flags;
}


static void tdfx_render_vb_tri_strip( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;
   int mode;

   if (flags & PRIM_PARITY) 
      mode = GR_TRIANGLE_STRIP_CONTINUE;
   else
      mode = GR_TRIANGLE_STRIP;

   do {
      grDrawVertexArrayContiguous( mode, count-start, fxVB, 1<<shift);
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   (void) flags;
}


static void tdfx_render_vb_tri_fan( GLcontext *ctx,
				    GLuint start,
				    GLuint count,
				    GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;

   do {
      grDrawVertexArrayContiguous( GR_TRIANGLE_FAN, count-start, fxVB,
				   1<<shift );
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   (void) flags;
}

static void tdfx_render_vb_quads( GLcontext *ctx,
				       GLuint start,
				       GLuint count,
				       GLuint flags )
{
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;
   GLuint i;
   (void) flags;
   
   do {
      for (i = start ; i < count-3 ; i += 3 ) {
	 QUAD( VERT(i), VERT(i+1), VERT(i+2), VERT(i+3) );
      }
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

}

static void tdfx_render_vb_quad_strip( GLcontext *ctx,
				       GLuint start,
				       GLuint count,
				       GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;

   count -= (count-start)&1;

   do {
      grDrawVertexArrayContiguous( GR_TRIANGLE_STRIP, count-start, fxVB,
				   1<<shift);
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   (void) flags;
}

static void tdfx_render_vb_poly( GLcontext *ctx,
				 GLuint start,
				 GLuint count,
				 GLuint flags )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint shift = fxMesa->vertex_stride_shift;
   char *fxVB = fxMesa->verts + (start << shift);
   GLint pass = 0;
   
   do {
      grDrawVertexArrayContiguous( GR_POLYGON, count-start, fxVB,
				   1<<shift);
   } while (ctx->Driver.MultipassFunc &&
	    ctx->Driver.MultipassFunc( ctx, ++pass ));

   (void) flags;
}

static void tdfx_render_vb_noop( GLcontext *ctx,
				 GLuint start,
				 GLuint count,
				 GLuint flags )
{
   (void) (ctx && start && count && flags);
}

static void (*tdfx_render_tab)[GL_POLYGON+2](GLcontext *,
					     GLuint,
					     GLuint,
					     GLuint) = 
{
   tdfx_render_vb_points,
   tdfx_render_vb_lines,
   tdfx_render_vb_line_loop,
   tdfx_render_vb_line_strip,
   tdfx_render_vb_triangles,
   tdfx_render_vb_tri_strip,
   tdfx_render_vb_tri_fan,
   tdfx_render_vb_quads,
   tdfx_render_vb_quad_strip,
   tdfx_render_vb_poly,
   tdfx_render_vb_noop,
};


/**********************************************************************/
/*            Render whole (indexed) begin/end objects                */
/**********************************************************************/


#define VERT(x) (tdfxVertex *)(vertptr + ((x)<<vertshift))

#define RENDER_POINTS( start, count )		\
   for ( ; start < count ; start++)		\
      tdfx_draw_point( fxMesa, VERT(ELT(start)) );

#define RENDER_LINE( v0, v1 ) \
   tdfx_draw_line( fxMesa, VERT(v0), VERT(v1) )

#define RENDER_TRI( v0, v1, v2 )  \
   tdfx_draw_triangle( fxMesa, VERT(v0), VERT(v1), VERT(v2) )

#define RENDER_QUAD( v0, v1, v2, v3 ) \
   tdfx_draw_quad( fxMesa, VERT(v0), VERT(v1), VERT(v2), VERT(v3) )

#define INIT(x) tdfxRenderPrimitive( ctx, x )

#define LOCAL_VARS						\
    tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);			\
    GLubyte *vertptr = (GLubyte *)fxMesa->verts;		\
    const GLuint vertshift = fxMesa->vertex_stride_shift;	\
    const GLuint * const elt = TNL_CONTEXT(ctx)->vb.Elts;	\
    (void) elt;

#define RESET_STIPPLE 
#define RESET_OCCLUSION 
#define PRESERVE_VB_DEFS

/* Elts, no clipping.
 */
#undef ELT
#undef TAG
#define TAG(x) tdfx_##x##_elts
#define ELT(x) elt[x]
#include "tnl/t_vb_rendertmp.h"



/**********************************************************************/
/*                   Render clipped primitives                        */
/**********************************************************************/



static void tdfxRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				   GLuint n )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLuint prim = fxMesa->render_primitive;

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

   /* Restore the render primitive
    */
   if (prim != GL_POLYGON)
      ctx->Driver.RenderPrimitive( ctx, prim );
}

static void tdfxRenderClippedLine( GLcontext *ctx, GLuint ii, GLuint jj )
{
   if (ctx->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderProjectInterpVerts( ctx );
   ctx->Driver.LineFunc( ctx, ii, jj );
}

static void tdfxFastRenderClippedPoly( GLcontext *ctx, const GLuint *elts, 
				       GLuint n )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   GLuint vertsize = fxMesa->vertsize;
   GLuint *vb = tdfxAllocDmaLow( fxMesa, (n-2) * 3 * 4 * vertsize );
   GLubyte *vertptr = (GLubyte *)fxMesa->verts;			
   const GLuint vertshift = fxMesa->vertex_stride_shift;       	
   const GLuint *start = (const GLuint *)VERT(elts[0]);
   int i,j;

   for (i = 2 ; i < n ; i++) {
      grDrawTriangle( start, VERT(elts[i-1]), VERT(elts[i]) );
   }
}

/**********************************************************************/
/*                    Choose render functions                         */
/**********************************************************************/


#define POINT_FALLBACK (DD_POINT_SMOOTH)
#define LINE_FALLBACK (DD_LINE_STIPPLE)
#define TRI_FALLBACK (DD_TRI_SMOOTH)
#define ANY_FALLBACK_FLAGS (POINT_FALLBACK|LINE_FALLBACK|TRI_FALLBACK)
#define ANY_RASTER_FLAGS (DD_FLATSHADE|DD_TRI_LIGHT_TWOSIDE|DD_TRI_OFFSET| \
			  DD_TRI_UNFILLED)



void tdfxChooseRenderState(GLcontext *ctx)
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint flags = ctx->_TriangleCaps;
   GLuint index = 0;

   if (flags & (ANY_FALLBACK_FLAGS|ANY_RASTER_FLAGS)) {
      if (flags & ANY_RASTER_FLAGS) {
	 if (flags & DD_TRI_LIGHT_TWOSIDE)    index |= TDFX_TWOSIDE_BIT;
	 if (flags & DD_TRI_OFFSET)	      index |= TDFX_OFFSET_BIT;
	 if (flags & DD_TRI_UNFILLED)	      index |= TDFX_UNFILLED_BIT;
	 if (flags & DD_FLATSHADE)	      index |= TDFX_FLAT_BIT;
      }

      fxMesa->draw_point = tdfx_draw_point;
      fxMesa->draw_line = tdfx_draw_line;
      fxMesa->draw_tri = tdfx_draw_triangle;

      /* Hook in fallbacks for specific primitives.
       */
      if (flags & (POINT_FALLBACK|
		   LINE_FALLBACK|
		   TRI_FALLBACK|
		   DD_TRI_STIPPLE))
      {
	 if (flags & POINT_FALLBACK) 
	    fxMesa->draw_point = tdfx_fallback_point;
	 
	 if (flags & LINE_FALLBACK) 
	    fxMesa->draw_line = tdfx_fallback_line;
	 
	 if (flags & TRI_FALLBACK) 
	    fxMesa->draw_tri = tdfx_fallback_tri;
	 
	 if ((flags & DD_TRI_STIPPLE) && !fxMesa->haveHwStipple)
	    fxMesa->draw_tri = tdfx_fallback_tri;
      
	 index |= TDFX_FALLBACK_BIT;
      }
   }

   if (fxMesa->renderindex != index) {
      fxMesa->renderindex = index;

      ctx->Driver.PointsFunc = rast_tab[index].points;
      ctx->Driver.LineFunc = rast_tab[index].line;
      ctx->Driver.TriangleFunc = rast_tab[index].triangle;
      ctx->Driver.QuadFunc = rast_tab[index].quad;
         
      if (index == 0) {
	 ctx->Driver.RenderTabVerts = tdfx_render_tab_verts;
	 ctx->Driver.RenderTabElts = tdfx_render_tab_elts;
	 ctx->Driver.RenderClippedLine = line; /* from tritmp.h */
	 ctx->Driver.RenderClippedPolygon = tdfxFastRenderClippedPoly;
      } else {
	 ctx->Driver.RenderTabVerts = _tnl_render_tab_verts;
	 ctx->Driver.RenderTabElts = _tnl_render_tab_elts;
	 ctx->Driver.RenderClippedLine = tdfxRenderClippedLine;
	 ctx->Driver.RenderClippedPolygon = tdfxRenderClippedPoly;
      }
   }
}

static GLenum reduced_prim[GL_POLYGON+1] = {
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


/* Determine the rasterized primitive when not drawing unfilled 
 * polygons.
 *
 * Used only for the default render stage which always decomposes
 * primitives to trianges/lines/points.  For the accelerated stage,
 * which renders strips as strips, the equivalent calculations are
 * performed in tdfxrender.c.
 */
void tdfxRenderPrimitive( GLcontext *ctx, GLenum prim )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint rprim = reduced_prim[prim];

   fxMesa->render_primitive = prim;

   if (rprim == GL_TRIANGLES && (ctx->_TriangleCaps & DD_TRI_UNFILLED))
      return;
       
   if (fxMesa->reduced_primitive != rprim ||
       hw_prim[prim] != fxMesa->hw_primitive) {
      tdfxRasterPrimitive( ctx, rprim, hw_prim[prim] );
   }
}

void tdfxRenderStart( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint new_state = fxMesa->new_state;

   if (new_state) {
      if (fxMesa->new_state & _NEW_TEXTURE) {
	 tdfxUpdateTextureState( ctx );
	 if (fxMesa->Fallback) {
	    _swsetup_RenderStart( ctx );
	    return;
	 }
      }
    
      if (fxMesa->new_state & _TDFX_NEW_RASTERSETUP)
	 ctx->Driver.BuildProjectedVertices = tdfxValidateBuildProjVerts;
      
      if (fxMesa->new_state & _TDFX_NEW_RENDERSTATE)
	 tdfxChooseRenderState( ctx );
      
      fxMesa->new_state = 0;
   }

   ASSERT(!fxMesa->Fallback);

   /* If using old interp, may need to import data, etc.
    */
   if (ctx->Driver.RenderInterp == _swsetup_RenderInterp)
      _swsetup_RenderStart( ctx );

   LOCK_HARDWARE(fxMesa);

   if (fxMesa->numClipRects && !(fxMesa->renderindex & TDFX_FALLBACK_BIT)) {
      grClipWindow(fxMesa->pClipRects[0].x1,
		   fxMesa->screen_height - fxMesa->pClipRects[0].y2,
		   fxMesa->pClipRects[0].x2,
		   fxMesa->screen_height - fxMesa->pClipRects[0].y1);
      ctx->Driver.MultipassFunc = multipass_cliprect;
   }
   else
      ctx->Driver.MultipassFunc = 0;
}

/* Note: Normal rendering should be faster this way, despite the
 * requirement to clip triangles multiple times.  Don't use this when
 * the FALLBACK bit is present, as swrast doesn't respect the hardware
 * cliprect.
 *
 * TODO: Benchmark this.
 * TODO: Use single back-buffer cliprect where possible.  
 */
static GLboolean multipass_cliprect( GLcontext *ctx, GLuint pass )
{
   if (p >= fxMesa->numClipRects)
      return GL_FALSE;
   else {   
      grClipWindow(fxMesa->pClipRects[pass].x1,
		   fxMesa->screen_height - fxMesa->pClipRects[pass].y2,
		   fxMesa->pClipRects[pass].x2,
		   fxMesa->screen_height - fxMesa->pClipRects[pass].y1);
      
      return GL_TRUE;
   }
}

void tdfxRenderFinish( GLcontext *ctx )
{
   _swrast_flush( ctx );

   UNLOCK_HARDWARE(fxMesa);
}

