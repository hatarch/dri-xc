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
#include "mem.h"
#include "macros.h"

#include "swrast_setup/swrast_setup.h"

#include "radeon_context.h"
#include "radeon_vb.h"
#include "radeon_ioctl.h"




#define IND (RADEON_XYZW_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_wt0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_wt0t1
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_wft0
#include "radeon_vbtmp.h"

#define IND (RADEON_XYZW_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_wft0t1
#include "radeon_vbtmp.h"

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


static void build_pverts_invalid( GLcontext *ctx, GLuint start, GLuint end,
				  void *dest, GLuint stride )
{
  fprintf(stderr, "radeonRasterSetup(): invalid setup function\n");
  (void) (ctx && start && end && dest && stride);
}

static void (*setup_tab[RADEON_MAX_SETUP])( GLcontext *, 
					    GLuint, GLuint,
					    void *, GLuint );

static void init_setup_tab( void )
{
   int i;

   for (i = 0 ; i < Elements(setup_tab) ; i++)
      setup_tab[i] = build_pverts_invalid;
   
   /* Functions to build vert's from scratch */
   setup_tab[RADEON_XYZW_BIT|RADEON_TEX0_BIT] = pv_wt0;
   setup_tab[RADEON_XYZW_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = pv_wt0t1;
   setup_tab[RADEON_XYZW_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT] = pv_wft0;
   setup_tab[RADEON_XYZW_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|
	    RADEON_TEX1_BIT] = pv_wft0t1;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT] = pv_wg;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT] = pv_wgs;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT] = pv_wgt0;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT|
	    RADEON_TEX1_BIT] = pv_wgt0t1;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|
	    RADEON_TEX0_BIT] = pv_wgst0;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|
	    RADEON_TEX0_BIT|RADEON_TEX1_BIT] = pv_wgst0t1;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT] = pv_wgf;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|
	    RADEON_SPEC_BIT] = pv_wgfs;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|
	    RADEON_TEX0_BIT] = pv_wgft0;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|
	    RADEON_TEX1_BIT] = pv_wgft0t1;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|
	    RADEON_TEX0_BIT] = pv_wgfst0;
   setup_tab[RADEON_XYZW_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|
	    RADEON_TEX0_BIT|RADEON_TEX1_BIT] = pv_wgfst0t1;

   /* Repair functions */
   setup_tab[RADEON_TEX0_BIT] = pv_t0;
   setup_tab[RADEON_TEX0_BIT|RADEON_TEX1_BIT] = pv_t0t1;
   setup_tab[RADEON_FOG_BIT] = pv_f;
   setup_tab[RADEON_FOG_BIT|RADEON_TEX0_BIT] = pv_ft0;
   setup_tab[RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = pv_ft0t1;
   setup_tab[RADEON_RGBA_BIT] = pv_g;
   setup_tab[RADEON_RGBA_BIT|RADEON_SPEC_BIT] = pv_gs;
   setup_tab[RADEON_RGBA_BIT|RADEON_TEX0_BIT] = pv_gt0;
   setup_tab[RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = pv_gt0t1;
   setup_tab[RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT] = pv_gst0;
   setup_tab[RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|
	    RADEON_TEX1_BIT] = pv_gst0t1;
   setup_tab[RADEON_RGBA_BIT|RADEON_FOG_BIT] = pv_gf;
   setup_tab[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT] = pv_gfs;
   setup_tab[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT] = pv_gft0;
   setup_tab[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|
	    RADEON_TEX1_BIT] = pv_gft0t1;
   setup_tab[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|
	    RADEON_TEX0_BIT] = pv_gfst0;
   setup_tab[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|
	    RADEON_TEX1_BIT] = pv_gfst0t1;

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
      setup_tab[rmesa->SetupIndex]( ctx, start, count, v, stride );   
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
	 setup_tab[ind]( ctx, start, count, v, stride );   
      }
   }

   rmesa->SetupDone = rmesa->SetupIndex;
}


static void build_tiny_pverts( GLcontext *ctx, GLuint start, GLuint end,
			       void *dest )
{
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte (*col)[4] = VB->ColorPtr[0]->data;
   GLuint col_stride = VB->ColorPtr[0]->stride;
   GLfloat (*clip)[4] = VB->ProjectedClipPtr->data; 
   GLuint clip_stride = VB->ProjectedClipPtr->stride;
   GLfloat *v = (GLfloat *)dest;
   int i;

   if (VB->ClipOrMask == 0) {
      ASSERT( start == 0 );
      for (i=start; i < end; i++, v+=4) {
	 v[0]   = clip[0][0];	
	 v[1]   = clip[0][1];	
	 v[2]   = clip[0][2];	
	 *(GLuint *)&v[3] = *(GLuint *)col;
	 STRIDE_4UB( col, col_stride );
	 clip =  (GLfloat (*)[4])((GLubyte *)clip +  clip_stride);
      }
   }
   else {
      for (i=start; i < end; i++, v+=4) {
	 if (VB->ClipMask[i] == 0) {
	    v[0]   = clip[i][0];	
	    v[1]   = clip[i][1];	
	    v[2]   = clip[i][2];	
	    *(GLuint *)&v[3] = *(GLuint *)&col[i];
	 }
      }
   }
}


static void radeonBuildTinyProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				     GLuint newinputs )
{
   if (newinputs) {
      radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
      GLubyte *dest = ((GLubyte *)rmesa->verts + (start<<4));
      build_tiny_pverts( ctx, start, count, dest );
   }
}


void radeonValidateBuildProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				GLuint newinputs )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   GLuint ind = (RADEON_XYZW_BIT | RADEON_RGBA_BIT);

   GLuint vc_format = RADEON_TINY_VERTEX_FORMAT;
   GLuint vertsize = 4;
   GLuint vertex_stride_shift = 4; /* 1<<4==16 bytes/4dwords */
     
   /* The twoside triangle funcs only work with fullsized vertices.
    * Using unprojected vertices requires the w coord.
    */
   if (ctx->_TriangleCaps & (DD_TRI_LIGHT_TWOSIDE|DD_TRI_UNFILLED)) {
      vc_format = RADEON_NOTEX_VERTEX_FORMAT;
      vertsize = 6;
      vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
   }

   if (ctx->_TriangleCaps & DD_SEPERATE_SPECULAR) {
      ind |= RADEON_SPEC_BIT;
      vc_format = RADEON_NOTEX_VERTEX_FORMAT;
      vertsize = 6;
      vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
   }

   if (ctx->Fog.Enabled) {
      ind |= RADEON_FOG_BIT;
      vc_format = RADEON_NOTEX_VERTEX_FORMAT;
      vertsize = 6;
      vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
   }

#if 0
   if (ctx->Texture._ReallyEnabled & 0xf00) {
      ind |= RADEON_TEX0_BIT|RADEON_TEX1_BIT|RADEON_TEX2_BIT;
      vc_format = RADEON_TEX2_VERTEX_FORMAT;
      vertsize = 12;
      vertex_stride_shift = 6; /* 1<<6==64 bytes/16dwords */
   } 
#endif
   if (ctx->Texture._ReallyEnabled & 0x0f0) {
      ind |= RADEON_TEX0_BIT|RADEON_TEX1_BIT;
      vc_format = RADEON_TEX1_VERTEX_FORMAT;
      vertsize = 10;
      vertex_stride_shift = 6; /* 1<<6==64 bytes/16dwords */
   } 
   else if (ctx->Texture._ReallyEnabled & 0x00f) {
      ind |= RADEON_TEX0_BIT;
      vc_format = RADEON_TEX0_VERTEX_FORMAT;
      vertsize = 8;
      vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
   }

   if (vc_format != rmesa->vc_format) {
      FLUSH_BATCH(rmesa);
      rmesa->dirty |= RADEON_UPLOAD_VERTFMT;
      rmesa->vc_format = vc_format;
      rmesa->vertsize = vertsize;
      rmesa->vertex_stride_shift = vertex_stride_shift;
   }

   rmesa->SetupIndex = ind;
   if (rmesa->vertsize == 4)
      ctx->Driver.BuildProjectedVertices = radeonBuildTinyProjVerts;
   else
      ctx->Driver.BuildProjectedVertices = radeonBuildProjVerts;

   if (count)
      ctx->Driver.BuildProjectedVertices( ctx, start, count, newinputs );
}



void radeon_emit_contiguous_verts( GLcontext *ctx,
				 GLuint start,
				 GLuint count )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   if (rmesa->vertsize == 4) {
      CARD32 *dest = radeonAllocVerticesInline( rmesa, (count-start)*4);
      build_tiny_pverts( ctx, start, count, dest );
   }
   else {
      GLuint vertsize = rmesa->vertsize;
      CARD32 *dest = radeonAllocVerticesInline( rmesa, (count-start)*vertsize);
      setup_tab[rmesa->SetupIndex]( ctx, start, count, dest, vertsize * 4);
   }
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
