/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 Gareth Hughes
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * GARETH HUGHES BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */
/* $XFree86$ */

/*
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __MACH64_TRIS_H__
#define __MACH64_TRIS_H__

#ifdef GLX_DIRECT_RENDERING

#include "mach64_vb.h"

extern void mach64DDChooseRenderState( GLcontext *ctx );
extern void mach64DDTriangleFuncsInit( void );

#define MACH64_ANTIALIAS_BIT	0x00	/* Ignored for now */
#define MACH64_FLAT_BIT		0x01
#define MACH64_OFFSET_BIT	0x02
#define MACH64_TWOSIDE_BIT	0x04
#define MACH64_NODRAW_BIT	0x08
#define MACH64_FALLBACK_BIT	0x10
#define MACH64_MAX_TRIFUNC	0x20


static __inline void mach64_draw_triangle( mach64ContextPtr mmesa,
					   mach64Vertex *v0,
					   mach64Vertex *v1,
					   mach64Vertex *v2 )
{
   GLcontext *ctx = mmesa->glCtx;
   GLint vertsize = mmesa->vertsize;
#if 0
   CARD32 *vb = mach64AllocVerticesInline( mmesa, 3 );
#endif
   GLint j;
   GLfloat ooa;
   GLint xx[3], yy[3]; /* 2 fractional bits for hardware */

   xx[0] = (GLint)(v0->v.x * 4);
   yy[0] = (GLint)(v0->v.y * 4);

   xx[1] = (GLint)(v1->v.x * 4);
   yy[1] = (GLint)(v1->v.y * 4);

   xx[2] = (GLint)(v2->v.x * 4);
   yy[2] = (GLint)(v2->v.y * 4);

   ooa = 0.25 * 0.25 * ((xx[0] - xx[2]) * (yy[1] - yy[2]) -
			(yy[0] - yy[2]) * (xx[1] - xx[2]));
   if ( ooa * ctx->backface_sign < 0 ) {
      return;
   }
   ooa = 1.0 / ooa;

   LOCK_HARDWARE( mmesa );

   /* HACK!!!  This is evil shit...
    */
   if ( mmesa->dirty ) {
      mach64EmitHwStateLocked( mmesa );
   }
   if ( mmesa->sarea->dirty ) {
      mach64UploadHwStateLocked( mmesa );
   }

   MACH64_WRITE( MACH64_VERTEX_1_S, v0->ui[6] );
   MACH64_WRITE( MACH64_VERTEX_1_T, v0->ui[7] );
   MACH64_WRITE( MACH64_VERTEX_1_W, v0->ui[3] );
   MACH64_WRITE( MACH64_VERTEX_1_SPEC_ARGB, v0->ui[5] );
   MACH64_WRITE( MACH64_VERTEX_1_Z, ((GLint)(v0->v.z) << 16) );
   MACH64_WRITE( MACH64_VERTEX_1_ARGB, v0->ui[4] );
   MACH64_WRITE( MACH64_VERTEX_1_X_Y, (xx[0] << 16) | (yy[0] & 0xffff) );

   MACH64_WRITE( MACH64_VERTEX_2_S, v1->ui[6] );
   MACH64_WRITE( MACH64_VERTEX_2_T, v1->ui[7] );
   MACH64_WRITE( MACH64_VERTEX_2_W, v1->ui[3] );
   MACH64_WRITE( MACH64_VERTEX_2_SPEC_ARGB, v1->ui[5] );
   MACH64_WRITE( MACH64_VERTEX_2_Z, ((GLint)(v1->v.z) << 16) );
   MACH64_WRITE( MACH64_VERTEX_2_ARGB, v1->ui[4] );
   MACH64_WRITE( MACH64_VERTEX_2_X_Y, (xx[1] << 16) | (yy[1] & 0xffff) );

   MACH64_WRITE( MACH64_VERTEX_3_S, v2->ui[6] );
   MACH64_WRITE( MACH64_VERTEX_3_T, v2->ui[7] );
   MACH64_WRITE( MACH64_VERTEX_3_W, v2->ui[3] );
   MACH64_WRITE( MACH64_VERTEX_3_SPEC_ARGB, v2->ui[5] );
   MACH64_WRITE( MACH64_VERTEX_3_Z, ((GLint)(v2->v.z) << 16) );
   MACH64_WRITE( MACH64_VERTEX_3_ARGB, v2->ui[4] );
   MACH64_WRITE( MACH64_VERTEX_3_X_Y, (xx[2] << 16) | (yy[2] & 0xffff) );

   MACH64_WRITE( MACH64_ONE_OVER_AREA_UC, *(GLuint *)&ooa );

   UNLOCK_HARDWARE( mmesa );
}

static __inline void mach64_draw_quad( mach64ContextPtr mmesa,
				       mach64Vertex *v0,
				       mach64Vertex *v1,
				       mach64Vertex *v2,
				       mach64Vertex *v3 )
{
   GLcontext *ctx = mmesa->glCtx;
   GLint vertsize = mmesa->vertsize;
#if 0
   CARD32 *vb = mach64AllocVerticesInline( mmesa, 3 );
#endif
   GLint j;
   GLfloat ooa;
   GLint xx[3], yy[3]; /* 2 fractional bits for hardware */

   xx[0] = (GLint)(v0->v.x * 4);
   yy[0] = (GLint)(v0->v.y * 4);

   xx[1] = (GLint)(v1->v.x * 4);
   yy[1] = (GLint)(v1->v.y * 4);

   xx[2] = (GLint)(v3->v.x * 4);
   yy[2] = (GLint)(v3->v.y * 4);

   ooa = 0.25 * 0.25 * ((xx[0] - xx[2]) * (yy[1] - yy[2]) -
			(yy[0] - yy[2]) * (xx[1] - xx[2]));
   if ( ooa * ctx->backface_sign < 0 ) {
      return;
   }
   ooa = 1.0 / ooa;

   LOCK_HARDWARE( mmesa );

   /* HACK!!!  This is more evil shit...
    */
   if ( mmesa->dirty ) {
      mach64EmitHwStateLocked( mmesa );
   }
   if ( mmesa->sarea->dirty ) {
      mach64UploadHwStateLocked( mmesa );
   }

   MACH64_WRITE( MACH64_VERTEX_1_S, v0->ui[6] );
   MACH64_WRITE( MACH64_VERTEX_1_T, v0->ui[7] );
   MACH64_WRITE( MACH64_VERTEX_1_W, v0->ui[3] );
   MACH64_WRITE( MACH64_VERTEX_1_SPEC_ARGB, v0->ui[5] );
   MACH64_WRITE( MACH64_VERTEX_1_Z, ((GLint)(v0->v.z) << 16) );
   MACH64_WRITE( MACH64_VERTEX_1_ARGB, v0->ui[4] );
   MACH64_WRITE( MACH64_VERTEX_1_X_Y, (xx[0] << 16) | (yy[0] & 0xffff) );

   MACH64_WRITE( MACH64_VERTEX_2_S, v1->ui[6] );
   MACH64_WRITE( MACH64_VERTEX_2_T, v1->ui[7] );
   MACH64_WRITE( MACH64_VERTEX_2_W, v1->ui[3] );
   MACH64_WRITE( MACH64_VERTEX_2_SPEC_ARGB, v1->ui[5] );
   MACH64_WRITE( MACH64_VERTEX_2_Z, ((GLint)(v1->v.z) << 16) );
   MACH64_WRITE( MACH64_VERTEX_2_ARGB, v1->ui[4] );
   MACH64_WRITE( MACH64_VERTEX_2_X_Y, (xx[1] << 16) | (yy[1] & 0xffff) );

   MACH64_WRITE( MACH64_VERTEX_3_S, v3->ui[6] );
   MACH64_WRITE( MACH64_VERTEX_3_T, v3->ui[7] );
   MACH64_WRITE( MACH64_VERTEX_3_W, v3->ui[3] );
   MACH64_WRITE( MACH64_VERTEX_3_SPEC_ARGB, v3->ui[5] );
   MACH64_WRITE( MACH64_VERTEX_3_Z, ((GLint)(v3->v.z) << 16) );
   MACH64_WRITE( MACH64_VERTEX_3_ARGB, v3->ui[4] );
   MACH64_WRITE( MACH64_VERTEX_3_X_Y, (xx[2] << 16) | (yy[2] & 0xffff) );

   MACH64_WRITE( MACH64_ONE_OVER_AREA_UC, *(GLuint *)&ooa );

   xx[0] = (GLint)(v2->v.x * 4);
   yy[0] = (GLint)(v2->v.y * 4);

   ooa = 0.25 * 0.25 * ((xx[0] - xx[2]) * (yy[1] - yy[2]) -
			(yy[0] - yy[2]) * (xx[1] - xx[2]));
   ooa = 1.0 / ooa;

   MACH64_WRITE( MACH64_VERTEX_1_S, v2->ui[6] );
   MACH64_WRITE( MACH64_VERTEX_1_T, v2->ui[7] );
   MACH64_WRITE( MACH64_VERTEX_1_W, v2->ui[3] );
   MACH64_WRITE( MACH64_VERTEX_1_SPEC_ARGB, v2->ui[5] );
   MACH64_WRITE( MACH64_VERTEX_1_Z, ((GLint)(v2->v.z) << 16) );
   MACH64_WRITE( MACH64_VERTEX_1_ARGB, v2->ui[4] );
   MACH64_WRITE( MACH64_VERTEX_1_X_Y, (xx[0] << 16) | (yy[0] & 0xffff) );

   MACH64_WRITE( MACH64_ONE_OVER_AREA_UC, *(GLuint *)&ooa );

   UNLOCK_HARDWARE( mmesa );
}

static __inline void mach64_draw_line( mach64ContextPtr mmesa,
				       mach64Vertex *tmp0,
				       mach64Vertex *tmp1,
				       float width )
{

}

static __inline void mach64_draw_point( mach64ContextPtr mmesa,
					mach64Vertex *tmp,
					float sz )
{

}

#endif
#endif /* __MACH64_TRIS_H__ */
