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
 *           Keith Whitwell, <keithw@valinux.com>
 *
 * 3DLabs Gamma driver.
 */
 
#include "glheader.h"
#include "mtypes.h"
#include "mem.h"
#include "macros.h"
#include "colormac.h"
#include "mmath.h"

#include "swrast_setup/swrast_setup.h"
#include "tnl/t_context.h"

#include "gamma_context.h"
#include "gamma_vb.h"
#include "gamma_tris.h"
#include "gamma_state.h"


#define GAMMA_TEX0_BIT       0x1	
#define GAMMA_RGBA_BIT       0x2
#define GAMMA_XYZW_BIT       0x4
#define GAMMA_PTEX_BIT       0x8
#define GAMMA_MAX_SETUP      0x10

static struct {
   void                (*emit)( GLcontext *, GLuint, GLuint, void *, GLuint );
   interp_func		interp;
   copy_pv_func	        copy_pv;
   GLboolean           (*check_tex_sizes)( GLcontext *ctx );
   GLuint               vertex_size;         /* unused */
   GLuint               vertex_stride_shift; /* unused */
   GLuint               vertex_format;       /* unused */
} setup_tab[GAMMA_MAX_SETUP];


/* Only one vertex format, atm, so no need to give them names:
 */
#define TINY_VERTEX_FORMAT      0
#define NOTEX_VERTEX_FORMAT     0
#define TEX0_VERTEX_FORMAT      0
#define TEX1_VERTEX_FORMAT      0
#define PROJ_TEX1_VERTEX_FORMAT 0
#define TEX2_VERTEX_FORMAT      0
#define TEX3_VERTEX_FORMAT      0
#define PROJ_TEX3_VERTEX_FORMAT 0

#define DO_XYZW (IND & GAMMA_XYZW_BIT)
#define DO_RGBA (IND & GAMMA_RGBA_BIT)
#define DO_SPEC 0
#define DO_FOG  0
#define DO_TEX0 (IND & GAMMA_TEX0_BIT)
#define DO_TEX1 0
#define DO_TEX2 0
#define DO_TEX3 0
#define DO_PTEX (IND & GAMMA_PTEX_BIT)
			       
#define VERTEX gammaVertex
#define GET_VIEWPORT_MAT() GAMMA_CONTEXT(ctx)->hw_viewport
#define GET_TEXSOURCE(n)  n
#define GET_VERTEX_FORMAT() 0
#define GET_VERTEX_STORE() GAMMA_CONTEXT(ctx)->verts
#define GET_VERTEX_STRIDE_SHIFT() 5 /* 8 dword stride */
#define INVALIDATE_STORED_VERTICES()

#define HAVE_HW_VIEWPORT    0	/* actually, it does, but I can't test it */
#define HAVE_HW_DIVIDE      0	/* probably this too */
#define HAVE_RGBA_COLOR     0
#define HAVE_TINY_VERTICES  0
#define HAVE_NOTEX_VERTICES 0
#define HAVE_TEX0_VERTICES  1	/* single vertex format */
#define HAVE_TEX1_VERTICES  0
#define HAVE_TEX2_VERTICES  0
#define HAVE_TEX3_VERTICES  0
#define HAVE_PTEX_VERTICES  0

#define UNVIEWPORT_VARS  GLfloat h = GAMMA_CONTEXT(ctx)->driDrawable->h
#define UNVIEWPORT_X(x)  x - SUBPIXEL_X
#define UNVIEWPORT_Y(y)  - y + h + SUBPIXEL_Y
#define UNVIEWPORT_Z(z)  z * (float)0xffff

#define PTEX_FALLBACK()		/* never needed */

/***********************************************************************
 *         Generate  pv-copying and translation functions              *
 ***********************************************************************/

#define TAG(x) gamma_##x
#include "tnl_dd/t_dd_vb.c"

/***********************************************************************
 *             Generate vertex emit and interp functions               *
 ***********************************************************************/


#define IND (GAMMA_XYZW_BIT|GAMMA_RGBA_BIT)
#define TAG(x) x##_wg
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (GAMMA_XYZW_BIT|GAMMA_RGBA_BIT|GAMMA_TEX0_BIT)
#define TAG(x) x##_wgt0
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (GAMMA_XYZW_BIT|GAMMA_RGBA_BIT|GAMMA_TEX0_BIT|GAMMA_PTEX_BIT)
#define TAG(x) x##_wgpt0
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (GAMMA_TEX0_BIT)
#define TAG(x) x##_t0
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (GAMMA_RGBA_BIT)
#define TAG(x) x##_g
#include "tnl_dd/t_dd_vbtmp.h"

#define IND (GAMMA_RGBA_BIT|GAMMA_TEX0_BIT)
#define TAG(x) x##_gt0
#include "tnl_dd/t_dd_vbtmp.h"



static void init_setup_tab( void )
{
   init_wg();
   init_wgt0();
   init_wgpt0();
   init_t0();
   init_g();
   init_gt0();
}



void gammaPrintSetupFlags(char *msg, GLuint flags )
{
   fprintf(stderr, "%s(%x): %s%s%s%s%s%s\n",
	   msg,
	   (int)flags,
	   (flags & GAMMA_XYZW_BIT)      ? " xyzw," : "", 
	   (flags & GAMMA_RGBA_BIT)     ? " rgba," : "",
	   (flags & GAMMA_SPEC_BIT)     ? " spec," : "",
	   (flags & GAMMA_FOG_BIT)      ? " fog," : "",
	   (flags & GAMMA_TEX0_BIT)     ? " tex-0," : "",
	   (flags & GAMMA_TEX1_BIT)     ? " tex-1," : "");
}



void gammaCheckTexSizes( GLcontext *ctx )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT( ctx );

   if (!setup_tab[gmesa->setupindex].check_tex_sizes(ctx)) {
      /* Invalidate stored verts
       */
      gmesa->SetupNewInputs = ~0;
      gmesa->setupindex |= GAMMA_PTEX_BIT;

      if (!gmesa->Fallback && 
	  !(ctx->_TriangleCaps & (DD_TRI_LIGHT_TWOSIDE|DD_TRI_UNFILLED))) {
	 ctx->Driver.RenderInterp = setup_tab[gmesa->setupindex].interp;
	 ctx->Driver.RenderCopyPV = setup_tab[gmesa->setupindex].copy_pv;
      }
   }
}

void gammaBuildVertices( GLcontext *ctx, 
			 GLuint start, 
			 GLuint count,
			 GLuint newinputs )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT( ctx );
   GLubyte *v = ((GLubyte *)gmesa->verts + (start<<gmesa->vertex_stride_shift));
   GLuint stride = 1<<gmesa->vertex_stride_shift;

   newinputs |= gmesa->SetupNewInputs;
   gmesa->SetupNewInputs = 0;

   if (!newinputs)
      return;

   if (newinputs & VERT_CLIP) {
      setup_tab[gmesa->setupindex].emit( ctx, start, count, v, stride );   
   } else {
      GLuint ind = 0;

      if (newinputs & VERT_RGBA)
	 ind |= GAMMA_RGBA_BIT;
      
      if (newinputs & VERT_TEX0) 
	 ind |= GAMMA_TEX0_BIT;

      if (gmesa->setupindex & GAMMA_PTEX_BIT)
	 ind = ~0;

      ind &= gmesa->setupindex;

      if (ind) {
	 setup_tab[ind].emit( ctx, start, count, v, stride );   
      }
   }
}

void gammaChooseVertexState( GLcontext *ctx )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT( ctx );
   GLuint ind = GAMMA_XYZW_BIT|GAMMA_RGBA_BIT;

   if (ctx->Texture._ReallyEnabled) 
      ind |= GAMMA_TEX0_BIT;

   gmesa->setupindex = ind;

   if (ctx->_TriangleCaps & (DD_TRI_LIGHT_TWOSIDE|DD_TRI_UNFILLED)) {
      ctx->Driver.RenderInterp = _swsetup_RenderInterp;
      ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   } else {
      ctx->Driver.RenderInterp = setup_tab[ind].interp;
      ctx->Driver.RenderCopyPV = setup_tab[ind].copy_pv;
   }
}


void gammaInitVB( GLcontext *ctx )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
   GLuint size = TNL_CONTEXT(ctx)->vb.Size;

   gmesa->verts = (char *)ALIGN_MALLOC(size * 4 * 16, 32);

   {
      static int firsttime = 1;
      if (firsttime) {
	 init_setup_tab();
	 firsttime = 0;
      }
   }
}


void gammaFreeVB( GLcontext *ctx )
{
   gammaContextPtr gmesa = GAMMA_CONTEXT(ctx);
   if (gmesa->verts) {
      ALIGN_FREE(gmesa->verts);
      gmesa->verts = 0;
   }
}
