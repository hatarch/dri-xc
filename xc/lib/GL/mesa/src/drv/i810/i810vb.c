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

#include "swrast_setup/swrast_setup.h"

#include "i810context.h"
#include "i810vb.h"
#include "i810ioctl.h"




#define IND (I810_WIN_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wt0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wt0t1
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_FOG_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wft0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wft0t1
#include "i810vbtmp.h"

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

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wgst0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wgst0t1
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

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT)
#define TAG(x) x##_wgfst0
#include "i810vbtmp.h"

#define IND (I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT)
#define TAG(x) x##_wgfst0t1
#include "i810vbtmp.h"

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


static void build_pverts_invalid( GLcontext *ctx, GLuint start, GLuint end,
				  void *dest, GLuint stride )
{
  fprintf(stderr, "i810RasterSetup(): invalid setup function\n");
  (void) (ctx && start && end && dest && stride);
}

static void (*setup_tab[I810_MAX_SETUP])( GLcontext *, 
					  GLuint, GLuint,
					  void *, GLuint );

static void init_setup_tab( void )
{
   int i;

   for (i = 0 ; i < Elements(setup_tab) ; i++)
      setup_tab[i] = build_pverts_invalid;
   
   /* Functions to build vert's from scratch */
   setup_tab[I810_WIN_BIT|I810_TEX0_BIT] = build_pverts_wt0;
   setup_tab[I810_WIN_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_wt0t1;
   setup_tab[I810_WIN_BIT|I810_FOG_BIT|I810_TEX0_BIT] = build_pverts_wft0;
   setup_tab[I810_WIN_BIT|I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_wft0t1;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT] = build_pverts_wg;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT] = build_pverts_wgs;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_TEX0_BIT] = build_pverts_wgt0;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_wgt0t1;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT] = build_pverts_wgst0;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_wgst0t1;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT] = build_pverts_wgf;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT] = build_pverts_wgfs;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT] = build_pverts_wgft0;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_wgft0t1;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT] = build_pverts_wgfst0;
   setup_tab[I810_WIN_BIT|I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_wgfst0t1;

   /* Repair functions */
   setup_tab[I810_TEX0_BIT] = build_pverts_t0;
   setup_tab[I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_t0t1;
   setup_tab[I810_FOG_BIT] = build_pverts_f;
   setup_tab[I810_FOG_BIT|I810_TEX0_BIT] = build_pverts_ft0;
   setup_tab[I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_ft0t1;
   setup_tab[I810_RGBA_BIT] = build_pverts_g;
   setup_tab[I810_RGBA_BIT|I810_SPEC_BIT] = build_pverts_gs;
   setup_tab[I810_RGBA_BIT|I810_TEX0_BIT] = build_pverts_gt0;
   setup_tab[I810_RGBA_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_gt0t1;
   setup_tab[I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT] = build_pverts_gst0;
   setup_tab[I810_RGBA_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_gst0t1;
   setup_tab[I810_RGBA_BIT|I810_FOG_BIT] = build_pverts_gf;
   setup_tab[I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT] = build_pverts_gfs;
   setup_tab[I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT] = build_pverts_gft0;
   setup_tab[I810_RGBA_BIT|I810_FOG_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_gft0t1;
   setup_tab[I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT] = build_pverts_gfst0;
   setup_tab[I810_RGBA_BIT|I810_FOG_BIT|I810_SPEC_BIT|I810_TEX0_BIT|I810_TEX1_BIT] = build_pverts_gfst0t1;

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


static void i810BuildProjVerts( GLcontext *ctx, GLuint start, GLuint count,
				GLuint newinputs )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
/*     TNLcontext *tnl = TNL_CONTEXT(ctx); */
/*     struct vertex_buffer *VB = &tnl->vb; */

/*     if (VB->importable_data) */
/*        VB->import_data( ctx, VB->importable_data & newinputs, VEC_BAD_STRIDE); */

   GLubyte *v = ((GLubyte *)imesa->verts + (start<<imesa->vertex_stride_shift));
   GLuint stride = 1<<imesa->vertex_stride_shift;

   if (newinputs & VERT_CLIP) {
      setup_tab[imesa->setupindex]( ctx, start, count, v, stride );   
   } else {
      GLuint ind = ~imesa->setupdone;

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
	 setup_tab[ind]( ctx, start, count, v, stride );   
      }
   }

   imesa->setupdone = imesa->setupindex;
}


static void build_tiny_pverts( GLcontext *ctx, GLuint start, GLuint end,
			       void *dest )
{
   i810ContextPtr imesa = I810_CONTEXT( ctx );
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte (*col)[4] = VB->ColorPtr[0]->data;
   GLuint col_stride = VB->ColorPtr[0]->stride;
   GLfloat (*proj)[4] = VB->ProjectedClipPtr->data; 
   GLuint proj_stride = VB->ProjectedClipPtr->stride;
   GLfloat *s = imesa->ViewportMatrix.m;
   GLfloat *v = (GLfloat *)dest;
   int i;

   if (VB->ClipOrMask == 0) {
      ASSERT( start == 0 );
      for (i=start; i < end; i++, v+=4) {
	 v[0]   = s[0]  * proj[0][0] + s[12];	
	 v[1]   = s[5]  * proj[0][1] + s[13];	
	 v[2]   = s[10] * proj[0][2] + s[14];	
	 proj =  (GLfloat (*)[4])((GLubyte *)proj +  proj_stride);
#if (defined(USE_X86_ASM) && 0)
	 __asm__ (
	    "movl (%%edx),%%eax   \n"
	    "bswap %%eax          \n"
	    "rorl $8,%%eax        \n"
	    "movl %%eax,12(%%edi) \n"
	    :
	    : "d" (col), "D" (v)
	    : "%eax" );
#else
	 {
	    GLubyte *b = (GLubyte *)&v[3];
	    b[0] = col[0][2];
	    b[1] = col[0][1];
	    b[2] = col[0][0];
	    b[3] = col[0][3];
	 }
#endif
	 STRIDE_4UB(col, col_stride);
      }
   }
   else {
      for (i=start; i < end; i++, v+=4) {
	 if (VB->ClipMask[i] == 0) {
	    v[0]   = s[0]  * proj[i][0] + s[12];	
	    v[1]   = s[5]  * proj[i][1] + s[13];	
	    v[2]   = s[10] * proj[i][2] + s[14];	
#if (defined(USE_X86_ASM) && 0)
	    __asm__ (
	       "movl (%%edx),%%eax   \n"
	       "bswap %%eax          \n"
	       "rorl $8,%%eax        \n"
	       "movl %%eax,12(%%edi) \n"
	       :
	       : "d" (col[i]), "D" (v)
	       : "%eax" );
#else
	    {
	       GLubyte *b = (GLubyte *)&v[3];
	       b[0] = col[i][2];
	       b[1] = col[i][1];
	       b[2] = col[i][0];
	       b[3] = col[i][3];
	    }
#endif
	 }
      }
   }
}


static void i810DDBuildTinyProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				     GLuint newinputs )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   GLubyte *dest = ((GLubyte *)imesa->verts + (start<<4));
   build_tiny_pverts( ctx, start, count, dest );
   (void) newinputs;
}


void i810ValidateBuildProjVerts(GLcontext *ctx, GLuint start, GLuint count,
				GLuint newinputs )
{
  i810ContextPtr imesa = I810_CONTEXT( ctx );
  
  if (imesa->Fallback) 
     ctx->Driver.BuildProjectedVertices = _swsetup_BuildProjectedVertices;
  else {
     GLuint ind = (I810_WIN_BIT | I810_RGBA_BIT);
     imesa->Setup[I810_CTXREG_VF] = I810_VFMT_TINY;
     imesa->vertsize = 4;
     imesa->vertex_stride_shift = 4; /* 1<<4==16 bytes/4dwords */
     
     /* Triangle func only works with fullsized vertices:
      */
     if (ctx->_TriangleCaps & DD_TRI_LIGHT_TWOSIDE) {
	imesa->Setup[I810_CTXREG_VF] = I810_VFMT_NOTEX;
	imesa->vertsize = 6;
	imesa->vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
     }

     if (ctx->_TriangleCaps & DD_SEPERATE_SPECULAR) {
	ind |= I810_SPEC_BIT;
	imesa->Setup[I810_CTXREG_VF] = I810_VFMT_NOTEX;
	imesa->vertsize = 6;
	imesa->vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
     }

     if (ctx->Fog.Enabled) {
	ind |= I810_FOG_BIT;
	imesa->Setup[I810_CTXREG_VF] = I810_VFMT_NOTEX;
	imesa->vertsize = 6;
	imesa->vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
     }

     if (ctx->Texture._ReallyEnabled & 0xf) {
	ind |= I810_TEX0_BIT;
	imesa->Setup[I810_CTXREG_VF] = I810_VFMT_T0;
	imesa->vertsize = 8;
	imesa->vertex_stride_shift = 5; /* 1<<5==32 bytes/8dwords */
     }
  
     if (ctx->Texture._ReallyEnabled & 0xf0) {
	ind |= I810_TEX1_BIT;
	imesa->Setup[I810_CTXREG_VF] = I810_VFMT_T0T1;
	imesa->vertsize = 10;
	imesa->vertex_stride_shift = 6; /* 1<<5==64 bytes/16dwords */
     }

     imesa->setupindex = ind;
     if (imesa->vertsize == 4)
	ctx->Driver.BuildProjectedVertices = i810DDBuildTinyProjVerts;
     else
	ctx->Driver.BuildProjectedVertices = i810BuildProjVerts;
  }

  if (count)
     ctx->Driver.BuildProjectedVertices( ctx, start, count, newinputs );
}



void i810_emit_contiguous_verts( GLcontext *ctx,
				 GLuint start,
				 GLuint count )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);

   if (imesa->vertsize == 4) {
      GLuint *dest = i810AllocDwordsInline( imesa, (count-start) * 4);
      build_tiny_pverts( ctx, start, count, dest );
   }
   else {
      GLuint vertsize = imesa->vertsize;
      GLuint *dest = i810AllocDwordsInline( imesa, (count-start) * vertsize);
      setup_tab[imesa->setupindex]( ctx, start, count, dest, vertsize * 4);
   }
}
				   


void i810DDInitVB( GLcontext *ctx )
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


void i810DDFreeVB( GLcontext *ctx )
{
   i810ContextPtr imesa = I810_CONTEXT(ctx);
   if (imesa->verts) {
      ALIGN_FREE(imesa->verts);
      imesa->verts = 0;
   }
}
