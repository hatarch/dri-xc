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
   I810_CONTEXT(ctx)->SetupNewInputs = VERT_CLIP;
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
   int dmasz = I810_DMA_BUF_SZ-8 / (imesa->vertsize * 4);
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 4));
   GLuint j, nr;

   i810RasterPrimitive( ctx, GL_LINES, PR_LINES);
   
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


static void dma_render_line_strip( GLcontext *ctx,
				   GLuint start,
				   GLuint count,
				   GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);

/*     if ((count - start) * imesa->vertsize < I810_DMA_BUF_SZ-8) */
   int dmasz = (I810_DMA_BUF_SZ-8) / (imesa->vertsize * 4);
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 4));
   GLuint j, nr;

   i810RasterPrimitive( ctx, GL_LINES, PR_LINESTRIP);
   I810_STATECHANGE(imesa, 0);

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
}


static void dma_render_line_loop( GLcontext *ctx,
				  GLuint start,
				  GLuint count,
				  GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   int dmasz = (I810_DMA_BUF_SZ-8) / (imesa->vertsize * 4);
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 4));
   GLuint j, nr;

   i810RasterPrimitive( ctx, GL_LINES, PR_LINESTRIP);
   I810_STATECHANGE(imesa, 0);

   if (flags & PRIM_BEGIN) 
      j = start;
   else
      j = start + 1;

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
   int dmasz = ((I810_DMA_BUF_SZ-8) / (imesa->vertsize * 12)) * 3;
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 12)) * 3;
   GLuint j, nr;

   i810RasterPrimitive( ctx, GL_TRIANGLES, PR_TRIANGLES);
   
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



static void dma_render_tri_strip( GLcontext *ctx,
				  GLuint start,
				  GLuint count,
				  GLuint flags )
{
   GLuint j, nr;
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   int dmasz = (I810_DMA_BUF_SZ-8) / (imesa->vertsize * 4);
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 4));

   if (flags & PRIM_PARITY)
      i810RasterPrimitive( ctx, GL_TRIANGLES, PR_TRISTRIP_1);
   else 
      i810RasterPrimitive( ctx, GL_TRIANGLES, PR_TRISTRIP_0);
   I810_STATECHANGE(imesa, 0);

   /* Keep the same winding over multiple buffers:
    */
   dmasz -= (dmasz & 1);
   currentsz -= (currentsz & 1);

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start ; j < count - 2; j += nr - 2 ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
   }
}

static void dma_render_tri_fan( GLcontext *ctx,
				GLuint start,
				GLuint count,
				GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint j, nr;
   int dmasz = (I810_DMA_BUF_SZ-8) / (imesa->vertsize * 4);
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 4));

   i810RasterPrimitive( ctx, GL_TRIANGLES, PR_TRIFAN);
   I810_STATECHANGE(imesa, 0);

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start + 1 ; j < count - 1; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j + 1 );
      emit_verts( ctx, start, 1 );
      emit_verts( ctx, j, nr - 1 );
      currentsz = dmasz;
   }
}


static void dma_render_poly( GLcontext *ctx,
			     GLuint start,
			     GLuint count,
			     GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint j, nr;
   int dmasz = (I810_DMA_BUF_SZ-8) / (imesa->vertsize * 4);
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 4));

   i810RasterPrimitive( ctx, GL_TRIANGLES, PR_POLYGON);
   I810_STATECHANGE(imesa, 0);

   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start + 1 ; j < count - 1 ; j += nr - 1 ) {
      nr = MIN2( currentsz, count - j + 1 );
      emit_verts( ctx, start, 1 );
      emit_verts( ctx, j, nr - 1 );
      currentsz = dmasz;
   }
}

static void dma_render_quad_strip( GLcontext *ctx,
				   GLuint start,
				   GLuint count,
				   GLuint flags )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint j, nr;
   int dmasz = (I810_DMA_BUF_SZ-8) / (imesa->vertsize * 4);
   int currentsz = (((int)imesa->vertex_high - (int)imesa->vertex_low - 8) / 
		    (imesa->vertsize * 4));

   if (ctx->_TriangleCaps & DD_FLATSHADE) {
      dma_render_fallback( ctx, start, count, flags );
      return;
   } 

   i810RasterPrimitive( ctx, GL_TRIANGLES, PR_TRISTRIP_0 );
   I810_STATECHANGE(imesa, 0);

   /* Emit whole number of quads in total, and in each buffer.
    */
   dmasz -= dmasz & 1;
   currentsz -= currentsz & 1;
   count -= (count-start) & 1;
   
   if (currentsz < 8)
      currentsz = dmasz;

   for (j = start; j < count - 3; j += nr - 2 ) {
      nr = MIN2( currentsz, count - j );
      emit_verts( ctx, j, nr );
      currentsz = dmasz;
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

   ctx->Driver.RenderStart( ctx );
   
   if (ctx->Driver.BuildProjectedVertices == i810ValidateBuildProjVerts) 
      i810ValidateBuildProjVerts( ctx, 0, 0, 0 );

   imesa->SetupNewInputs = VERT_CLIP;      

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
