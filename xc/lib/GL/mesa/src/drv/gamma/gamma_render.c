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
 *
 */

#include "glheader.h"
#include "context.h"
#include "macros.h"
#include "mem.h"
#include "mtypes.h"
#include "mmath.h"

#include "tnl/t_context.h"

#include "gamma_context.h"
#include "gamma_tris.h"
#include "gamma_vb.h"


/* !! Should template this eventually !! */

static void gamma_emit( GLcontext *ctx, GLuint start, GLuint end)
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte (*col)[4] = VB->ColorPtr[0]->data;
   GLfloat (*coord)[4] = VB->ClipPtr->data;
   const GLubyte *mask = VB->ClipMask;
   GLuint coord_stride = VB->ClipPtr->stride;
   GLuint col_stride = VB->ColorPtr[0]->stride;
   CARD32 vColor;
   gammaVertex v;
   int i;
   GLuint tc0_stride;
   GLfloat (*tc0)[4];
   GLuint tc0_size;

   if (gmesa->DoTex) {
      tc0_stride = VB->TexCoordPtr[0]->stride;
      tc0 = VB->TexCoordPtr[0]->data;
      tc0_size = VB->TexCoordPtr[0]->size;
   }

   if (VB->importable_data) {
      if (start) {
	 coord =  (GLfloat (*)[4])((GLubyte *)coord + start * coord_stride);
         STRIDE_4UB(col, start * col_stride);
	 if (gmesa->DoTex)
	    tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 + start * tc0_stride);
      }

      for (i=start; i < end; i++) {
	    if (mask[i] == 0) {
	       v.v.x = coord[0][0];
	       v.v.y = coord[0][1];
	       v.v.z = coord[0][2];
	       v.v.w = coord[0][3];
	    }
	    coord =  (GLfloat (*)[4])((GLubyte *)coord +  coord_stride);
	    {
	       v.v.color.blue  = col[0][2];
	       v.v.color.green = col[0][1];
	       v.v.color.red   = col[0][0];
	       v.v.color.alpha = col[0][3];
	       STRIDE_4UB(col, col_stride);
	    }
            vColor = (v.v.color.alpha << 24) |
	             (v.v.color.blue  << 16) |
	             (v.v.color.green <<  8) |
	             (v.v.color.red   <<  0);

            if (gmesa->DoTex) {
	       v.v.u0 = tc0[0][0];
	       v.v.v0 = tc0[0][1];
	       if (tc0_size == 4) 
	          v.pv.q0 = tc0[0][3];
	       else
	          v.pv.q0 = 1.0;
	       tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 +  tc0_stride);

	       CHECK_DMA_BUFFER(gmesa, 9);
	       WRITEF(gmesa->buf, Tq4, v.pv.q0);
	       WRITEF(gmesa->buf, Tr4, 1.0);
	       WRITEF(gmesa->buf, Tt4, v.v.u0);
	       WRITEF(gmesa->buf, Ts4, v.v.v0);
            } else {
	       CHECK_DMA_BUFFER(gmesa, 5);
            }
            WRITE(gmesa->buf, PackedColor4, vColor);
	    WRITEF(gmesa->buf, Vw, v.v.w);
	    WRITEF(gmesa->buf, Vz, v.v.z);
	    WRITEF(gmesa->buf, Vy, v.v.y);
	    WRITEF(gmesa->buf, Vx4, v.v.x);
      }
   }
   else {
      for (i=start; i < end; i++) {
	    if (mask[i] == 0) {
	       v.v.x = coord[i][0];
	       v.v.y = coord[i][1];
	       v.v.z = coord[i][2];
	       v.v.w = coord[i][3];
	    }
	    {
	       v.v.color.blue  = col[i][2];
	       v.v.color.green = col[i][1];
	       v.v.color.red   = col[i][0];
	       v.v.color.alpha = col[i][3];
	    }
            vColor = (v.v.color.alpha << 24) |
	             (v.v.color.blue  << 16) |
	             (v.v.color.green <<  8) |
	             (v.v.color.red   <<  0);

            if (gmesa->DoTex) {
	       v.pv.u0 = tc0[i][0];
	       v.pv.v0 = tc0[i][1];
	       if (tc0_size == 4) 
	          v.pv.q0 = tc0[i][3];
	       else
	          v.pv.q0 = 1.0;

	       CHECK_DMA_BUFFER(gmesa, 9);
	       WRITEF(gmesa->buf, Tq4, v.pv.q0);
	       WRITEF(gmesa->buf, Tr4, 1.0);
	       WRITEF(gmesa->buf, Tt4, v.pv.u0);
	       WRITEF(gmesa->buf, Ts4, v.pv.v0);
            } else {
	       CHECK_DMA_BUFFER(gmesa, 5);
            }
            WRITE(gmesa->buf, PackedColor4, vColor);
	    WRITEF(gmesa->buf, Vw, v.v.w);
	    WRITEF(gmesa->buf, Vz, v.v.z);
	    WRITEF(gmesa->buf, Vy, v.v.y);
	    WRITEF(gmesa->buf, Vx4, v.v.x);
      }
   }
}

#define HAVE_POINTS      1
#define HAVE_LINES       1
#define HAVE_LINE_STRIPS 1
#define HAVE_TRIANGLES   1
#define HAVE_TRI_STRIPS  1
#define HAVE_TRI_STRIP_1 0
#define HAVE_TRI_FANS    1
#define HAVE_QUADS       1
#define HAVE_QUAD_STRIPS 1
#define HAVE_POLYGONS    1

#define HAVE_ELTS        0

static void VERT_FALLBACK( GLcontext *ctx,
			   GLuint start,
			   GLuint count,
			   GLuint flags )
{
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   tnl->Driver.RenderPrimitive( ctx, flags & PRIM_MODE_MASK );
   tnl->Driver.BuildProjectedVertices( ctx, start, count, ~0 );
   tnl->Driver.RenderTabVerts[flags&PRIM_MODE_MASK]( ctx, start, count, flags );
   GAMMA_CONTEXT(ctx)->SetupNewInputs = VERT_CLIP;
}

static const GLuint hw_prim[GL_POLYGON+1] = {
   B_PrimType_Points,
   B_PrimType_Lines,
   B_PrimType_LineLoop,
   B_PrimType_LineStrip,
   B_PrimType_Triangles,
   B_PrimType_TriangleStrip,
   B_PrimType_TriangleFan,
   B_PrimType_Quads,
   B_PrimType_QuadStrip,
   B_PrimType_Polygon
};

static __inline void gammaStartPrimitive( gammaContextPtr gmesa, GLenum prim )
{
   CHECK_DMA_BUFFER(gmesa, 1);
   WRITE(gmesa->buf, Begin, gmesa->Begin | hw_prim[prim]);
}

static __inline void gammaEndPrimitive( gammaContextPtr gmesa )
{
   CHECK_DMA_BUFFER(gmesa, 1);
   WRITE(gmesa->buf, End, 0);
}

#define LOCAL_VARS gammaContextPtr gmesa = GAMMA_CONTEXT(ctx)
#define INIT( prim ) gammaStartPrimitive( gmesa, prim )
#define FINISH gammaEndPrimitive( gmesa )
#define NEW_PRIMITIVE()  /* GAMMA_STATECHANGE( gmesa, 0 ) */
#define FIRE_VERTICES()  /* GAMMA_FIREVERTICES( gmesa ) */
#define GET_CURRENT_VB_MAX_VERTS() \
  (gmesa->bufSize - gmesa->bufCount) / 2
#define GET_SUBSEQUENT_VB_MAX_VERTS() \
  GAMMA_DMA_BUFFER_SIZE / 2
#define EMIT_VERTS( ctx, j, nr ) gamma_emit(ctx, j, (j)+(nr))

#define TAG(x) gamma_##x
#include "tnl_dd/t_dd_dmatmp.h"


/**********************************************************************/
/*                          Render pipeline stage                     */
/**********************************************************************/


static GLboolean gamma_run_render( GLcontext *ctx,
				  struct gl_pipeline_stage *stage )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
   TNLcontext *tnl = TNL_CONTEXT(ctx);
   struct vertex_buffer *VB = &tnl->vb;
   GLuint i, length, flags = 0;
   render_func *tab;

				/* GH: THIS IS A HACK!!! */
   if (VB->ClipOrMask || gmesa->RenderIndex != 0 || ctx->Line.StippleFlag)
      return GL_TRUE;		/* don't handle clipping or stipple here */

   /* We don't do elts */
   if (VB->Elts)
      return GL_TRUE;

   if (stage->inputs & VERT_TEX0) 
      gmesa->DoTex = 1;
   else 
      gmesa->DoTex = 0;

   tab = TAG(render_tab_verts);

   tnl->Driver.RenderStart( ctx );

   for (i = 0 ; !(flags & PRIM_LAST) ; i += length)
   {
      flags = VB->Primitive[i];
      length = VB->PrimitiveLength[i];
      if (length)
	 tab[flags & PRIM_MODE_MASK]( ctx, i, i + length, flags );
   }

   tnl->Driver.RenderFinish( ctx );

   return GL_FALSE;		/* finished the pipe */
}


static void gamma_check_render( GLcontext *ctx,
				 struct gl_pipeline_stage *stage )
{
   GLuint inputs = VERT_CLIP|VERT_RGBA;

   if (ctx->RenderMode == GL_RENDER) {
      if (ctx->_TriangleCaps & DD_SEPARATE_SPECULAR)
	 inputs |= VERT_SPEC_RGB;

      if (ctx->Texture.Unit[0]._ReallyEnabled)
	 inputs |= VERT_TEX(0);

      if (ctx->Texture.Unit[1]._ReallyEnabled)
	 inputs |= VERT_TEX(1);

      if (ctx->Fog.Enabled)
	 inputs |= VERT_FOG_COORD;
   }

   stage->inputs = inputs;
}


static void dtr( struct gl_pipeline_stage *stage )
{
   (void)stage;
}


const struct gl_pipeline_stage _gamma_render_stage =
{
   "gamma render",
   (_DD_NEW_SEPARATE_SPECULAR |
    _NEW_TEXTURE|
    _NEW_FOG|
    _NEW_RENDERMODE),		/* re-check (new inputs) */
   0,				/* re-run (always runs) */
   GL_TRUE,			/* active */
   0, 0,			/* inputs (set in check_render), outputs */
   0, 0,			/* changed_inputs, private */
   dtr,				/* destructor */
   gamma_check_render,		/* check - initially set to alloc data */
   gamma_run_render		/* run */
};
