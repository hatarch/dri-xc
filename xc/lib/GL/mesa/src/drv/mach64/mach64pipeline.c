/* $XFree86$ */ /* -*- mode: c; c-basic-offset: 3 -*- */
/*
 * DRI/Mesa Hardware Device Driver for ATI 3D Rage Pro
 * Copyright (C) 2000 Gareth Hughes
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
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS
 * OR IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * WITTAWAT YAMWONG, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*
 * Authors:
 *   Gareth Hughes <gareth@valinux.com>
 *
 * Based on code by:
 *   Keith Whitwell <keithw@valinux.com>
 */

#include <stdio.h>

#include "types.h"
#include "fog.h"

#include "mach64vb.h"
#include "mach64dd.h"
#include "mach64tris.h"
#include "mach64pipeline.h"


static struct gl_pipeline_stage mach64_fast_stage = {
   "mach64 fast path",
   (PIPE_OP_VERT_XFORM |
    PIPE_OP_RAST_SETUP_0 |
    PIPE_OP_RAST_SETUP_1 |
    PIPE_OP_RENDER),
   PIPE_PRECALC,
   0, 0, 0, 0, 0, 0, 0, 0, 0,
   mach64DDFastPath
};

#define ILLEGAL_ENABLES (TEXTURE0_3D |		\
			 TEXTURE1_3D |		\
			 ENABLE_TEXMAT0 |	\
			 ENABLE_TEXMAT1 |	\
			 ENABLE_TEXGEN0 |	\
			 ENABLE_TEXGEN1 |	\
			 ENABLE_USERCLIP |	\
			 ENABLE_LIGHT |		\
			 ENABLE_FOG)

/* The driver gets first shot at building the pipeline - make some
 * quick tests to see if we can use the fast path.
 */
GLboolean mach64DDBuildPrecalcPipeline( GLcontext *ctx )
{
   mach64ContextPtr mach64ctx = MACH64_CONTEXT( ctx );
   struct gl_pipeline *pipe = &ctx->CVA.pre;

   if ( ( mach64ctx->render_index == 0 ) &&
	( (ctx->Enabled & ILLEGAL_ENABLES) == 0 ) &&
	( (ctx->Array.Flags & (VERT_OBJ_234 |
			       VERT_TEX0_4 |
			       VERT_TEX1_4 |
			       VERT_ELT)) == (VERT_OBJ_23 | VERT_ELT) ) )
   {
      pipe->stages[0] = &mach64_fast_stage;
      pipe->stages[1] = 0;
      pipe->new_inputs = ctx->RenderFlags & VERT_DATA;
      pipe->ops = pipe->stages[0]->ops;

      mach64ctx->using_fast_path = 1;
      return 1;
   }

   if ( mach64ctx->using_fast_path ) {
      ctx->CVA.VB->ClipOrMask = 0;
      ctx->CVA.VB->ClipAndMask = CLIP_ALL_BITS;
      ctx->Array.NewArrayState |= ctx->Array.Summary;

      mach64ctx->using_fast_path = 0;
      return 0;
   }

   return 0;
}

GLuint mach64DDRegisterPipelineStages( struct gl_pipeline_stage *out,
				       const struct gl_pipeline_stage *in,
				       GLuint nr )
{
   GLuint i, o;

   for ( i = o = 0 ; i < nr ; i++ ) {
      switch ( in[i].ops ) {
      case PIPE_OP_RAST_SETUP_0:
	 out[o] = in[i];
	 out[o].cva_state_change = NEW_LIGHTING|NEW_TEXTURING|NEW_RASTER_OPS;
	 out[o].state_change = ~0;
	 out[o].check = mach64DDCheckPartialRasterSetup;
	 out[o].run = mach64DDPartialRasterSetup;
	 o++;
	 break;

      case PIPE_OP_RAST_SETUP_0 | PIPE_OP_RAST_SETUP_1:
	 out[o] = in[i];
	 out[o].run = mach64DDDoRasterSetup;
	 o++;
	 break;

      case PIPE_OP_FOG:
	 /* Completely replace Mesa's fog processing to generate fog
	  * coordinates instead of messing with colors.
	  */
	 out[o] = gl_fog_coord_stage;
	 o++;
	 break;

      default:
	 out[o++] = in[i];
	 break;
      }
   }

   return o;
}
