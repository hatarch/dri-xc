/* $XFree86$ */
/**************************************************************************

Copyright 2000 ATI Technologies Inc., Ontario, Canada, and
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
 *   Kevin E. Martin <martin@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

/*
 * GLX Hardware Device Driver for Matrox G400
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
 */

#include <stdio.h>

#include "radeon_context.h"
#include "radeon_pipeline.h"
#include "radeon_ioctl.h"
#include "radeon_tris.h"
#include "radeon_state.h"
#include "radeon_vb.h"

#include "types.h"
#include "enums.h"
#include "cva.h"
#include "vertices.h"
#include "mmath.h"
#include "xform.h"

/* Always use a full-sized stride for vertices. [FIXME]
 * Stride in the buffers must be a quadword multiple.
 *
 * GTH: Vertex buffers must be multiples of 32K, otherwise the 10-dword
 * stride multitextured vertices won't fit in evenly.  8-dword vertices
 * are fine in any case.
 */
#define CLIP_STRIDE	10

#define MAX_ELT		(0x3fff + 0x5)

static void fire_elts( radeonContextPtr radeon_ctx )
{
   int vertsize = radeon_ctx->vertsize;
   int offset, adjust;

   LOCK_HARDWARE( radeon_ctx );

   fprintf( stderr, "\n%s: elt=%p ret=%p vs=%d\n",
	    __FUNCTION__, radeon_ctx->elt_buf,
	    radeon_ctx->retained_buf, vertsize );

   /* Fire queued elements and discard that buffer if its contents
    * won't be referenced by future elements.
    */
   if ( radeon_ctx->elt_buf )
   {
      GLuint retain = (radeon_ctx->elt_buf == radeon_ctx->retained_buf);

      if ( radeon_ctx->first_elt != radeon_ctx->next_elt ) {
	 radeonFireEltsLocked( radeon_ctx,
			       ((GLuint)radeon_ctx->first_elt -
				(GLuint)radeon_ctx->elt_buf->address),
			       ((GLuint)radeon_ctx->next_elt -
				(GLuint)radeon_ctx->elt_buf->address),
			       !retain );
      } else if ( !retain ) {
	 radeonReleaseBufLocked( radeon_ctx, radeon_ctx->elt_buf );
      }

      radeon_ctx->elt_buf = 0;
   }
   else if ( radeon_ctx->vert_buf )
   {
      radeonFlushVerticesLocked( radeon_ctx );
   }

   radeonGetEltBufLocked( radeon_ctx );

   UNLOCK_HARDWARE( radeon_ctx );

   switch ( vertsize ) {
   case 8:
      radeon_ctx->next_vert =
	  (GLfloat *)((GLuint)radeon_ctx->elt_buf->address +
		      radeon_ctx->elt_buf->total - 8 * sizeof(GLfloat));

      radeon_ctx->next_vert_index =
	  (GLushort)(((radeon_ctx->elt_buf->idx + 1) *
		      RADEON_BUFFER_SIZE / (8 * sizeof(GLuint))) - 1);
      break;

   case 10:
      fprintf( stderr, "*** multitextured elt path not done! ***\n" );
      exit( -1 );
      break;
   }

   radeon_ctx->first_elt = radeon_ctx->next_elt = (GLushort *)
      ((GLubyte *)radeon_ctx->elt_buf->address + RADEON_INDEX_PRIM_OFFSET);


   fprintf( stderr, "new elt=%p idx=%d tot=%d next=%p idx=%d\n\n",
	    radeon_ctx->elt_buf, radeon_ctx->elt_buf->idx,
	    radeon_ctx->elt_buf->total, radeon_ctx->next_vert,
	    radeon_ctx->next_vert_index );
}


static void release_bufs( radeonContextPtr radeon_ctx )
{
   fprintf( stderr, "%s\n", __FUNCTION__ );

   if ( radeon_ctx->retained_buf && radeon_ctx->retained_buf
	!= radeon_ctx->elt_buf )
   {
      LOCK_HARDWARE( radeon_ctx );
      if ( radeon_ctx->first_elt != radeon_ctx->next_elt ) {
	 radeonFireEltsLocked( radeon_ctx,
			       ((GLuint)radeon_ctx->first_elt -
				(GLuint)radeon_ctx->elt_buf->address),
			       ((GLuint)radeon_ctx->next_elt -
				(GLuint)radeon_ctx->elt_buf->address),
			       0 );

	 radeon_ctx->first_elt = radeon_ctx->next_elt;
      }

      radeonReleaseBufLocked( radeon_ctx, radeon_ctx->retained_buf );
      UNLOCK_HARDWARE( radeon_ctx );
   }

   radeon_ctx->retained_buf = 0;
}




#define NEGATIVE(f)          (f < 0)
#define DIFFERENT_SIGNS(a,b) ((a*b) < 0)
#define LINTERP( T, A, B )   ( (A) + (T) * ( (B) - (A) ) )


#define INTERP_RGBA(t, out, a, b) {			\
   int i;						\
   for (i = 0; i < 4; i++) {				\
      GLfloat fa = UBYTE_COLOR_TO_FLOAT_COLOR(a[i]);	\
      GLfloat fb = UBYTE_COLOR_TO_FLOAT_COLOR(b[i]);	\
      GLfloat fo = LINTERP(t, fa, fb);			\
      FLOAT_COLOR_TO_UBYTE_COLOR(out[i], fo);		\
   }							\
}


#define CLIP(SGN,V,PLANE)			\
if (mask & PLANE) {				\
   GLuint *indata = inlist[in];			\
   GLuint *outdata = inlist[in ^= 1];		\
   GLuint nr = n;				\
   GLfloat *J = verts[indata[nr-1]];		\
   GLfloat dpJ = (SGN J[V]) + J[3];		\
						\
   for (i = n = 0 ; i < nr ; i++) {		\
      GLuint elt_i = indata[i];			\
      GLfloat *I = verts[elt_i];		\
      GLfloat dpI = (SGN I[V]) + I[3];		\
						\
      if (DIFFERENT_SIGNS(dpI, dpJ)) {		\
	 GLfloat *O = verts[next_vert];		\
	 outdata[n++] = next_vert++;		\
						\
	 if (NEGATIVE(dpI)) {			\
	    GLfloat t = dpI / (dpI - dpJ);	\
	    interp(t, O, I, J);			\
	 }					\
         else					\
	 {					\
	    GLfloat t = dpJ / (dpJ - dpI);	\
	    interp(t, O, J, I);			\
	 }					\
      }						\
						\
      if (!NEGATIVE(dpI))			\
	 outdata[n++] = elt_i;			\
						\
      J = I;					\
      dpJ = dpI;				\
   }						\
						\
   if (n < 3) return;				\
}


static void radeon_tri_clip( radeonContextPtr radeon_ctx,
			     struct vertex_buffer *VB,
			     GLuint *elt,
			     GLubyte mask )
{
   struct radeon_elt_tab *tab = radeon_ctx->elt_tab;
   radeon_interp_func interp = tab->interp;
   int vertsize = radeon_ctx->vertsize;
   GLuint inlist[2][VB_MAX_CLIPPED_VERTS];
   GLuint in = 0;
   GLuint n = 3, next_vert = 3;
   GLuint i;
   GLfloat verts[VB_MAX_CLIPPED_VERTS][CLIP_STRIDE];

   /* Build temporary vertices in clipspace.  This is the potential
    * downside to this path.
    */
   tab->build_tri_verts( radeon_ctx, VB, (GLfloat *)verts, elt );

   inlist[0][0] = 0;
   inlist[0][1] = 1;
   inlist[0][2] = 2;

   CLIP(-,0,CLIP_RIGHT_BIT);
   CLIP(+,0,CLIP_LEFT_BIT);
   CLIP(-,1,CLIP_TOP_BIT);
   CLIP(+,1,CLIP_BOTTOM_BIT);
   CLIP(-,2,CLIP_FAR_BIT);
   CLIP(+,2,CLIP_NEAR_BIT);


   {
      GLuint *out = inlist[in];
      GLuint space =
	  ((GLuint)radeon_ctx->next_vert - (GLuint)radeon_ctx->next_elt);

      if ( space < n * (vertsize + 2) * sizeof(GLuint) ) {
	 fire_elts( radeon_ctx );
      }

      /* Project the new vertices and emit to dma buffers.  Translate
       * out values to physical addresses for setup dma.
       */
      tab->project_and_emit_verts( radeon_ctx, (GLfloat *)verts, out, n );

      /* Convert the planar polygon to a list of triangles and emit to
       * elt buffers.
       */
      for (i = 2 ; i < n ; i++) {
	 radeon_ctx->next_elt[0] = (GLushort) out[0];
	 radeon_ctx->next_elt[1] = (GLushort) out[i-1];
	 radeon_ctx->next_elt[2] = (GLushort) out[i];
	 radeon_ctx->next_elt += 3;
      }
   }
}




/* Build a table of functions to clip each primitive type.  These
 * produce a list of elements in the appropriate 'reduced' primitive,
 * ie (points, lines, triangles) containing all the clipped and
 * unclipped primitives from the original list.
 */

#define INIT(x)

#if 1
#define TRI_THRESHOLD		(3 * sizeof(GLuint))
#else
#define TRI_THRESHOLD		(16230)
#endif

#define UNCLIPPED_VERT(x)	(GLushort)(radeon_ctx->first_vert_index - x)

#define TRIANGLE( e2, e1, e0 )						\
do {									\
   fprintf( stderr, "    nv=%p ne=%p space=%d thresh=%d %d\n",		\
	    radeon_ctx->next_vert, radeon_ctx->next_elt,		\
	    (GLuint)radeon_ctx->next_vert -				\
	    (GLuint)radeon_ctx->next_elt, TRI_THRESHOLD,		\
	    ( (GLuint)radeon_ctx->next_vert -				\
	      (GLuint)radeon_ctx->next_elt < TRI_THRESHOLD ) );		\
   if ( (GLuint)radeon_ctx->next_vert -					\
        (GLuint)radeon_ctx->next_elt < TRI_THRESHOLD ) {		\
      fprintf( stderr, "      firing elts...\n" );			\
      fire_elts( radeon_ctx );						\
   }									\
   radeon_ctx->next_elt[0] = UNCLIPPED_VERT( e2 );			\
   radeon_ctx->next_elt[1] = UNCLIPPED_VERT( e1 );			\
   radeon_ctx->next_elt[2] = UNCLIPPED_VERT( e0 );			\
   if ( 1 )								\
      fprintf( stderr, "    tri %d,%d,%d -> %hd,%hd,%hd\n",		\
	       e2, e1, e0, radeon_ctx->next_elt[0],			\
	       radeon_ctx->next_elt[1], radeon_ctx->next_elt[2]);	\
   radeon_ctx->next_elt += 3;						\
} while (0)

#define CLIP_TRIANGLE( e2, e1, e0 )					\
do {									\
   GLubyte ormask = mask[e2] | mask[e1] | mask[e0];			\
   if ( ormask == 0 ) {							\
      TRIANGLE( e2, e1, e0 );						\
   } else if ( (mask[e2] & mask[e1] & mask[e0]) == 0 ) {		\
      out[0] = e2;							\
      out[1] = e1;							\
      out[2] = e0;							\
      radeon_tri_clip( radeon_ctx, VB, out, ormask );			\
   }									\
} while (0)

#define LOCAL_VARS							\
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( VB->ctx );		\
   GLuint *elt = VB->EltPtr->data;					\
   GLuint out[VB_MAX_CLIPPED_VERTS];					\
   GLubyte *mask = VB->ClipMask; 					\
   (void) mask; (void) out; (void) elt; (void) radeon_ctx;



#define RENDER_POINTS( start, count )
#define RENDER_LINE( i1, i0 )
#define RENDER_TRI( i2, i1, i0, pv, parity )				\
do {									\
   GLuint e2 = elt[i2], e1 = elt[i1], e0 = elt[i0];			\
   if (parity) e2 = elt[i1], e1 = elt[i2];				\
   CLIP_TRIANGLE( e2, e1, e0 );						\
} while (0)

#define RENDER_QUAD( i3, i2, i1, i0, pv )				\
  CLIP_TRIANGLE( elt[i3], elt[i2], elt[i0] );     			\
  CLIP_TRIANGLE( elt[i2], elt[i1], elt[i0] )

#define TAG(x) radeon_##x##_elt
#include "render_tmp.h"



#define LOCAL_VARS							\
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( VB->ctx );		\
   GLuint *elt = VB->EltPtr->data;					\
   (void) elt; (void) radeon_ctx;

#define RENDER_POINTS( start, count )
#define RENDER_LINE( i1, i0 )
#define RENDER_TRI( i2, i1, i0, pv, parity )				\
do {									\
   GLuint e2 = elt[i2], e1 = elt[i1], e0 = elt[i0];			\
   if (parity) e2 = elt[i1], e1 = elt[i2];				\
   TRIANGLE( e2, e1, e0 );						\
} while (0)

#define RENDER_QUAD(i3, i2, i1, i0, pv )				\
  TRIANGLE( elt[i3], elt[i2], elt[i0] );				\
  TRIANGLE( elt[i2], elt[i1], elt[i0] )

#define TAG(x) radeon_##x##_elt_unclipped
#include "render_tmp.h"




static void refresh_projection_matrix( GLcontext *ctx )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT(ctx);
   GLmatrix *mat = &ctx->Viewport.WindowMap;
   GLfloat *m = radeon_ctx->device_matrix;

   m[MAT_SX] =  mat->m[MAT_SX];
   m[MAT_TX] =  mat->m[MAT_TX];
   m[MAT_SY] = -mat->m[MAT_SY];
   m[MAT_TY] = -mat->m[MAT_TY] + radeon_ctx->driDrawable->h;
   m[MAT_SZ] =  mat->m[MAT_SZ] * radeon_ctx->depth_scale;
   m[MAT_TZ] =  mat->m[MAT_TZ] * radeon_ctx->depth_scale;
}

#define CLIP_UBYTE_B 0
#define CLIP_UBYTE_G 1
#define CLIP_UBYTE_R 2
#define CLIP_UBYTE_A 3


#define TYPE (0)
#define TAG(x) x
#include "radeon_elttmp.h"

#define TYPE (RADEON_RGBA_BIT)
#define TAG(x) x##_RGBA
#include "radeon_elttmp.h"

#define TYPE (RADEON_TEX0_BIT)
#define TAG(x) x##_TEX0
#include "radeon_elttmp.h"

#define TYPE (RADEON_RGBA_BIT|RADEON_TEX0_BIT)
#define TAG(x) x##_RGBA_TEX0
#include "radeon_elttmp.h"

#define TYPE (RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_RGBA_TEX0_TEX1
#include "radeon_elttmp.h"

#define TYPE (RADEON_TEX0_BIT|RADEON_TEX1_BIT)
#define TAG(x) x##_TEX0_TEX1
#include "radeon_elttmp.h"


/* Very sparsely popluated array - fix the indices.
 */
static struct radeon_elt_tab radeonEltTab[0x80];

void radeonDDEltPathInit( void )
{
   radeon_render_init_elt();
   radeon_render_init_elt_unclipped();

   radeon_init_eltpath( &radeonEltTab[0] );
   radeon_init_eltpath_RGBA( &radeonEltTab[RADEON_RGBA_BIT] );
   radeon_init_eltpath_TEX0( &radeonEltTab[RADEON_TEX0_BIT] );
   radeon_init_eltpath_RGBA_TEX0( &radeonEltTab[RADEON_RGBA_BIT |
					       RADEON_TEX0_BIT] );
   radeon_init_eltpath_TEX0_TEX1( &radeonEltTab[RADEON_TEX0_BIT |
					       RADEON_TEX1_BIT] );
   radeon_init_eltpath_RGBA_TEX0_TEX1( &radeonEltTab[RADEON_RGBA_BIT |
						    RADEON_TEX0_BIT |
						    RADEON_TEX1_BIT] );
}

#define VALID_SETUP (RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT)



/* Use a temporary array for device coordinates, so that we can easily
 * tap into existing mesa assembly.  Otherwise consider emitting
 * device coordinates to dma buffers directly from the project/cliptest
 * routine.  (requires output stride, potential loss of writecombining
 * efficiency?)
 *
 * This path is a lot closer to the standard vertex path in the
 * initial stages than the original fastpath.  A slightly more optimal
 * path could be constructed, but would require us to write new
 * assembly.
 */
void radeonDDEltPath( struct vertex_buffer *VB )
{
   GLcontext *ctx = VB->ctx;
   GLenum prim = ctx->CVA.elt_mode;
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   struct radeon_elt_tab *tab =
       &radeonEltTab[radeon_ctx->SetupIndex & VALID_SETUP];
   int vertsize = radeon_ctx->vertsize;

   if ( 1 )
      fprintf( stderr, "%s:\n", __FUNCTION__ );

   VB->ClipPtr = TransformRaw( &VB->Clip,
			       &ctx->ModelProjectMatrix,
			       VB->ObjPtr );

   refresh_projection_matrix( ctx );

   VB->ClipAndMask = ~0;
   VB->ClipOrMask = 0;
   VB->Projected = gl_clip_tab[VB->ClipPtr->size]( VB->ClipPtr,
						   &VB->Win,
						   VB->ClipMask,
						   &VB->ClipOrMask,
						   &VB->ClipAndMask );

   if ( VB->ClipAndMask ) {
      return;
   }
   if ( radeon_ctx->vert_buf ) {
      radeonFlushVertices( radeon_ctx );
   }
   if ( radeon_ctx->new_state ) {
      radeonDDUpdateHWState( ctx );
   }

   /* Allocate a single buffer to hold unclipped vertices.  All
    * unclipped vertices must be contiguous.
    */
   if ( (GLuint)radeon_ctx->next_vert - (GLuint)radeon_ctx->next_elt <
	VB->Count * vertsize * sizeof(GLuint) ) {
      fire_elts( radeon_ctx );
   } else {
      /* Make room for the next indexed prim packet header, and
       * dword-align the resulting address.
       */
      radeon_ctx->next_elt =
	  (GLushort *)((GLubyte *)radeon_ctx->next_elt
		       + RADEON_INDEX_PRIM_OFFSET);
      radeon_ctx->next_elt =
	  (GLushort *)(((GLuint)radeon_ctx->next_elt + 3) & ~0x3);
      radeon_ctx->first_elt = radeon_ctx->next_elt;
   }

   radeon_ctx->retained_buf = radeon_ctx->elt_buf;

   /* Emit unclipped vertices to the buffer.
    */
   tab->emit_unclipped_verts( VB );

   /* Emit indices and clipped vertices to one or more buffers.
    */
   if ( VB->ClipOrMask ) {
      radeon_ctx->elt_tab = tab;
      radeon_render_tab_elt[prim]( VB, 0, VB->EltPtr->count, 0 );
   } else {
      radeon_render_tab_elt_unclipped[prim]( VB, 0, VB->EltPtr->count, 0 );
   }

   /* Send to hardware and release the elt buffer.
    */
   release_bufs( radeon_ctx );

   /* This indicates that there is no cached data to reuse.
    */
   VB->pipeline->data_valid = 0;
   VB->pipeline->new_state = 0;
}
