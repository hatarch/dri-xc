/* $Id$ */

/*
 * Mesa 3-D graphics library
 * Version:  3.5
 *
 * Copyright (C) 1999-2001  Brian Paul   All Rights Reserved.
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
 * Original authors:
 *    Keith Whitwell <keithw@valinux.com>
 *
 * Adapted to Mach64 by:
 *    José Fonseca <j_r_fonseca@yahoo.co.uk>
 */


/* DO_XYZW:  Emit xyz and maybe w coordinates.
 * DO_RGBA:  Emit color.
 * DO_SPEC:  Emit specular color.
 * DO_FOG:   Emit fog coordinate in specular alpha.
 * DO_TEX0:  Emit tex0 u,v coordinates.
 * DO_TEX1:  Emit tex1 u,v coordinates.
 * DO_PTEX:  Emit tex0,1 q coordinates where possible.
 *
 * Additionally, this template assumes it is emitting *transformed*
 * vertices; the modifications to emit untransformed vertices (ie. to
 * t&l hardware) are probably too great to cooexist with the code
 * already in this file.
 */

#define VIEWPORT_X(dst,x) dst =   (GLint) ((s[0]  * x + s[12]) * 4.0)
#define VIEWPORT_Y(dst,y) dst =   (GLint) ((s[5]  * y + s[13]) * 4.0)
#define VIEWPORT_Z(dst,z) dst = (((GLuint) (s[10] * z + s[14])) << 15)

#ifndef LOCALVARS
#define LOCALVARS
#endif

static void TAG(emit)( GLcontext *ctx,
		       GLuint start, GLuint end,
		       void *dest,
		       GLuint stride )
{
   LOCALVARS
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
#if DO_TEX1
   GLfloat (*tc1)[4];
   GLuint tc1_stride;
#if DO_PTEX
   GLuint tc1_size;
#endif
#endif
#if DO_TEX0
   GLfloat (*tc0)[4];
   GLuint tc0_stride;
#if DO_PTEX
   GLuint tc0_size;
#endif
#endif
#if DO_SPEC
   GLubyte (*spec)[4];
   GLuint spec_stride;
#endif
#if DO_FOG
   GLfloat *fog;
   GLuint fog_stride;
#endif
#if DO_RGBA
   GLubyte (*col)[4];
   GLuint col_stride;
#endif
   GLfloat (*coord)[4];
   GLuint coord_stride;
   VERTEX *v = (VERTEX *)dest;
   const GLfloat *s = GET_VIEWPORT_MAT();
   const GLubyte *mask = VB->ClipMask;
   int i;

   (void)s;

/*     fprintf(stderr, "%s(big) importable %d %d..%d\n",  */
/*  	   __FUNCTION__, VB->importable_data, start, end); */

#if DO_TEX1
   {
      const GLuint t1 = GET_TEXSOURCE(1);
      tc1 = VB->TexCoordPtr[t1]->data;
      tc1_stride = VB->TexCoordPtr[t1]->stride;
#if DO_PTEX
      tc1_size = VB->TexCoordPtr[t1]->size;
#endif
   }
#endif

#if DO_TEX0
   {
      const GLuint t0 = GET_TEXSOURCE(0);
      tc0 = VB->TexCoordPtr[t0]->data;
      tc0_stride = VB->TexCoordPtr[t0]->stride;
#if DO_PTEX
      tc0_size = VB->TexCoordPtr[t0]->size;
#endif
   }
#endif

#if DO_SPEC
   if (VB->SecondaryColorPtr[0]->Type != GL_UNSIGNED_BYTE)
      IMPORT_FLOAT_SPEC_COLORS( ctx );
   spec = (GLubyte (*)[4])VB->SecondaryColorPtr[0]->Ptr;
   spec_stride = VB->SecondaryColorPtr[0]->StrideB;
#endif

#if DO_FOG
   fog = VB->FogCoordPtr->data;
   fog_stride = VB->FogCoordPtr->stride;
#endif

#if DO_RGBA
   if (VB->ColorPtr[0]->Type != GL_UNSIGNED_BYTE)
      IMPORT_FLOAT_COLORS( ctx );
   col = (GLubyte (*)[4])VB->ColorPtr[0]->Ptr;
   col_stride = VB->ColorPtr[0]->StrideB;
#endif

   coord = VB->ProjectedClipPtr->data;
   coord_stride = VB->ProjectedClipPtr->stride;

   if (VB->importable_data) {
      /* May have nonstandard strides:
       */
      if (start) {
#if DO_TEX1
	 tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 + start * tc1_stride);
#endif
#if DO_TEX0
	 tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 + start * tc0_stride);
#endif
#if DO_SPEC
	 STRIDE_4UB(spec, start * spec_stride);
#endif
#if DO_FOG
	 STRIDE_F(fog, start * fog_stride);
#endif
#if DO_RGBA
	 STRIDE_4UB(col, start * col_stride);
#endif
	 coord =  (GLfloat (*)[4])((GLubyte *)coord + start * coord_stride);
      }

      for (i=start; i < end; i++, v = (VERTEX *)((GLubyte *)v + stride)) {
	 VERTEX *p = v;
#if DO_TEX1 || DO_TEX0
	 GLfloat w;
	 if (mask[i] == 0) {
	    /* unclipped */
	    w = coord[0][3];
	 } else {
	    /* clipped */
	    w = 1.0;
	 }
#endif
	 
#if DO_TEX1
#if DO_PTEX
	 if (tc1_size == 4) {
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc1[0][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = w*tc1[0][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w*tc1[0][3];			/* VERTEX_?_SECONDARY_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    float rhw = 1.0 / tc1[0][3];
	    (*p++).f = rhw*tc1[0][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = rhw*tc1[0][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w*tc1[0][3];			/* VERTEX_?_SECONDARY_W */	
#endif /* !MACH64_PREMULT_TEXCOORDS */
	 } else {
#endif /* DO_PTEX */
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc1[0][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = w*tc1[0][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w;				/* VERTEX_?_SECONDARY_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    (*p++).f = tc1[0][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = tc1[0][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w;				/* VERTEX_?_SECONDARY_W */
#endif /* !MACH64_PREMULT_TEXCOORDS */
#if DO_PTEX
	 }
#endif /* DO_PTEX */
	 tc1 =  (GLfloat (*)[4])((GLubyte *)tc1 +  tc1_stride);
#endif /* DO_TEX1 */
	    
#if DO_TEX0
#if DO_PTEX
	 if (tc0_size == 4) {
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc0[0][0];			/* VERTEX_?_S */
	    (*p++).f = w*tc0[0][1];			/* VERTEX_?_T */
	    (*p++).f = w*tc0[0][3];			/* VERTEX_?_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    float rhw = 1.0 / tc0[0][3];
	    (*p++).f = rhw*tc0[0][0];			/* VERTEX_?_S */
	    (*p++).f = rhw*tc0[0][1];			/* VERTEX_?_T */
	    (*p++).f = w*tc0[0][3];			/* VERTEX_?_W */	
#endif /* !MACH64_PREMULT_TEXCOORDS */
	 } else {
#endif /* DO_PTEX */
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc0[0][0];			/* VERTEX_?_S */
	    (*p++).f = w*tc0[0][1];			/* VERTEX_?_T */
	    (*p++).f = w;				/* VERTEX_?_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    (*p++).f = tc0[0][0];			/* VERTEX_?_S */
	    (*p++).f = tc0[0][1];			/* VERTEX_?_T */
	    (*p++).f = w;				/* VERTEX_?_W */
#endif /* !MACH64_PREMULT_TEXCOORDS */
#if DO_PTEX
	 }
#endif /* DO_PTEX */
	 tc0 =  (GLfloat (*)[4])((GLubyte *)tc0 +  tc0_stride);
#elif DO_TEX1
	 p += 3;
#endif

#if DO_SPEC
	 p->ub4[0] = spec[0][2];			/* VERTEX_?_SPEC_B */
	 p->ub4[1] = spec[0][1];			/* VERTEX_?_SPEC_G */
	 p->ub4[2] = spec[0][0];			/* VERTEX_?_SPEC_R */
	 STRIDE_4UB(spec, spec_stride);
#endif
#if DO_FOG
	 p->ub4[3] = fog[0] * 255.0;			/* VERTEX_?_SPEC_A */
	 STRIDE_F(fog, fog_stride);
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG
	 p++;
#endif
	    
#if DO_XYZW
	 if (mask[i] == 0) {
	    /* unclipped */
	    VIEWPORT_Z(p->ui, coord[0][2]);		/* VERTEX_?_Z */
	 }
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG || DO_RGBA || DO_XYZW
	 p++;
#endif

#if DO_RGBA
	 p->ub4[0] = col[0][2];				/* VERTEX_?_B */
	 p->ub4[1] = col[0][1];				/* VERTEX_?_G */
	 p->ub4[2] = col[0][0];				/* VERTEX_?_R */
	 p->ub4[3] = col[0][3];				/* VERTEX_?_A */
	 STRIDE_4UB(col, col_stride);
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG || DO_RGBA || DO_XYZW
	 p++;
#endif

#if DO_XYZW
	 if (mask[i] == 0) {
	    /* unclipped */
	    VIEWPORT_Y(p->us2[0], coord[0][1]);		/* VERTEX_?_Y */
	    VIEWPORT_X(p->us2[1], coord[0][0]);		/* VERTEX_?_X */
	    
	    if (MACH64_DEBUG & DEBUG_VERBOSE_PRIMS) {
	       fprintf( stderr, "%s: vert (importable) %d: %.2f %.2f %.2f %x\n",
			__FUNCTION__,
			i,
			p->us2[1]/4.0,
			p->us2[0]/4.0,
			(p - 2)->ui/65536.0,
			(p - 1)->ui );
	    }
	 }
	 coord =  (GLfloat (*)[4])((GLubyte *)coord +  coord_stride);
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG || DO_RGBA || DO_XYZW
	 p++;
#endif
	 assert( p == (VERTEX *)((GLuint *)v + mmesa->vertex_size));
      }
   }
   else {
      for (i=start; i < end; i++, v = (VERTEX *)((GLubyte *)v + stride)) {
	 VERTEX *p = v;
#if DO_TEX1 || DO_TEX0
	 GLfloat w;
	 if (mask[i] == 0) {
	    /* unclipped */
	    w = coord[i][3];
	 } else {
	    /* clipped */
	    w = 1.0;
	 }
#endif
	 
#if DO_TEX1
#if DO_PTEX
	 if (tc1_size == 4) {
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc1[i][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = w*tc1[i][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w*tc1[i][3];			/* VERTEX_?_SECONDARY_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    float rhw = 1.0 / tc1[i][3];
	    (*p++).f = rhw*tc1[i][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = rhw*tc1[i][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w*tc1[i][3];			/* VERTEX_?_SECONDARY_W */	
#endif /* !MACH64_PREMULT_TEXCOORDS */
	 } else {
#endif /* DO_PTEX */
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc1[i][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = w*tc1[i][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w;				/* VERTEX_?_SECONDARY_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    (*p++).f = tc1[i][0];			/* VERTEX_?_SECONDARY_S */
	    (*p++).f = tc1[i][1];			/* VERTEX_?_SECONDARY_T */
	    (*p++).f = w;				/* VERTEX_?_SECONDARY_W */
#endif /* !MACH64_PREMULT_TEXCOORDS */
#if DO_PTEX
	 }
#endif /* DO_PTEX */
#endif /* DO_TEX1 */
	    
#if DO_TEX0
#if DO_PTEX
	 if (tc0_size == 4) {
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc0[i][0];			/* VERTEX_?_S */
	    (*p++).f = w*tc0[i][1];			/* VERTEX_?_T */
	    (*p++).f = w*tc0[i][3];			/* VERTEX_?_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    float rhw = 1.0 / tc0[i][3];
	    (*p++).f = rhw*tc0[i][0];			/* VERTEX_?_S */
	    (*p++).f = rhw*tc0[i][1];			/* VERTEX_?_T */
	    (*p++).f = w*tc0[i][3];			/* VERTEX_?_W */	
#endif /* !MACH64_PREMULT_TEXCOORDS */
	 } else {
#endif /* DO_PTEX */
#ifdef MACH64_PREMULT_TEXCOORDS
	    (*p++).f = w*tc0[i][0];			/* VERTEX_?_S */
	    (*p++).f = w*tc0[i][1];			/* VERTEX_?_T */
	    (*p++).f = w;				/* VERTEX_?_W */
#else /* !MACH64_PREMULT_TEXCOORDS */
	    (*p++).f = tc0[i][0];			/* VERTEX_?_S */
	    (*p++).f = tc0[i][1];			/* VERTEX_?_T */
	    (*p++).f = w;				/* VERTEX_?_W */
#endif /* !MACH64_PREMULT_TEXCOORDS */
#if DO_PTEX
	 }
#endif /* DO_PTEX */
#elif DO_TEX1
	 p += 3;
#endif

#if DO_SPEC
	 p->ub4[0] = spec[i][2];			/* VERTEX_?_SPEC_B */
	 p->ub4[1] = spec[i][1];			/* VERTEX_?_SPEC_G */
	 p->ub4[2] = spec[i][0];			/* VERTEX_?_SPEC_R */
#endif
#if DO_FOG
	 p->ub4[3] = fog[0] * 255.0;			/* VERTEX_?_SPEC_A */
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG
	 p++;
#endif
	    
#if DO_XYZW
	 if (mask[i] == 0) {
	    /* unclipped */
	    VIEWPORT_Z(p->ui, coord[i][2]);		/* VERTEX_?_Z */
	 }
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG || DO_RGBA || DO_XYZW
	 p++;
#endif

#if DO_RGBA
	 p->ub4[0] = col[i][2];				/* VERTEX_?_B */
	 p->ub4[1] = col[i][1];				/* VERTEX_?_G */
	 p->ub4[2] = col[i][0];				/* VERTEX_?_R */
	 p->ub4[3] = col[i][3];				/* VERTEX_?_A */
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG || DO_RGBA || DO_XYZW
	 p++;
#endif

#if DO_XYZW
	 if (mask[i] == 0) {
	    /* unclipped */
	    VIEWPORT_Y(p->us2[0], coord[i][1]);		/* VERTEX_?_Y */
	    VIEWPORT_X(p->us2[1], coord[i][0]);		/* VERTEX_?_X */
	    
	    if (MACH64_DEBUG & DEBUG_VERBOSE_PRIMS) {
	       fprintf( stderr, "%s: vert %d: %.2f %.2f %.2f %x\n",
			__FUNCTION__,
			i,
			p->us2[1]/4.0,
			p->us2[0]/4.0,
			(p - 2)->ui/65536.0,
			(p - 1)->ui );
	    }
	 }
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG || DO_RGBA || DO_XYZW
	 p++;
#endif
	 assert( p == (VERTEX *)((GLuint *)v + mmesa->vertex_size));
      }
   }
}

#if DO_XYZW && DO_RGBA

static GLboolean TAG(check_tex_sizes)( GLcontext *ctx )
{
   LOCALVARS
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;

   /* Force 'missing' texcoords to something valid.
    */
   if (DO_TEX1 && VB->TexCoordPtr[0] == 0)
      VB->TexCoordPtr[0] = VB->TexCoordPtr[1];

   if (DO_PTEX)
      return GL_TRUE;

   /* No hardware support for projective texture.  Can fake it for
    * TEX0 only.
    */
   if ((DO_TEX1 && VB->TexCoordPtr[GET_TEXSOURCE(1)]->size == 4)) {
      PTEX_FALLBACK();
      return GL_FALSE;
   }

   if (DO_TEX0 && VB->TexCoordPtr[GET_TEXSOURCE(0)]->size == 4) {
      if (DO_TEX1) {
	 PTEX_FALLBACK();
      }
      return GL_FALSE;
   }

   return GL_TRUE;
}


static void TAG(interp)( GLcontext *ctx,
			 GLfloat t,
			 GLuint edst, GLuint eout, GLuint ein,
			 GLboolean force_boundary )
{
   LOCALVARS
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLubyte *ddverts = GET_VERTEX_STORE();
   GLuint shift = GET_VERTEX_STRIDE_SHIFT();
   const GLfloat *dstclip = VB->ClipPtr->data[edst];
   GLfloat w;
   const GLfloat *s = GET_VIEWPORT_MAT();

   VERTEX *dst = (VERTEX *)(ddverts + (edst << shift));
   VERTEX *in  = (VERTEX *)(ddverts + (ein << shift));
   VERTEX *out = (VERTEX *)(ddverts + (eout << shift));

   (void)s;

   w = (dstclip[3] == 0.0F) ? 1.0 : (1.0 / dstclip[3]);

#if DO_TEX1
   {
#if DO_PTEX
      GLfloat wout = VB->ProjectedClipPtr->data[eout][3];
      GLfloat win = VB->ProjectedClipPtr->data[ein][3];
      GLfloat qout = out[2].f / wout;
      GLfloat qin = in[2].f / win;
      GLfloat qdst, rqdst;

      INTERP_F( t, qdst, qout, qin );
      rqdst = 1.0 / qdst;
      
      INTERP_F( t, dst->f, out->f * qout, in->f * qin );
      dst->f *= rqdst;						/* VERTEX_?_SECONDARY_S */
      dst++; out++; in++;
      INTERP_F( t, dst->f, out->f * qout, in->f * qin );
      dst->f *= rqdst;						/* VERTEX_?_SECONDARY_S */
      dst++; out++; in++;
      
      dst->f = w*rqdst;						/* VERTEX_?_SECONDARY_W */
      dst++; out++; in++;
#else /* !DO_PTEX */
#ifdef MACH64_PREMULT_TEXCOORDS
      GLfloat qout = w / out[2].f;
      GLfloat qin = w / in[2].f;

      INTERP_F( t, dst->f, out->f * qout, in->f * qin );	/* VERTEX_?_SECONDARY_S */
      dst++; out++; in++;
      INTERP_F( t, dst->f, out->f * qout, in->f * qin );	/* VERTEX_?_SECONDARY_S */
      dst++; out++; in++;
#else /* !MACH64_PREMULT_TEXCOORDS */
      INTERP_F( t, dst->f, out->f, in->f );			/* VERTEX_?_SECONDARY_S */
      dst++; out++; in++;
      INTERP_F( t, dst->f, out->f, in->f );			/* VERTEX_?_SECONDARY_S */
      dst++; out++; in++;
#endif /* !MACH64_PREMULT_TEXCOORDS */
      dst->f = w;						/* VERTEX_?_SECONDARY_W */
      dst++; out++; in++;
#endif /* !DO_PTEX */
   }
#endif /* DO_TEX1 */

#if DO_TEX0
   {
#if DO_PTEX
      GLfloat wout = VB->ProjectedClipPtr->data[eout][3];
      GLfloat win = VB->ProjectedClipPtr->data[ein][3];
      GLfloat qout = out[2].f / wout;
      GLfloat qin = in[2].f / win;
      GLfloat qdst, rqdst;

      INTERP_F( t, qdst, qout, qin );
      rqdst = 1.0 / qdst;
      
      INTERP_F( t, dst->f, out->f * qout, in->f * qin );
      dst->f *= rqdst;						/* VERTEX_?_S */
      dst++; out++; in++;
      INTERP_F( t, dst->f, out->f * qout, in->f * qin );
      dst->f *= rqdst;						/* VERTEX_?_S */
      dst++; out++; in++;
      
      dst->f = w*rqdst;						/* VERTEX_?_W */
      dst++; out++; in++;
#else /* !DO_PTEX */
#ifdef MACH64_PREMULT_TEXCOORDS
      GLfloat qout = w / out[2].f;
      GLfloat qin = w / in[2].f;

      INTERP_F( t, dst->f, out->f * qout, in->f * qin );	/* VERTEX_?_S */
      dst++; out++; in++;
      INTERP_F( t, dst->f, out->f * qout, in->f * qin );	/* VERTEX_?_S */
      dst++; out++; in++;
#else /* !MACH64_PREMULT_TEXCOORDS */
      INTERP_F( t, dst->f, out->f, in->f );			/* VERTEX_?_S */
      dst++; out++; in++;
      INTERP_F( t, dst->f, out->f, in->f );			/* VERTEX_?_S */
      dst++; out++; in++;
#endif /* !MACH64_PREMULT_TEXCOORDS */
      dst->f = w;						/* VERTEX_?_W */
      dst++; out++; in++;
#endif /* !DO_PTEX */
   }
#endif /* DO_TEX0 */
   
#if DO_SPEC
   INTERP_UB( t, dst->ub4[0], out->ub4[0], in->ub4[0] );	/* VERTEX_?_SPEC_B */
   INTERP_UB( t, dst->ub4[1], out->ub4[1], in->ub4[1] );	/* VERTEX_?_SPEC_G */
   INTERP_UB( t, dst->ub4[2], out->ub4[2], in->ub4[2] );	/* VERTEX_?_SPEC_R */
#endif
#if DO_FOG
   INTERP_UB( t, dst->ub4[3], out->ub4[3], in->ub4[3] );	/* VERTEX_?_SPEC_A */
#endif
#if DO_TEX1 || DO_TEX0 || DO_SPEC || DO_FOG
   dst++; out++; in++;
#endif

   VIEWPORT_Z( dst->ui, dstclip[2] * w );			/* VERTEX_?_Z */
   dst++; out++; in++;
   
   INTERP_UB( t, dst->ub4[0], out->ub4[0], in->ub4[0] );	/* VERTEX_?_B */
   INTERP_UB( t, dst->ub4[1], out->ub4[1], in->ub4[1] );	/* VERTEX_?_G */
   INTERP_UB( t, dst->ub4[2], out->ub4[2], in->ub4[2] );	/* VERTEX_?_R */
   INTERP_UB( t, dst->ub4[3], out->ub4[3], in->ub4[3] );	/* VERTEX_?_A */
   dst++; /* out++; in++; */

   VIEWPORT_Y( dst->us2[0], dstclip[1] * w );			/* VERTEX_?_Y */
   VIEWPORT_X( dst->us2[1], dstclip[0] * w );			/* VERTEX_?_X */
   
   if (MACH64_DEBUG & DEBUG_VERBOSE_PRIMS) {
      fprintf( stderr, "%s: dst vert: %.2f %.2f %.2f %x\n",
	       __FUNCTION__,
	       dst->us2[1]/4.0,
	       dst->us2[0]/4.0,
	       (dst - 2)->ui/65536.0,
	       (dst - 1)->ui );
   }
}

#endif /* DO_RGBA && DO_XYZW */


static void TAG(copy_pv)( GLcontext *ctx, GLuint edst, GLuint esrc )
{
   LOCALVARS   
   GLubyte *verts = GET_VERTEX_STORE();
   GLuint shift = GET_VERTEX_STRIDE_SHIFT();
   GLuint *dst = (GLuint *)(verts + (edst << shift));
   GLuint *src = (GLuint *)(verts + (esrc << shift));

#if DO_TEX1
   dst[6] = src[6];			/* VERTEX_?_SPEC_ARGB */
   dst[8] = src[8];			/* VERTEX_?_ARGB */
#elif DO_TEX0
   dst[3] = src[3];			/* VERTEX_?_SPEC_ARGB */
   dst[5] = src[5];			/* VERTEX_?_ARGB */
#elif DO_SPEC || DO_FOG
   dst[0] = src[0];			/* VERTEX_?_SPEC_ARGB */
   dst[2] = src[2];			/* VERTEX_?_ARGB */
#else
   dst[1] = src[1];			/* VERTEX_?_ARGB */
#endif
}

static void TAG(init)( void )
{
   setup_tab[IND].emit = TAG(emit);

#if DO_XYZW && DO_RGBA
   setup_tab[IND].check_tex_sizes = TAG(check_tex_sizes);
   setup_tab[IND].interp = TAG(interp);
#endif

   setup_tab[IND].copy_pv = TAG(copy_pv);

#if DO_TEX1
   setup_tab[IND].vertex_format = TEX1_VERTEX_FORMAT;
   setup_tab[IND].vertex_size = 10;
   setup_tab[IND].vertex_stride_shift = 6;
#elif DO_TEX0
   setup_tab[IND].vertex_format = TEX0_VERTEX_FORMAT;
   setup_tab[IND].vertex_size = 7;
   setup_tab[IND].vertex_stride_shift = 5;
#elif DO_SPEC || DO_FOG
   setup_tab[IND].vertex_format = NOTEX_VERTEX_FORMAT;
   setup_tab[IND].vertex_size = 4;
   setup_tab[IND].vertex_stride_shift = 4;
#else
   setup_tab[IND].vertex_format = TINY_VERTEX_FORMAT;
   setup_tab[IND].vertex_size = 3;
   setup_tab[IND].vertex_stride_shift = 4;
#endif

   assert(setup_tab[IND].vertex_size * 4 <=
          1 << setup_tab[IND].vertex_stride_shift);
}


#undef IND
#undef TAG
