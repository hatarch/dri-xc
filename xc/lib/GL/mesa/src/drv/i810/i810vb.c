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
/* $XFree86: xc/lib/GL/mesa/src/drv/i810/i810vb.c,v 1.7 2000/11/08 05:02:43 dawes Exp $ */
 
#include "glheader.h"
#include "mtypes.h"
#include "mem.h"
#include "macros.h"
#include "colormac.h"
#include "mmath.h"

#include "swrast_setup/swrast_setup.h"

#include "i810context.h"
#include "i810vb.h"
#include "i810ioctl.h"
#include "i810tris.h"
#include "i810state.h"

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
   GLuint               vertsize;
   GLuint               vertex_stride_shift;
   GLuint               vc_format;
} setup_tab[I810_MAX_SETUP];



static void copy_pv_rgba4_spec5( GLcontext *ctx, GLuint edst, GLuint esrc )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   GLubyte *i810verts = (GLubyte *)imesa->verts;
   GLuint shift = imesa->vertex_stride_shift;
   i810Vertex *dst = (i810Vertex *)(i810verts + (edst << shift));
   i810Vertex *src = (i810Vertex *)(i810verts + (esrc << shift));
   dst->ui[4] = src->ui[4];
   dst->ui[5] = src->ui[5];
}

static void copy_pv_rgba4( GLcontext *ctx, GLuint edst, GLuint esrc )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   GLubyte *i810verts = (GLubyte *)imesa->verts;
   GLuint shift = imesa->vertex_stride_shift;
   i810Vertex *dst = (i810Vertex *)(i810verts + (edst << shift));
   i810Vertex *src = (i810Vertex *)(i810verts + (esrc << shift));
   dst->ui[4] = src->ui[4];
}

static void copy_pv_rgba3( GLcontext *ctx, GLuint edst, GLuint esrc )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   GLubyte *i810verts = (GLubyte *)imesa->verts;
   GLuint shift = imesa->vertex_stride_shift;
   i810Vertex *dst = (i810Vertex *)(i810verts + (edst << shift));
   i810Vertex *src = (i810Vertex *)(i810verts + (esrc << shift));
   dst->ui[3] = src->ui[3];
}


#define IND (I810_WIN_BIT|I810_RGBA_BIT)
#define TAG(x) x##_wg
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT)
#define TAG(x) x##_wgs
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wgt0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wgt0t1
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_TEX0_BIT|I810_PTEX_BIT)
#define TAG(x) x##_wgpt0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wgst0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wgst0t1
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_PTEX_BIT)
#define TAG(x) x##_wgspt0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT)
#define TAG(x) x##_wgf
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT)
#define TAG(x) x##_wgfs
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wgft0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wgft0t1
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT|I810_PTEX_BIT)
#define TAG(x) x##_wgfpt0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wgfst0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wgfst0t1
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_PTEX_BIT)
#define TAG(x) x##_wgfspt0
#include "i810vbtmp.h"

#if 0
#define IND (I810_WIN_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wt0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wt0t1
#include "i810vbtmp.h"
#endif

#if 1
#define IND (I810_TEX0_BIT)
#define TAG(x) x##_t0
#include "i810vbtmp.h"

#define IND (I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_t0t1
#include "i810vbtmp.h"

#define IND (I810_FOG_BIT)
#define TAG(x) x##_f
#include "i810vbtmp.h"

#define IND (I810_FOG_BIT|I810_TEX0_BIT)
#define TAG(x) x##_ft0
#include "i810vbtmp.h"

#define IND (I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_ft0t1
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT)
#define TAG(x) x##_g
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_SPEC_BIT)
#define TAG(x) x##_gs
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_TEX0_BIT)
#define TAG(x) x##_gt0
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_gt0t1
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT)
#define TAG(x) x##_gst0
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_gst0t1
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_FOG_BIT)
#define TAG(x) x##_gf
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT)
#define TAG(x) x##_gfs
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT)
#define TAG(x) x##_gft0
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_gft0t1
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT)
#define TAG(x) x##_gfst0
#include "i810vbtmp.h"

#define IND (I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_gfst0t1
#include "i810vbtmp.h"
#endif


static void init_setup_tab( void )
{
   init_wg();
   init_wgs();
   init_wgt0();
   init_wgt0t1();
   init_wgpt0();
   init_wgst0();
   init_wgst0t1();
   init_wgspt0();
   init_wgf();
   init_wgfs();
   init_wgft0();
   init_wgft0t1();
   init_wgfpt0();
   init_wgfst0();
   init_wgfst0t1();
   init_wgfspt0();
#if 0
   init_wt0();		     	/* 6 dword single-tex */
   init_wt0t1();		/* 8 dword multi-tex */
#endif
#if 1
   init_t0();
   init_t0t1();
   init_f();
   init_ft0();
   init_ft0t1();
   init_g();
   init_gs();
   init_gt0();
   init_gt0t1();
   init_gst0();
   init_gst0t1();
   init_gf();
   init_gfs();
   init_gft0();
   init_gft0t1();
   init_gfst0();
   init_gfst0t1();
#endif
}



void i810PrintSetupFlags(char *msg, GLuint flags )
{
   fprintf(stderr, "%s(%x): %s%s%s%s%s%s\n",
	   msg,
	   (int)flags,
	   (flags & I810_WIN_BIT)      ? " xyzw," : "", 
	   (flags & I810_RGBA_BIT)     ? " rgba," : "",
	   (flags & I810_SPEC_BIT)     ? " spec," : "",
	   (flags & I810_FOG_BIT)      ? " fog," : "",
	   (flags & I810_TEX0_BIT)     ? " tex-0," : "",
	   (flags & I810_TEX1_BIT)     ? " tex-1," : "");
}



static void transition_to_proj_tex( GLcontext *ctx,
				    GLuint start, 
				    GLuint count, 
				    GLuint newinputs )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   imesa->setupindex |= I810_PTEX_BIT;

   _swsetup_RenderStart( ctx );
   ctx->Driver.RenderInterp = _swsetup_RenderInterp;
   ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   ctx->Driver.RenderClippedLine = i810RenderClippedLine;
   ctx->Driver.RenderClippedPolygon = i810RenderClippedPoly;
   ctx->Driver.BuildProjectedVertices( ctx, start, count, newinputs );
}


static void i810BuildProjVerts( GLcontext *ctx, 
				GLuint start, 
				GLuint count,
				GLuint newinputs )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   GLubyte *v = ((GLubyte *)imesa->verts + (start<<imesa->vertex_stride_shift));
   GLuint stride = 1<<imesa->vertex_stride_shift;

   newinputs |= imesa->SetupNewInputs;
   imesa->SetupNewInputs = 0;

   if (!newinputs)
      return;

   /* Not very nice.  Perhaps generate this function in vbtmp.h to
    * skip this test?  
    */
   if (start == 0 && !setup_tab[imesa->setupindex].check_tex_sizes(ctx)) {
      transition_to_proj_tex( ctx, start, count, newinputs|VERT_CLIP );
      return;
   }

#if 0
      setup_tab[imesa->setupindex].emit( ctx, start, count, v, stride );   
#else
   if (newinputs & VERT_CLIP) {
      setup_tab[imesa->setupindex].emit( ctx, start, count, v, stride );   
   } else {
      GLuint ind = 0;

      if (newinputs & VERT_RGBA)
	 ind |= I810_RGBA_BIT;
      
      if (newinputs & VERT_SPEC_RGB)
	 ind |= I810_SPEC_BIT;

      if (newinputs & VERT_TEX0) 
	 ind |= I810_TEX0_BIT;

      if (newinputs & VERT_TEX1)
	 ind |= I810_TEX1_BIT;

      if (newinputs & VERT_FOG_COORD)
	 ind |= I810_FOG_BIT;

      ind &= imesa->setupindex;

      if (ind) {
	 setup_tab[ind].emit( ctx, start, count, v, stride );   
      }
   }
#endif
}

void i810ValidateBuildProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				GLuint newinputs )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   GLuint ind = I810_WIN_BIT|I810_RGBA_BIT;

   if (ctx->_TriangleCaps & DD_SEPERATE_SPECULAR) 
      ind |= I810_SPEC_BIT;

   if (ctx->Fog.Enabled) 
      ind |= I810_FOG_BIT;
   
   if (ctx->Texture._ReallyEnabled & 0xf0) 
      ind |= I810_TEX1_BIT|I810_TEX0_BIT;
   else if (ctx->Texture._ReallyEnabled & 0xf) 
      ind |= I810_TEX0_BIT;
   
   imesa->setupindex = ind;
   ctx->Driver.BuildProjectedVertices = i810BuildProjVerts;

   if (ctx->_TriangleCaps & (DD_TRI_LIGHT_TWOSIDE|DD_TRI_UNFILLED)) {
      ctx->Driver.RenderInterp = _swsetup_RenderInterp;
      ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   } else {
      ctx->Driver.RenderInterp = setup_tab[ind].interp;
      ctx->Driver.RenderCopyPV = setup_tab[ind].copy_pv;
   }

   if (setup_tab[ind].vc_format != imesa->Setup[I810_CTXREG_VF]) {
      I810_STATECHANGE(imesa, I810_UPLOAD_CTX);
      imesa->Setup[I810_CTXREG_VF] = setup_tab[ind].vc_format;
      imesa->vertsize = setup_tab[ind].vertsize;
      imesa->vertex_stride_shift = setup_tab[ind].vertex_stride_shift;
   }

   if (count)
      ctx->Driver.BuildProjectedVertices( ctx, start, count, newinputs );
}



void i810_emit_contiguous_verts( GLcontext *ctx,
				 GLuint start,
				 GLuint count )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint vertsize = imesa->vertsize * 4;
   GLuint *dest = i810AllocDmaLow( imesa, (count-start) * vertsize);
   setup_tab[imesa->setupindex].emit( ctx, start, count, dest, vertsize );
}
				   


void i810InitVB( GLcontext *ctx )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLuint size = TNL_CONTEXT(ctx)->vb.Size;

   imesa->verts = (i810Vertex *)ALIGN_MALLOC(size * sizeof(i810Vertex), 32);

   {
      static int firsttime = 1;
      if (firsttime) {
	 init_setup_tab();
	 firsttime = 0;
      }
   }
}


void i810FreeVB( GLcontext *ctx )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   if (imesa->verts) {
      ALIGN_FREE(imesa->verts);
      imesa->verts = 0;
   }
}
