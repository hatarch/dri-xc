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
 
#include "glheader.h"
#include "mtypes.h"
#include "colormac.h"
#include "mem.h"
#include "mmath.h"
#include "macros.h"

#include "swrast_setup/swrast_setup.h"

#include "radeon_context.h"
#include "radeon_vb.h"
#include "radeon_ioctl.h"
#include "radeon_state.h"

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
} setup_tab[RADEON_MAX_SETUP];


static void copy_pv_rgba4_spec5( GLcontext *ctx, GLuint edst, GLuint esrc )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   GLuint shift = rmesa->vertex_stride_shift;
   radeonVertex *dst = (radeonVertex *)(radeonverts + (edst << shift));
   radeonVertex *src = (radeonVertex *)(radeonverts + (esrc << shift));
   dst->ui[4] = src->ui[4];
   dst->ui[5] = src->ui[5];
}

static void copy_pv_rgba4( GLcontext *ctx, GLuint edst, GLuint esrc )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   GLuint shift = rmesa->vertex_stride_shift;
   radeonVertex *dst = (radeonVertex *)(radeonverts + (edst << shift));
   radeonVertex *src = (radeonVertex *)(radeonverts + (esrc << shift));
   dst->ui[4] = src->ui[4];
}

static void copy_pv_rgba3( GLcontext *ctx, GLuint edst, GLuint esrc )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLubyte *radeonverts = (GLubyte *)rmesa->verts;
   GLuint shift = rmesa->vertex_stride_shift;
   radeonVertex *dst = (radeonVertex *)(radeonverts + (edst << shift));
   radeonVertex *src = (radeonVertex *)(radeonverts + (esrc << shift));
   dst->ui[3] = src->ui[3];
}


#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT)
#define TAG(x) x##_wg
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT)
#define TAG(x) x##_wgs
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_wgt0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_PTEX_BIT)
#define TAG(x) x##_wgpt0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_wgt0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT|\
             RADEON_PTEX_BIT)
#define TAG(x) x##_wgpt0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_wgst0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|\
	     RADEON_PTEX_BIT)
#define TAG(x) x##_wgspt0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|\
             RADEON_TEX1_BIT)
#define TAG(x) x##_wgst0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|\
             RADEON_TEX1_BIT|RADEON_PTEX_BIT)
#define TAG(x) x##_wgspt0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT)
#define TAG(x) x##_wgf
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT)
#define TAG(x) x##_wgfs
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_wgft0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|\
	     RADEON_PTEX_BIT)
#define TAG(x) x##_wgfpt0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|\
             RADEON_TEX1_BIT)
#define TAG(x) x##_wgft0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|\
             RADEON_TEX1_BIT|RADEON_PTEX_BIT)
#define TAG(x) x##_wgfpt0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|\
	     RADEON_TEX0_BIT)
#define TAG(x) x##_wgfst0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|\
	     RADEON_TEX0_BIT|RADEON_PTEX_BIT)
#define TAG(x) x##_wgfspt0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|\
	     RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_wgfst0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|\
	     RADEON_TEX0_BIT|RADEON_TEX1_BIT|RADEON_PTEX_BIT)
#define TAG(x) x##_wgfspt0t1
#include "radeon_vbtmp.h"



static void init_setup_tab( void )
{
   init_wg();
   init_wgs();
   init_wgt0();
   init_wgpt0();
   init_wgt0t1();
   init_wgpt0t1();
   init_wgst0();
   init_wgspt0();
   init_wgst0t1();
   init_wgspt0t1();
   init_wgf();
   init_wgfs();
   init_wgft0();
   init_wgfpt0();
   init_wgft0t1();
   init_wgfpt0t1();
   init_wgfst0();
   init_wgfspt0();
   init_wgfst0t1();
   init_wgfspt0t1();
}




void radeonPrintSetupFlags(char *msg, GLuint flags )
{
   fprintf(stderr, "%s(%x): %s%s%s%s%s%s\n",
	   msg,
	   (int)flags,
	   (flags & RADEON_XYZW_BIT)      ? " xyzw," : "", 
	   (flags & RADEON_RGBA_BIT)     ? " rgba," : "",
	   (flags & RADEON_SPEC_BIT)     ? " spec," : "",
	   (flags & RADEON_FOG_BIT)      ? " fog," : "",
	   (flags & RADEON_TEX0_BIT)     ? " tex-0," : "",
	   (flags & RADEON_TEX1_BIT)     ? " tex-1," : "");
}


static void transition_to_proj_tex( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLuint ind = rmesa->SetupIndex |= (RADEON_PTEX_BIT|RADEON_RGBA_BIT);

   /* Radeon handles projective textures nicely; just have to change
    * up to the new vertex format.
    */
   if (setup_tab[ind].vc_format != rmesa->vc_format) {
      RADEON_STATECHANGE(rmesa, 0);
      rmesa->vc_format = setup_tab[ind].vc_format;
      rmesa->vertsize = setup_tab[ind].vertsize;
      rmesa->vertex_stride_shift = setup_tab[ind].vertex_stride_shift;
   }
}




static void radeonBuildProjVerts( GLcontext *ctx, GLuint start, GLuint count,
				  GLuint newinputs )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLubyte *v = ((GLubyte *)rmesa->verts + (start<<rmesa->vertex_stride_shift));
   GLuint stride = 1<<rmesa->vertex_stride_shift;

   newinputs |= rmesa->SetupNewInputs;
   rmesa->SetupNewInputs = 0;
   
   if (!newinputs)
      return;

   if (start == 0 && !setup_tab[rmesa->SetupIndex].check_tex_sizes(ctx))
      transition_to_proj_tex( ctx );
   
   /* No longer try to repair vertices.
    */
   setup_tab[rmesa->SetupIndex].emit( ctx, start, count, v, stride );   
}

void radeonValidateBuildProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				  GLuint newinputs )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLuint ind = (RADEON_XYZW_BIT | RADEON_RGBA_BIT);

/*     fprintf(stderr, "radeonValidateBuildProjVerts\n"); */

   if (ctx->_TriangleCaps & DD_SEPERATE_SPECULAR) 
      ind |= RADEON_SPEC_BIT;

   if (ctx->Fog.Enabled) 
      ind |= RADEON_FOG_BIT;
   
   if (ctx->Texture._ReallyEnabled & 0x0f0) 
      ind |= RADEON_TEX0_BIT|RADEON_TEX1_BIT;
   else if (ctx->Texture._ReallyEnabled & 0x00f) 
      ind |= RADEON_TEX0_BIT;

   rmesa->SetupIndex = ind;
   ctx->Driver.BuildProjectedVertices = radeonBuildProjVerts;

   if (ctx->_TriangleCaps & (DD_TRI_LIGHT_TWOSIDE|DD_TRI_UNFILLED)) {
      /* In these modes the hardware vertices don't contain all the
       * necessary information for interpolation (edgeflag,
       * back-colors).
       */
      ctx->Driver.RenderInterp = _swsetup_RenderInterp;
      ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
   } else {
      ctx->Driver.RenderInterp = setup_tab[ind].interp;
      ctx->Driver.RenderCopyPV = setup_tab[ind].copy_pv;
   }

   if (setup_tab[ind].vc_format != rmesa->vc_format) {
      RADEON_STATECHANGE(rmesa, 0);
      rmesa->vc_format = setup_tab[ind].vc_format;
      rmesa->vertsize = setup_tab[ind].vertsize;
      rmesa->vertex_stride_shift = setup_tab[ind].vertex_stride_shift;
   }

   if (count)
      ctx->Driver.BuildProjectedVertices( ctx, start, count, newinputs );

/*     fprintf(stderr, "radeonValidateBuildProjVerts: %d\n", rmesa->SetupIndex); */
}



void radeon_emit_contiguous_verts( GLcontext *ctx, GLuint start, GLuint count )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint vertsize = rmesa->vertsize * 4;
   CARD32 *dest = radeonAllocDmaLow( rmesa, (count-start)*vertsize, __FUNCTION__);
   rmesa->num_verts += count - start;
   setup_tab[rmesa->SetupIndex].emit( ctx, start, count, dest, vertsize );
}


void radeon_emit_indexed_verts( GLcontext *ctx, GLuint start, GLuint count )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint vertsize = rmesa->vertsize * 4;
   GLuint bufsz = (count-start) * vertsize;
   CARD32 *dest;

   rmesa->vertex_low = (rmesa->vertex_low + 63) & ~63; /* alignment */
   rmesa->vertex_last_prim = rmesa->vertex_low;

   dest = radeonAllocDmaLow( rmesa, bufsz, __FUNCTION__);
   setup_tab[rmesa->SetupIndex].emit( ctx, start, count, dest, vertsize );
   
   rmesa->retained_buffer = rmesa->vertex_buffer;
   rmesa->vb_offset = (rmesa->vertex_buffer->idx * RADEON_BUFFER_SIZE + 
		       rmesa->vertex_low - bufsz);

   rmesa->vertex_low = (rmesa->vertex_low + 0x7) & ~0x7;  /* alignment */
   rmesa->vertex_last_prim = rmesa->vertex_low;


/*     fprintf(stderr, "radeon_emit_indexed_verts rbuf %d offset %x vbuf %d\n", */
/*  	   rmesa->retained_buffer->idx,  */
/*  	   rmesa->vb_offset, */
/*  	   rmesa->vertex_buffer->idx); */
}
				   

void radeonInitVB( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint size = TNL_CONTEXT(ctx)->vb.Size;

   rmesa->verts = (radeonVertex *)ALIGN_MALLOC(size * sizeof(radeonVertex), 32);

   {
      static int firsttime = 1;
      if (firsttime) {
	 init_setup_tab();
	 firsttime = 0;
      }
   }
}


void radeonFreeVB( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   if (rmesa->verts) {
      ALIGN_FREE(rmesa->verts);
      rmesa->verts = 0;
   }
}
