/* $Id$ */

/*
 * Intel i810 DRI driver for Mesa 3.5
 *
 * Copyright (C) 1999-2000  Keith Whitwell   All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice shall be included
 * in all copies or substantial portions of the Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND,
 * EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND
 * NONINFRINGEMENT.  IN NO EVENT SHALL KEITH WHITWELL BE LIABLE FOR
 * ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
 * CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
 * WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Author:
 *    Keith Whitwell <keithw@valinux.com> 
 */


/*
 * Render unclipped vertex buffers by emitting vertices directly to
 * dma buffers.  Use strip/fan hardware acceleration where possible.
 *
 * For indexed vertices, build projected vertices in memory and copy
 * to dma buffers.  For regular vertices, build the vertices in dma
 * and avoid the copy.
 *    ---> Not really a win.  Just do normal rendering for indexed
 *         vertices.  Hardware with native indexed vertices could
 *         emit the indices after the vertices for a win.
 */
#include "glheader.h"
#include "context.h"
#include "macros.h"
#include "mem.h"
#include "mtypes.h"
#include "mmath.h"

#include "tnl/t_context.h"

#include "i810context.h"
#include "i810tris.h"
#include "i810state.h"
#include "i810vb.h"
				  
/**********************************************************************/
/*                  Render whole begin/end objects                    */
/**********************************************************************/


#define INIT(prim, hwprim)			\
do {						\
   i810ContextPtr imesa = I810_CONTEXT(ctx);	\
   FLUSH_BATCH(imesa);				\
   if (hwprim != imesa->hw_primitive) {		\
      i810DDRenderPrimitive( ctx, prim );	\
      imesa->hw_primitive = hwprim;		\
   }						\
} while (0)

static __inline void emit_verts( GLcontext *ctx, GLuint j, GLuint nr )
{
   i810_emit_contiguous_verts( ctx, j, j + nr );
}


/* Fallback to normal rendering.
 */
static void dma_render_fallback( GLcontext *ctx,
				  GLuint start,
				  GLuint count,
				  GLuint flags )
{
   ctx->Driver.RenderPrimitive( ctx, flags & PRIM_MODE_MASK );
   ctx->Driver.BuildProjectedVertices( ctx, start, count, ~0 );
   ctx->Driver.RenderTabVerts[flags&PRIM_MODE_MASK]( ctx, start, count, flags );
   I810_CONTEXT(ctx)->setupdone = 0;
}

static void dma_render_noop( GLcontext *ctx,
			     GLuint start,
			     GLuint count,
			     GLuint flags )
{
}


static void dma_render_lines( GLcontext *ctx,
				   GLuint start,
				   GLuint count,
				   GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint dmasz = I810_DMA_BUF_SZ / (imesa->vertsize * 4);
   GLuint j, nr;

   INIT(GL_LINES, PR_LINES);
   
   /* Emit whole number of lines in total and in each buffer:
    */
   count -= (count-start) & 1;
   dmasz -= dmasz & 1;

   for (j = start; j < count; j += nr ) {
      nr = MIN2( dmasz, count - j );
      emit_verts( ctx, j, nr );
   }
}


static void dma_render_line_strip( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint dmasz = I810_DMA_BUF_SZ / (imesa->vertsize * 4) - 1;
   GLuint j, nr;

   INIT(GL_LINE_STRIP, PR_LINESTRIP);
   for (j = start; j < count - 1; j += nr - 1 ) {
      nr = MIN2( dmasz, count - j );
      emit_verts( ctx, j, nr );
   }
}


static void dma_render_line_loop( GLcontext *ctx,
				       GLuint start,
				       GLuint count,
				       GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint dmasz = I810_DMA_BUF_SZ / (imesa->vertsize * 4) - 1;
   GLuint j, nr;

   INIT(GL_LINE_LOOP, PR_LINESTRIP);

   if (flags & PRIM_BEGIN) 
      j = start;
   else
      j = start + 1;

   for ( ; j < count - 1; j += nr - 1 ) {
      nr = MIN2( dmasz, count - j );
      emit_verts( ctx, j, nr );
   }
      
   if (flags & PRIM_END) 
      emit_verts( ctx, start, 1 );
}


/* For verts, we still eliminate the copy from main memory to dma
 * buffers.  For elts, this is probably no better (worse?) than the
 * standard path.
 */
static void dma_render_triangles( GLcontext *ctx,
				       GLuint start,
				       GLuint count,
				       GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint dmasz = (I810_DMA_BUF_SZ / (imesa->vertsize * 12)) * 3;
   GLuint j, nr;

   INIT(GL_TRIANGLES, PR_TRIANGLES);
   
   /* Emit whole number of tris in total.  dmasz is already a multiple
    * of 3.
    */
   count -= (count-start)%3;

   for (j = start; j < count; j += nr) {
      nr = MIN2( dmasz, count - j );
      emit_verts( ctx, j, nr );
   }
}



static void dma_render_tri_strip( GLcontext *ctx,
				       GLuint start,
				       GLuint count,
				       GLuint flags )
{
   GLuint j, nr;
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint dmasz = I810_DMA_BUF_SZ / (imesa->vertsize * 4) - 2;

   if (flags & PRIM_PARITY)
      INIT(GL_TRIANGLE_STRIP, PR_TRISTRIP_1);
   else 
      INIT(GL_TRIANGLE_STRIP, PR_TRISTRIP_0);

   /* Keep the same winding over multiple buffers:
    */
   dmasz -= (dmasz & 1);

   for (j = start ; j < count - 2; j += nr - 2 ) {
      nr = MIN2( dmasz, count - j );
      emit_verts( ctx, j, nr );
   }
}

static void dma_render_tri_fan( GLcontext *ctx,
				     GLuint start,
				     GLuint count,
				     GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint j, nr;
   GLuint dmasz = I810_DMA_BUF_SZ / (imesa->vertsize * 4) - 2;

   INIT(GL_TRIANGLE_FAN, PR_TRIFAN);

   for (j = start + 1 ; j < count - 2; j += nr - 2 ) {
      nr = MIN2( dmasz, count - (j + 1) );
      emit_verts( ctx, start, 1 );
      emit_verts( ctx, j, nr - 1 );
   }
}


static void dma_render_poly( GLcontext *ctx,
			     GLuint start,
			     GLuint count,
			     GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint j, nr;
   GLuint dmasz = I810_DMA_BUF_SZ / (imesa->vertsize * 4) - 2;

   INIT(GL_TRIANGLE_FAN, PR_POLYGON);

   for (j = start + 1 ; j < count - 2 ; j += nr - 2 ) {
      nr = MIN2( dmasz, count - (j + 1) );
      emit_verts( ctx, start, 1 );
      emit_verts( ctx, j, nr - 1 );
   }
}

static void dma_render_quad_strip( GLcontext *ctx,
					GLuint start,
					GLuint count,
					GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint j, nr;
   GLuint dmasz = I810_DMA_BUF_SZ / (imesa->vertsize * 4) - 2;

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      dma_render_fallback( ctx, start, count, flags );
      return;
   }

   INIT(GL_QUAD_STRIP, PR_TRISTRIP_0);

   /* Emit whole number of quads in total, and in each buffer.
    */
   dmasz -= dmasz & 1;
   count -= (count-start) & 1;

   for (j = start; j < count - 2; j += nr - 2 ) {
      nr = MIN2( dmasz, count - j );
      emit_verts( ctx, j, nr );
   }
}


static void (*dma_render_tab[GL_POLYGON+2])(GLcontext *,
					    GLuint,
					    GLuint,
					    GLuint) = 
{
   dma_render_fallback,
   dma_render_lines,
   dma_render_line_loop,
   dma_render_line_strip,
   dma_render_triangles,
   dma_render_tri_strip,
   dma_render_tri_fan,
   dma_render_fallback,
   dma_render_quad_strip,
   dma_render_poly,
   dma_render_noop,
};






/**********************************************************************/
/*                  Render whole vertex buffers                       */
/**********************************************************************/


static GLboolean i810_run_render( GLcontext *ctx,
				  struct gl_pipeline_stage *stage )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   struct vertex_buffer *VB = &tnl->vb; 
   GLuint i, length, flags = 0;

   /* Don't handle clipping yet.
    * No reason to do this for elts.
    */
   if (VB->ClipOrMask || imesa->renderindex != 0 || VB->Elts) 
      return GL_TRUE;

   if (ctx->Driver.RenderStart)
      ctx->Driver.RenderStart( ctx );
   
   if (ctx->Driver.BuildProjectedVertices == i810ValidateBuildProjVerts) 
      i810ValidateBuildProjVerts( ctx, 0, 0, 0 );

   imesa->setupdone = 0;      

   for (i = 0 ; !(flags & PRIM_LAST) ; i += length)
   {
      flags = VB->Primitive[i];
      length= VB->PrimitiveLength[i];	
      ASSERT(length || (flags & PRIM_LAST));
      ASSERT((flags & PRIM_MODE_MASK) <= GL_POLYGON+1);
/*  	 fprintf(stderr, "Render %s %d..%d\n", */
/*  		 _mesa_prim_name[flags&PRIM_MODE_MASK], i, i+length); */
      if (length)
	 dma_render_tab[flags & PRIM_MODE_MASK]( ctx, i, i + length, flags );
   } 

   if (ctx->Driver.RenderFinish)
      ctx->Driver.RenderFinish( ctx );

   return GL_FALSE;		/* finished the pipe */
}


/**********************************************************************/
/*                          Render pipeline stage                     */
/**********************************************************************/

static void i810_check_render( GLcontext *ctx, struct gl_pipeline_stage *stage )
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


const struct gl_pipeline_stage _i810_render_stage = 
{ 
   "i810 render",
   (_DD_NEW_SEPERATE_SPECULAR |
    _NEW_TEXTURE|
    _NEW_FOG|
    _NEW_RENDERMODE),		/* re-check (new inputs) */
   0,				/* re-run (always runs) */
   GL_TRUE,			/* active */
   0, 0,			/* inputs (set in check_render), outputs */
   0, 0,			/* changed_inputs, private */
   dtr,				/* destructor */
   i810_check_render,		/* check - initially set to alloc data */
   i810_run_render		/* run */
};
