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


/*
 * Render unclipped vertex buffers by emitting vertices directly to
 * dma buffers.  Use strip/fan hardware primitives where possible.
 * Simulate missing primitives with indexed vertices.
 */
#include "glheader.h"
#include "context.h"
#include "macros.h"
#include "mem.h"
#include "mtypes.h"
#include "mmath.h"

#include "tnl/t_context.h"

#include "radeon_context.h"
#include "radeon_tris.h"
#include "radeon_state.h"
#include "radeon_vb.h"


typedef void (*dma_render_func)(GLcontext *, GLuint, GLuint, GLuint);
				  
/**********************************************************************/
/*                  Render whole begin/end objects                    */
/**********************************************************************/



static __inline void emit_verts( GLcontext *ctx, GLuint j, GLuint nr )
{
   radeon_emit_contiguous_verts( ctx, j, j + nr );
}


/* Need 192kb contiguous regions to support 3000 16-dword vertices...
 * How about reducing the size of Array.MaxLockCount to 1024, or just
 * making a check here, or perhaps supporting discontiguous regions
 * via a lookup table?  
 *
 * Clipping these primitives works better with bigger buffers, and
 * having large buffers is no longer a penalty with the new
 * multiple-prim code and lazy discard strategy.
 *
 * I choose to make a check here, to take advantage of the fact that
 * it's possible to fit more vertices in depending on their size.  
 */
static GLboolean emit_elt_verts( GLcontext *ctx, GLuint start, GLuint count )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint nr = count - start;

   if ( nr * rmesa->vertsize * 4 > RADEON_BUFFER_SIZE )
      return GL_FALSE;

   RADEON_STATECHANGE( rmesa, 0 );
   radeon_emit_indexed_verts( ctx, start, count );
   return GL_TRUE;
}


#if defined(__i386__)
#define EMIT_TWO_ELTS(dest, x, y) *(GLuint *)(dest) = ((y)<<16)|(x);
#else
#define EMIT_TWO_ELTS(dest, x, y) 		\
do {						\
   (dest)[0] = (GLushort) (x);			\
   (dest)[1] = (GLushort) (y);			\
} while (0)
#endif

static void emit_elts( radeonContextPtr rmesa, GLuint *elts, GLuint nr )
{
   GLushort *dest;
   GLint i;

   if (rmesa->vertex_low == rmesa->vertex_last_prim) {
      dest = (GLushort *)radeonAllocDmaLow( rmesa, 20 + nr * 2, __FUNCTION__);
      dest += RADEON_INDEX_PRIM_OFFSET / sizeof(*dest);
   } else {
      dest = (GLushort *)radeonAllocDmaLow( rmesa, nr * 2, __FUNCTION__);
   }

   for ( i = 0 ; i < nr ; i += 2, dest += 2, elts += 2 ) {      
      EMIT_TWO_ELTS( dest, elts[0], elts[1] ); 
   }
}

/* Emit indexed quads as indexed tris
 */
static __inline void emit_elt_quads( radeonContextPtr rmesa,
				     GLuint *elts,
				     GLuint nr )
{
   GLushort *dest;
   GLint quads = nr/4;
   GLint i;

   if (quads <= 0) 
      return;

   RADEON_STATECHANGE(rmesa, 0);
   dest = (GLushort *)radeonAllocDmaLow( rmesa, 20 + quads*6*2, __FUNCTION__);
   dest += RADEON_INDEX_PRIM_OFFSET / sizeof(*dest);

   for ( i = 0 ; i < quads ; i++, dest += 6, elts += 4 ) {
      EMIT_TWO_ELTS( dest,   elts[0], elts[1] );
      EMIT_TWO_ELTS( dest+2, elts[3], elts[1] );
      EMIT_TWO_ELTS( dest+4, elts[2], elts[3] );
   }

   RADEON_STATECHANGE(rmesa, 0);
}

static __inline void emit_elt_quad_strips( radeonContextPtr rmesa,
					   GLuint *elts,
					   GLuint nr )
{
   GLushort *dest;
   GLint i;
   GLint quads = (nr/2)-1;

   if (quads <= 0) 
      return;

   RADEON_STATECHANGE(rmesa, 0);
   dest = (GLushort *)radeonAllocDmaLow( rmesa, 20 + quads*6*2, __FUNCTION__);
   dest += RADEON_INDEX_PRIM_OFFSET / sizeof(*dest);

   for ( i = 0 ; i < quads ; i++, dest += 6, elts += 2 ) {
      EMIT_TWO_ELTS( dest,   elts[0], elts[1] );
      EMIT_TWO_ELTS( dest+2, elts[2], elts[1] );
      EMIT_TWO_ELTS( dest+4, elts[3], elts[2] );
   }

   RADEON_STATECHANGE(rmesa, 0);
}

/* Emit regular quads as indexed tris
 */
static __inline void emit_vert_quads( radeonContextPtr rmesa,
				      GLuint start,
				      GLuint count )
{
   GLuint nr = count - start;
   GLushort *dest;
   GLint quads = nr/4;
   GLint i;

   if (quads <= 0) 
      return;

   RADEON_STATECHANGE(rmesa, 0);
   dest = (GLushort *)radeonAllocDmaLow( rmesa, 20 + quads*6*2, __FUNCTION__);
   dest += RADEON_INDEX_PRIM_OFFSET / sizeof(*dest);

   for ( i = 0 ; i < quads*4 ; i+=4, dest += 6 ) {
      EMIT_TWO_ELTS( dest,   (i+0), (i+1) );
      EMIT_TWO_ELTS( dest+2, (i+3), (i+1) );
      EMIT_TWO_ELTS( dest+4, (i+2), (i+3) );
   }

   RADEON_STATECHANGE(rmesa, 0);
}

static __inline void emit_vert_quad_strips( radeonContextPtr rmesa,
					    GLuint start,
					    GLuint count )
{
   GLuint nr = count - start;
   GLushort *dest;
   GLint quads = (nr/2)-1;
   GLint i;

   if (quads <= 0) 
      return;

   RADEON_STATECHANGE(rmesa, 0);
   dest = (GLushort *)radeonAllocDmaLow( rmesa, 20 + quads*6*2, __FUNCTION__);
   dest += RADEON_INDEX_PRIM_OFFSET / sizeof(*dest);

   for ( i = 0 ; i < quads*2 ; i+=2, dest += 6 ) {
      EMIT_TWO_ELTS( dest,   (i+0), (i+1) );
      EMIT_TWO_ELTS( dest+2, (i+2), (i+1) );
      EMIT_TWO_ELTS( dest+4, (i+3), (i+2) );
   }

   RADEON_STATECHANGE(rmesa, 0);
}


/***********************************************************************
 *                    Fallback to normal rendering.
 ***********************************************************************/

static void dma_render_fallback_verts( GLcontext *ctx,
				       GLuint start,
				       GLuint count,
				       GLuint flags )
{
   ctx->Driver.RenderPrimitive( ctx, flags & PRIM_MODE_MASK );
   ctx->Driver.BuildProjectedVertices( ctx, start, count, ~0 );
   ctx->Driver.RenderTabVerts[flags&PRIM_MODE_MASK]( ctx, start, count, flags );
   RADEON_CONTEXT(ctx)->SetupNewInputs = VERT_CLIP;
}



static void dma_render_noop( GLcontext *ctx,
			     GLuint start,
			     GLuint count,
			     GLuint flags )
{
}

/***********************************************************************
 *                    Render non-indexed primitives.
 ***********************************************************************/


static void dma_render_points_verts( GLcontext *ctx,
				     GLuint start,
				     GLuint count,
				     GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 4));
   GLuint j, nr;

   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_POINT);
   
   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count; j += nr ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
}



static void dma_render_lines_verts( GLcontext *ctx,
				    GLuint start,
				    GLuint count,
				    GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 4));
   GLuint j, nr;

   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_LINE);
   
   /* Emit whole number of lines in total and in each buffer:
    */
   count -= (count-start) & 1;
   currentsz -= currentsz & 1;
   dmasz -= dmasz & 1;

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count; j += nr ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
}


static void dma_render_line_strip_verts( GLcontext *ctx,
					 GLuint start,
					 GLuint count,
					 GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 4));
   GLuint j, nr;

   RADEON_STATECHANGE(rmesa, 0); /* always a new primitive */
   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_LINE_STRIP);

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
}


static void dma_render_line_loop_verts( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 4));
   GLuint j, nr;

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_LINE_STRIP);

   if (flags & PRIM_BEGIN) 
      j = start;
   else
      j = start + 1;

   /* Ensure last vertex won't wrap buffers:
    */
   currentsz--;
   dmasz--;

   if (currentsz < 8) 
      currentsz = dmasz;

   for ( ; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
      
   if (flags & PRIM_END) 
      emit_verts( ctx, start, 1 );
}


static void dma_render_triangles_verts( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = (RADEON_BUFFER_SIZE / (rmesa->vertsize * 12)) * 3;
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 12)) * 3;
   GLuint j, nr;

   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST);
   
   /* Emit whole number of tris in total.  dmasz is already a multiple
    * of 3.
    */
   count -= (count-start)%3;

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count; j += nr) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
}



static void dma_render_tri_strip_verts( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   GLuint j, nr;
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz;

   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_STRIP);
   RADEON_STATECHANGE(rmesa, 0);

   currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		(rmesa->vertsize * 4));

   if (currentsz < 8) {
      RADEON_FIREVERTICES( rmesa );
      currentsz = dmasz;
   }

   if (flags & PRIM_PARITY) {
      emit_verts( ctx, start, 1 );
      currentsz--;
   }

   /* From here on emit even numbers of tris when wrapping over buffers:
    */
   dmasz -= (dmasz & 1);
   currentsz -= (currentsz & 1);

   for (j = start ; j < count - 2; j += nr - 2 ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
}

static void dma_render_tri_fan_verts( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint j, nr;
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 4));

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_FAN);

   if (currentsz < 8) {
      RADEON_FIREVERTICES( rmesa );
      currentsz = dmasz;
   }

   for (j = start + 1 ; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j + 1 );
      emit_verts( ctx, start, 1 );
      emit_verts( ctx, j, nr - 1 );
      currentsz = dmasz;
   }
}


static void dma_render_poly_verts( GLcontext *ctx,
				   GLuint start,
				   GLuint count,
				   GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint j, nr;
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 4));

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_FAN);

   if (currentsz < 8) {
      RADEON_FIREVERTICES( rmesa );
      currentsz = dmasz;
   }

   for (j = start + 1 ; j < count - 1 ; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j + 1 );
      emit_verts( ctx, start, 1 );
      emit_verts( ctx, j, nr - 1 );
      currentsz = dmasz;
   }
}

static void dma_render_quad_strip_verts( GLcontext *ctx,
					 GLuint start,
					 GLuint count,
					 GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint j, nr;
   int dmasz = RADEON_BUFFER_SIZE / (rmesa->vertsize * 4);
   int currentsz = (((int)rmesa->vertex_high - (int)rmesa->vertex_low) / 
		    (rmesa->vertsize * 4));

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      if (emit_elt_verts( ctx, start, count )) {   
	 int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
	 int currentsz;
	 GLuint j, nr;

	 /* Simulate flat-shaded quadstrips using indexed vertices:
	  */
	 RADEON_STATECHANGE(rmesa, 0);
	 radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST |
				      RADEON_CP_VC_CNTL_PRIM_WALK_IND));
	 
	 currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low -20) / 2;

	 /* Emit whole number of quads in total, and in each buffer.
	  */
	 dmasz -= dmasz & 1;
	 count -= (count-start) & 1;
	 currentsz -= currentsz & 1;
   
	 if (currentsz < 12)
	    currentsz = dmasz;

	 currentsz = currentsz/6*2;
	 dmasz = dmasz/6*2;

	 for (j = start; j < count - 3; j += nr - 2 ) {
	    nr = MIN2( currentsz, count - j );
	    emit_vert_quad_strips( rmesa, j, j+nr );
	    currentsz = dmasz;
	 }

	 radeonReleaseRetainedBuffer( rmesa );
      } 
      else {
	 /* Vertices won't fit in a single buffer, fallback.
	  */
	 dma_render_fallback_verts( ctx, start, count, flags );
      }
   } 
   else {
      /* Emit smooth-shaded quadstrips as tristrips:
       */
      RADEON_STATECHANGE(rmesa, 0);
      radeonRasterPrimitive( ctx, RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_STRIP );

      /* Emit whole number of quads in total, and in each buffer.
       */
      dmasz -= dmasz & 1;
      currentsz -= currentsz & 1;
      count -= (count-start) & 1;
      
      if (currentsz < 8) {
	 RADEON_FIREVERTICES( rmesa );
	 currentsz = dmasz;
      }

      for (j = start; j < count - 3; j += nr - 2 ) {
	 nr = MIN2( currentsz, count - j );
	 emit_verts( ctx, j, nr );
	 currentsz = dmasz;
      }
   }
}


static void dma_render_quads_verts( GLcontext *ctx,
				    GLuint start,
				    GLuint count,
				    GLuint flags )
{
   /* Radeon doesn't have a quad primitive type -- try to simulate it
    * using indexed vertices and the triangle primitive:
    */
   if (emit_elt_verts( ctx, start, count )) {   
      radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
      int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
      int currentsz;
      GLuint j, nr;

      RADEON_STATECHANGE(rmesa, 0);
      radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST |
				   RADEON_CP_VC_CNTL_PRIM_WALK_IND));

      currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;

      /* Emit whole number of quads in total, and in each buffer.
       */
      dmasz -= dmasz & 3;
      count -= (count-start) & 3;
      currentsz -= currentsz & 3;

      /* Adjust for rendering as triangles:
       */
      currentsz = currentsz/6*4;
      dmasz = dmasz/6*4;

      if (currentsz < 8)
	 currentsz = dmasz;

      for (j = start; j < count; j += nr ) {
	 nr = MIN2( currentsz, count - j );
	 emit_vert_quads( rmesa, j, j+nr );
	 currentsz = dmasz;
      }
      
      radeonReleaseRetainedBuffer( rmesa );
   } 
   else {
      /* Vertices won't fit in a single buffer, fallback.
       */
      dma_render_fallback_verts( ctx, start, count, flags );
   }
}


static dma_render_func dma_render_tab_verts[GL_POLYGON+2] = 
{
   dma_render_points_verts,
   dma_render_lines_verts,
   dma_render_line_loop_verts,
   dma_render_line_strip_verts,
   dma_render_triangles_verts,
   dma_render_tri_strip_verts,
   dma_render_tri_fan_verts,
   dma_render_quads_verts,
   dma_render_quad_strip_verts,
   dma_render_poly_verts,
   dma_render_noop,
};


/****************************************************************************
 *                 Render elts using hardware indexed verts                 *
 ****************************************************************************/


static void dma_render_points_elts( GLcontext *ctx,
				     GLuint start,
				     GLuint count,
				     GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   GLuint j, nr;

   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_POINT |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));
   
   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;
   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count; j += nr ) {
      nr = MIN2( currentsz, count - j );
      emit_elts( rmesa, elts+j, nr );
      RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}



static void dma_render_lines_elts( GLcontext *ctx,
				    GLuint start,
				    GLuint count,
				    GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   GLuint j, nr;

   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_LINE |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));
   
   /* Emit whole number of lines in total and in each buffer:
    */
   count -= (count-start) & 1;
   currentsz -= currentsz & 1;
   dmasz -= dmasz & 1;

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;
   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count; j += nr ) {
      nr = MIN2( currentsz, count - j );
      emit_elts( rmesa, elts+j, nr );
      RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}


static void dma_render_line_strip_elts( GLcontext *ctx,
					 GLuint start,
					 GLuint count,
					 GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   GLuint j, nr;

   RADEON_STATECHANGE(rmesa, 0); /* always a new primitive */
   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_LINE_STRIP |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;
   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j );
      emit_elts( rmesa, elts+j, nr );
      RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}


static void dma_render_line_loop_elts( GLcontext *ctx,
				       GLuint start,
				       GLuint count,
				       GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   int dmasz = (RADEON_BUFFER_SIZE - 20) / (rmesa->vertsize * 4);
   int currentsz;
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   GLuint j, nr;

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_LINE_STRIP |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));

   if (flags & PRIM_BEGIN) 
      j = start;
   else
      j = start + 1;

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;
   if (currentsz < 8) {
      RADEON_FIREVERTICES( rmesa );
      currentsz = dmasz;
   }

   /* Ensure last vertex doesn't wrap:
    */
   currentsz--;
   dmasz--;

   for ( ; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j );
      RADEON_STATECHANGE(rmesa, 0);
      emit_elts( rmesa, elts+j, nr );
      currentsz = dmasz;
   }
      
   if (flags & PRIM_END) 
      emit_elts( rmesa, elts+start, 1 );

   RADEON_STATECHANGE(rmesa, 0);
}


/* For verts, we still eliminate the copy from main memory to dma
 * buffers.  For elts, this is probably no better (worse?) than the
 * standard path.
 */
static void dma_render_triangles_elts( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 6 * 3;
   int currentsz;
   GLuint j, nr;

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));
   
   /* Emit whole number of tris in total.  dmasz is already a multiple
    * of 3.
    */
   count -= (count-start)%3;

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 6 * 3;
   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count; j += nr) {
      nr = MIN2( currentsz, count - j );
      emit_elts( rmesa, elts+j, nr );
      RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}



static void dma_render_tri_strip_elts( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   GLuint j, nr;
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_STRIP |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;
   if (currentsz < 8) {
      RADEON_FIREVERTICES( rmesa );
      currentsz = dmasz;
   }

   if (flags & PRIM_PARITY) {
      emit_elts( rmesa, elts+start, 1 );
   }

   /* Keep the same winding over multiple buffers:
    */
   dmasz -= (dmasz & 1);
   currentsz -= (currentsz & 1);

   for (j = start ; j < count - 2; j += nr - 2 ) {
      nr = MIN2( currentsz, count - j );
      emit_elts( rmesa, elts+j, nr );
      RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}

static void dma_render_tri_fan_elts( GLcontext *ctx,
				      GLuint start,
				      GLuint count,
				      GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   GLuint j, nr;
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_FAN |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;
   if (currentsz < 8) {
      RADEON_FIREVERTICES( rmesa );
      currentsz = dmasz;
   }

   for (j = start + 1 ; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j + 1 );
      emit_elts( rmesa, elts+start, 1 );
      emit_elts( rmesa, elts+j, nr - 1 );
      RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}


static void dma_render_poly_elts( GLcontext *ctx,
				   GLuint start,
				   GLuint count,
				   GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   GLuint j, nr;
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;

   RADEON_STATECHANGE(rmesa, 0);
   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_FAN |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;
   if (currentsz < 8) {
      RADEON_FIREVERTICES( rmesa );
      currentsz = dmasz;
   }

   for (j = start + 1 ; j < count - 1 ; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j + 1 );
      emit_elts( rmesa, elts+start, 1 );
      emit_elts( rmesa, elts+j, nr - 1 );
      RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}

static void dma_render_quad_strip_elts( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;
   GLuint j, nr;

   RADEON_STATECHANGE(rmesa, 0);
   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;

   /* Emit whole number of quads in total, and in each buffer.
    */
   dmasz -= dmasz & 1;
   count -= (count-start) & 1;
   currentsz -= currentsz & 1;
   
   if (currentsz < 12)
      currentsz = dmasz;

   if (ctx->_TriangleCaps & DD_FLATSHADE) { 
      radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST |
				   RADEON_CP_VC_CNTL_PRIM_WALK_IND));

      currentsz = currentsz/6*2;
      dmasz = dmasz/6*2;

      for (j = start; j < count - 3; j += nr - 2 ) {
	 nr = MIN2( currentsz, count - j );
	 emit_elt_quad_strips( rmesa, elts+j, nr );
	 RADEON_STATECHANGE(rmesa, 0);
	 currentsz = dmasz;
      }
   } 
   else {
      radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_STRIP |
				   RADEON_CP_VC_CNTL_PRIM_WALK_IND));

      for (j = start; j < count - 3; j += nr - 2 ) {
	 nr = MIN2( currentsz, count - j );
	 emit_elts( rmesa, elts+j, nr );
	 RADEON_STATECHANGE(rmesa, 0);
	 currentsz = dmasz;
      }
   }
}


static void dma_render_quads_elts( GLcontext *ctx,
				   GLuint start,
				   GLuint count,
				   GLuint flags )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint *elts = TNL_CONTEXT(ctx)->vb.Elts;
   int dmasz = (RADEON_BUFFER_SIZE - 20) / 2;
   int currentsz;
   GLuint j, nr;

   radeonRasterPrimitive( ctx, (RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST |
				RADEON_CP_VC_CNTL_PRIM_WALK_IND));

   currentsz = ((int)rmesa->vertex_high - (int)rmesa->vertex_low - 20) / 2;

   /* Emit whole number of quads in total, and in each buffer.
    */
   dmasz -= dmasz & 3;
   count -= (count-start) & 3;
   currentsz -= currentsz & 3;

   /* Adjust for rendering as triangles:
    */
   currentsz = currentsz/6*4;
   dmasz = dmasz/6*4;

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count - 3; j += nr - 2 ) {
      nr = MIN2( currentsz, count - j );
      emit_elt_quads( rmesa, elts+j, nr );
	 RADEON_STATECHANGE(rmesa, 0);
      currentsz = dmasz;
   }
}




static dma_render_func dma_render_tab_elts[GL_POLYGON+2] = 
{
   dma_render_points_elts,
   dma_render_lines_elts,
   dma_render_line_loop_elts,
   dma_render_line_strip_elts,
   dma_render_triangles_elts,
   dma_render_tri_strip_elts,
   dma_render_tri_fan_elts,
   dma_render_quads_elts,
   dma_render_quad_strip_elts,
   dma_render_poly_elts,
   dma_render_noop,
};


/**********************************************************************/
/*                  Render whole vertex buffers                       */
/**********************************************************************/


static GLboolean radeon_run_render( GLcontext *ctx,
				  struct gl_pipeline_stage *stage )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   struct vertex_buffer *VB = &tnl->vb; 
   GLuint i, length, flags = 0;
   dma_render_func *tab;

   if (rmesa->retained_buffer && (!VB->Elts || stage->changed_inputs))
      radeonReleaseRetainedBuffer( rmesa );

   if (VB->ClipOrMask)
      return GL_TRUE;		/* don't handle clipping here */

   ctx->Driver.RenderStart( ctx );
   
   if (rmesa->RenderIndex != 0) {
      ctx->Driver.RenderFinish( ctx );
      return GL_TRUE;
   }

   if (ctx->Driver.BuildProjectedVertices == radeonValidateBuildProjVerts) 
      radeonValidateBuildProjVerts( ctx, 0, 0, 0 );

   if (VB->Elts) {
      tab = dma_render_tab_elts;
      if (!rmesa->retained_buffer && !emit_elt_verts(ctx, 0, VB->Count)) {
	 ctx->Driver.RenderFinish( ctx );
	 return GL_TRUE;	/* too many vertices */
      }
   } else {
      tab = dma_render_tab_verts;
   }

   for (i = 0 ; !(flags & PRIM_LAST) ; i += length)
   {
      flags = VB->Primitive[i];
      length = VB->PrimitiveLength[i];	
      if (length)
	 tab[flags & PRIM_MODE_MASK]( ctx, i, i + length, flags );
   } 

   ctx->Driver.RenderFinish( ctx );

   return GL_FALSE;		/* finished the pipe */
}


/**********************************************************************/
/*                          Render pipeline stage                     */
/**********************************************************************/

static void radeon_check_render( GLcontext *ctx, 
				 struct gl_pipeline_stage *stage )
{
   GLuint inputs = VERT_CLIP|VERT_RGBA;
   GLuint i;

   if (ctx->RenderMode == GL_RENDER) {
      if (ctx->_TriangleCaps & DD_SEPERATE_SPECULAR) {
	 inputs |= VERT_SPEC_RGB;
      }

      if (ctx->Texture._ReallyEnabled) {
	 for (i = 0 ; i < ctx->Const.MaxTextureUnits ; i++) {
	    if (ctx->Texture.Unit[i]._ReallyEnabled)
	       inputs |= VERT_TEX(i);
	 }
      }

      if (ctx->Fog.Enabled) 
	 inputs |= VERT_FOG_COORD;
   }

   stage->inputs = inputs;
}


static void dtr( struct gl_pipeline_stage *stage )
{
   (void)stage;
}


const struct gl_pipeline_stage _radeon_render_stage = 
{ 
   "radeon render",
   (_DD_NEW_SEPERATE_SPECULAR |
    _NEW_TEXTURE|
    _NEW_FOG|
    _NEW_RENDERMODE),		/* re-check (new inputs) */
   0,				/* re-run (always runs) */
   GL_TRUE,			/* active */
   0, 0,			/* inputs (set in check_render), outputs */
   0, 0,			/* changed_inputs, private */
   dtr,				/* destructor */
   radeon_check_render,		/* check - initially set to alloc data */
   radeon_run_render		/* run */
};
