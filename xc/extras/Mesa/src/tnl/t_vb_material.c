/* $Id$ */

/*
 * Mesa 3-D graphics library
 * Version:  3.5
 *
 * Copyright (C) 1999-2000  Brian Paul   All Rights Reserved.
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
 * BRIAN PAUL BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
 * AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Author:
 *    Keith Whitwell <keithw@valinux.com>
 */

#include "glheader.h"
#include "colormac.h"
#include "context.h"
#include "light.h"
#include "macros.h"
#include "mem.h"
#include "mmath.h"
#include "simple_list.h"
#include "mtypes.h"

#include "math/m_xform.h"
#include "math/m_matrix.h"

#include "t_context.h"
#include "t_pipeline.h"


static void check_update_materials( GLcontext *ctx,
				    struct gl_pipeline_stage *stage )
{
   stage->active = !ctx->Light.Enabled;
   stage->inputs = VERT_MATERIAL;
   if (ctx->Light.ColorMaterialEnabled)
      stage->inputs |= VERT_RGBA;
}


static GLboolean do_update_materials( GLcontext *ctx, 
				       struct gl_pipeline_stage *stage)
{
   GLuint new_inputs = stage->changed_inputs;

   if (new_inputs) {
      struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;

      if (VB->Flag && (new_inputs & VERT_MATERIAL))
      {
	 GLuint i;
	 GLuint *flag = VB->Flag, count = VB->Count;
	 struct gl_material (*new_material)[2] = VB->Material;
	 GLuint *new_material_mask = VB->MaterialMask;

	 for ( i = 0 ; i <= count ; i++ )
	    if ( flag[i] & VERT_MATERIAL )
	       gl_update_material( ctx, new_material[i], new_material_mask[i] );
      }

      if ((new_inputs & VERT_RGBA) && ctx->Light.ColorMaterialEnabled)
	 gl_update_color_material( ctx, ctx->Current.Color );
   }

   return GL_TRUE;
}

static void dtr( struct gl_pipeline_stage *stage )
{
   (void) stage;
}
   
const struct gl_pipeline_stage _tnl_update_material_stage = 
{ 
   "update materials (no lighting)",
   _NEW_LIGHT,		        /* re-check */
   0,				/* re-run -- no cached data */
   0,0,0,			/* active, inputs, outputs */
   0,0,				/* changed_inputs, private */
   dtr,				/* empty destructor */
   check_update_materials,	/* check */
   do_update_materials		/* run */
};
