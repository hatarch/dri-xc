/*
 * GLX Hardware Device Driver for Intel i810
 * Copyright (C) 1999 Keith Whitwell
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
 * KEITH WHITWELL, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM, 
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR 
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE 
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 *
 */
/* $XFree86: xc/lib/GL/mesa/src/drv/tdfx/tdfxvb.c,v 1.7 2000/11/08 05:02:43 dawes Exp $ */
 
#include "glheader.h"
#include "mtypes.h"
#include "mem.h"
#include "macros.h"
#include "colormac.h"
#include "mmath.h"

#include "swrast_setup/swrast_setup.h"

#include "tdfx_context.h"
#include "tdfx_vb.h"
#include "tdfx_tris.h"
#include "tdfx_state.h"

/* Can do better with integer math:
 */
#define INTERP_UB( t, dstub, outub, inub )	\
do {						\
      GLfloat inf = CHAN_TO_FLOAT( inub );	\
      GLfloat outf = CHAN_TO_FLOAT( outub );	\
      GLfloat dstf = LINTERP( t, inf, outf );	\
      UNCLAMPED_FLOAT_TO_CHAN( dstub, dstf );	\
} while (0)

#define INTERP_F( t, dstf, outf, inf ) dstf = LINTERP( t, inf, outf )



typedef void (*emit_func)( GLcontext *, GLuint, GLuint, void *, GLuint );

static struct {
   emit_func	        emit;
   interp_func		interp;
   copy_pv_func	        copy_pv;
   GLboolean           (*check_tex_sizes)( GLcontext *ctx );
   GLuint               vertex_size;
   GLuint               vertex_stride_shift;
   GLuint               vertex_format;
} setup_tab[TDFX_MAX_SETUP];



#define DO_XYZW (IND & TDFX_WIN_BIT)
#define DO_RGBA (IND & TDFX_RGBA_BIT)
#define DO_SPEC 0
#define DO_FOG  0
#define DO_TEX0 (IND & TDFX_TEX0_BIT)
#define DO_TEX1 (IND & TDFX_TEX1_BIT)
#define DO_TEX2 0
#define DO_TEX3 0
#define DO_PTEX (IND & TDFX_PTEX_BIT)

#define HAVE_PTEX_VERTICES 1
#define HAVE_TINY_VERTICES 1
#define HAVE_NOTEX_VERTICES 0	/* not needed */
#define HAVE_HW_VIEWPORT 0
#define HAVE_HW_DIVIDE 0
#define HAVE_RGBA_COLOR 0

#define LOCAL_VARS tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx)
#define GET_VERTEX_STORE() fxMesa->verts
#define GET_VERTEX_STRIDE_SHIFT() fxMesa->vertex_stride_shift
#define GET_VIEWPORT_MAT() fxMesa->hw_viewport

#define PREPARE_PROJIN GLfloat win = 1.0/in->v.w;
#define PREPARE_PROJOUT GLfloat wout = 1.0/out->v.w;
#define UNPROJI(f) (f*win)
#define UNPROJO(f) (f*wout)
#define REPROJ(f) f *= w

#define VERTEX tdfxVertex


#define IND (TDFX_WIN_BIT|TDFX_RGBA_BIT)
#define TAG(x) x##_wg
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_TEX0_BIT)
#define TAG(x) x##_wgt0
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT)
#define TAG(x) x##_wgt0t1
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_TEX0_BIT|TDFX_PTEX_BIT)
#define TAG(x) x##_wgpt0
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT|TDFX_PTEX_BIT)
#define TAG(x) x##_wgpt0t1
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_TEX0_BIT)
#define TAG(x) x##_t0
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_TEX0_BIT|TDFX_TEX1_BIT)
#define TAG(x) x##_t0t1
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_RGBA_BIT|TDFX_TEX0_BIT)
#define TAG(x) x##_gt0
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (TDFX_RGBA_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT)
#define TAG(x) x##_gt0t1
#include "tnl_dd/t_dd_vbtmp.h"



static void init_setup_tab( void )
{
   init_wg();
   init_wgt0();
   init_wgt0t1();
   init_wgpt0();
   init_wgpt0t1();

   init_t0();
   init_t0t1();
   init_gt0();
   init_gt0t1();
}


void tdfxPrintSetupFlags(char *msg, GLuint flags )
{
   fprintf(stderr, "%s(%x): %s%s%s%s%s%s\n",
	   msg,
	   (int)flags,
	   (flags & TDFX_WIN_BIT)      ? " xyzw," : "", 
	   (flags & TDFX_RGBA_BIT)     ? " rgba," : "",
	   (flags & TDFX_TEX0_BIT)     ? " tex-0," : "",
	   (flags & TDFX_TEX1_BIT)     ? " tex-1," : "");
}



static void transition_to_proj_tex( GLcontext *ctx,
				    GLuint start, 
				    GLuint count, 
				    GLuint newinputs )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   GLuint ind = fxMesa->SetupIndex |= (TDFX_PTEX_BIT|TDFX_RGBA_BIT);

   /* Tdfx handles projective textures nicely; just have to change
    * up to the new vertex format.
    */
   if (setup_tab[ind].vertex_format != fxMesa->vertexFormat) {
      FLUSH_BATCH(fxMesa);
      fxMesa->dirty |= TDFX_UPLOAD_VERTEX_LAYOUT;      
      fxMesa->vertexFormat = setup_tab[ind].vertex_format;
      fxMesa->vertsize = setup_tab[ind].vertex_size;
      fxMesa->vertex_stride_shift = setup_tab[ind].vertex_stride_shift;
   }
}


static void tdfxBuildProjVerts( GLcontext *ctx, 
				GLuint start, 
				GLuint count,
				GLuint newinputs )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   GLubyte *v = ((GLubyte *)fxMesa->verts + (start<<fxMesa->vertex_stride_shift));
   GLuint stride = 1<<fxMesa->vertex_stride_shift;

   newinputs |= fxMesa->SetupNewInputs;
   fxMesa->SetupNewInputs = 0;

   if (!newinputs)
      return;

   if (start == 0 && !setup_tab[fxMesa->setupindex].check_tex_sizes(ctx)) 
      transition_to_proj_tex( ctx, start, count, newinputs );

   if (newinputs & VERT_CLIP) {
      setup_tab[fxMesa->setupindex].emit( ctx, start, count, v, stride );   
   } else {
      GLuint ind = 0;

      if (newinputs & VERT_RGBA)
	 ind |= TDFX_RGBA_BIT;
      
      if (newinputs & VERT_TEX0) 
	 ind |= TDFX_TEX0_BIT;

      if (newinputs & VERT_TEX1)
	 ind |= TDFX_TEX1_BIT;

      ind &= fxMesa->setupindex;

      if (ind) {
	 setup_tab[ind].emit( ctx, start, count, v, stride );   
      }
   }
}

void tdfxValidateBuildProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				GLuint newinputs )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   GLuint ind = TDFX_WIN_BIT|TDFX_RGBA_BIT;

   if (ctx->Texture._ReallyEnabled & 0xf0) 
      ind |= TDFX_TEX1_BIT|TDFX_TEX0_BIT;
   else if (ctx->Texture._ReallyEnabled & 0xf) 
      ind |= TDFX_TEX0_BIT;
   
   fxMesa->setupindex = ind;
   ctx->Driver.BuildProjectedVertices = tdfxBuildProjVerts;

   if (ctx->_TriangleCaps & (DD_TRI_LIGHT_TWOSIDE|DD_TRI_UNFILLED)) {
      ctx->Driver.RenderInterp = _swsetup_RenderInterp;
      ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   } else {
      ctx->Driver.RenderInterp = setup_tab[ind].interp;
      ctx->Driver.RenderCopyPV = setup_tab[ind].copy_pv;
   }

   if (setup_tab[ind].vertex_format != fxMesa->vertexFormat) {
      FLUSH_BATCH(fxMesa);
      fxMesa->dirty |= TDFX_UPLOAD_VERTEX_LAYOUT;      
      fxMesa->vertexFormat = setup_tab[ind].vertex_format;
      fxMesa->vertex_size = setup_tab[ind].vertex_size;
      fxMesa->vertex_stride_shift = setup_tab[ind].vertex_stride_shift;
   }

   if (count)
      ctx->Driver.BuildProjectedVertices( ctx, start, count, newinputs );
}



void tdfxInitVB( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   GLuint size = TNL_CONTEXT(ctx)->vb.Size;

   fxMesa->verts = (tdfxVertex *)ALIGN_MALLOC(size * sizeof(tdfxVertex), 32);

   {
      static int firsttime = 1;
      if (firsttime) {
	 init_setup_tab();
	 firsttime = 0;
      }
   }
}


void tdfxFreeVB( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   if (fxMesa->verts) {
      ALIGN_FREE(fxMesa->verts);
      fxMesa->verts = 0;
   }
}
