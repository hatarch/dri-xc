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

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_wgt0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_wgst0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|\
             RADEON_TEX1_BIT)
#define TAG(x) x##_wgst0t1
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
             RADEON_TEX1_BIT)
#define TAG(x) x##_wgft0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|\
             RADEON_TEX0_BIT)
#define TAG(x) x##_wgfst0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|\
             RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_wgfst0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_TEX0_BIT)
#define TAG(x) x##_t0
#include "radeon_vbtmp.h"

#define IND (RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_t0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_FOG_BIT)
#define TAG(x) x##_f
#include "radeon_vbtmp.h"

#define IND (RADEON_FOG_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_ft0
#include "radeon_vbtmp.h"

#define IND (RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_ft0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT)
#define TAG(x) x##_g
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_SPEC_BIT)
#define TAG(x) x##_gs
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_gt0
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_gt0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_gst0
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_gst0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_FOG_BIT)
#define TAG(x) x##_gf
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT)
#define TAG(x) x##_gfs
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_gft0
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_gft0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_gfst0
#include "radeon_vbtmp.h"

#define IND (RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|\
             RADEON_TEX1_BIT)
#define TAG(x) x##_gfst0t1
#include "radeon_vbtmp.h"


static void init_setup_tab( void )
{
   init_wg();
   init_wgs();
   init_wgt0();
   init_wgt0t1();
   init_wgst0();
   init_wgst0t1();
   init_wgf();
   init_wgfs();
   init_wgft0();
   init_wgft0t1();
   init_wgfst0();
   init_wgfst0t1();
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


static void radeonBuildProjVerts( GLcontext *ctx, GLuint start, GLuint count,
				  GLuint newinputs )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLubyte *v = ((GLubyte *)rmesa->verts + (start<<rmesa->vertex_stride_shift));
   GLuint stride = 1<<rmesa->vertex_stride_shift;

   if (newinputs & VERT_CLIP) {
      setup_tab[rmesa->SetupIndex].emit( ctx, start, count, v, stride );   
   } else {
      GLuint ind = ~rmesa->SetupDone;

      if (newinputs & VERT_RGBA)
	 ind |= RADEON_RGBA_BIT;
      
      if (newinputs & VERT_SPEC_RGB)
	 ind |= RADEON_SPEC_BIT;

      if (newinputs & VERT_TEX0) 
	 ind |= RADEON_TEX0_BIT;

      if (newinputs & VERT_TEX1)
	 ind |= RADEON_TEX1_BIT;

      if (newinputs & VERT_FOG_COORD)
	 ind |= RADEON_FOG_BIT;

      ind &= rmesa->SetupIndex;
      if (ind) {
	 setup_tab[ind].emit( ctx, start, count, v, stride );   
      }
   }

   rmesa->SetupDone = rmesa->SetupIndex;
}

static void radeonPVNoop( GLcontext *ctx )
{
   (void) ctx;
}

void radeonValidateBuildProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				  GLuint newinputs )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLuint ind = (RADEON_XYZW_BIT | RADEON_RGBA_BIT);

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
      ctx->Driver.RenderInterp = _swsetup_RenderInterp;
      ctx->Driver.RenderCopyPV = _swsetup_RenderCopyPV;
      ctx->Driver.RenderProjectInterpVerts = _swsetup_RenderProjectInterpVerts;
   } else {
      ctx->Driver.RenderInterp = setup_tab[ind].interp;
      ctx->Driver.RenderCopyPV = setup_tab[ind].copy_pv;
      ctx->Driver.RenderProjectInterpVerts = radeonPVNoop;
   }

   if (setup_tab[ind].vc_format != rmesa->vc_format) {
      FLUSH_BATCH(rmesa);
      rmesa->dirty |= RADEON_UPLOAD_VERTFMT;
      rmesa->vc_format = setup_tab[ind].vc_format;
      rmesa->vertsize = setup_tab[ind].vertsize;
      rmesa->vertex_stride_shift = setup_tab[ind].vertex_stride_shift;
   }

   if (count)
      ctx->Driver.BuildProjectedVertices( ctx, start, count, newinputs );
}



void radeon_emit_contiguous_verts( GLcontext *ctx,
				 GLuint start,
				 GLuint count )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint vertsize = rmesa->vertsize;
   CARD32 *dest = radeonAllocVerticesInline( rmesa, (count-start)*vertsize);
   setup_tab[rmesa->SetupIndex].emit( ctx, start, count, dest, vertsize * 4);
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
