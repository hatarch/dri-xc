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

#include "mgacontext.h"
#include "mgatris.h"
#include "mgastate.h"
#include "mgavb.h"

#define HAVE_POINTS      0
#define HAVE_LINES       0
#define HAVE_LINE_STRIPS 0
#define HAVE_TRIANGLES   1
#define HAVE_TRI_STRIPS  0	/* mga can, but how? */
#define HAVE_TRI_FANS    0	/* maybe? */
#define HAVE_POLYGONS    0
#define HAVE_QUADS       0
#define HAVE_QUAD_STRIPS 0

#define HAVE_ELTS        0	/* for now */

#define EMIT_VERTS( ctx, j, nr ) mga_emit_contiguous_verts(ctx, j, (j)+(nr))

#define LOCAL_VARS mgaContextPtr mmesa = MGA_CONTEXT(ctx) 
#define GET_CURRENT_VB_MAX_VERTS() 0 /* fix me */
#define GET_SUBSEQUENT_VB_MAX_VERTS() MGA_BUFFER_SIZE / (mmesa->vertsize * 4);

#define INIT( prim ) mgaRenderRasterPrimitive( ctx, prim )

static void VERT_FALLBACK( GLcontext *ctx, GLuint start, GLuint count, 
			   GLuint flags )
{
   ctx->Driver.RenderPrimitive( ctx, flags & PRIM_MODE_MASK );
   ctx->Driver.BuildProjectedVertices( ctx, start, count, ~0 );
   ctx->Driver.RenderTabVerts[flags&PRIM_MODE_MASK]( ctx, start, count, flags );
   MGA_CONTEXT(ctx)->setupnewinputs |= VERT_CLIP;
}
 

static void CHECK_RENDER( GLcontext *ctx, struct gl_pipeline_stage *stage )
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


#define TAG(x) mga_##x
#include "tnl_dd/t_dd_dmatmp.h"


