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

#include "glheader.h"
#include "mtypes.h"
#include "mem.h"
#include "macros.h"
#include "colormac.h"
#include "mmath.h"

#include "swrast_setup/swrast_setup.h"
#include "tnl/t_context.h"

#include "mach64_context.h"
#include "mach64_vb.h"
#include "mach64_ioctl.h"
#include "mach64_tris.h"
#include "mach64_state.h"

#ifndef MACH64_PREMULT_TEXCOORDS
#define TEX0								\
do {									\
   v->v.tu0 = tc0[i][0];						\
   v->v.tv0 = tc0[i][1];						\
} while (0)

#define TEX1								\
do {									\
   v->v.tu1 = tc1[i][0];						\
   v->v.tv1 = tc1[i][1];						\
} while (0)
#endif /* MACH64_PREMULT_TEXCOORDS */

#define SPC								\
do {									\
   GLubyte *spec = &(VB->Spec[0][i][0]);				\
   v->v.specular.blue  = spec[2];					\
   v->v.specular.green = spec[1];					\
   v->v.specular.red   = spec[0];					\
} while (0)

#define FOG								\
do {									\
   GLubyte *spec = &(VB->Spec[0][i][0]);				\
   v->v.specular.alpha = spec[3];					\
} while (0)

#define COL								\
do {									\
   GLubyte *col = &(VB->Color[0]->data[i][0]);				\
   v->v.color.blue  = col[2];						\
   v->v.color.green = col[1];						\
   v->v.color.red   = col[0];						\
   v->v.color.alpha = col[3];						\
} while (0)

#ifdef MACH64_PREMULT_TEXCOORDS
#define TEX0								\
do {									\
   GLfloat *win = VB->Win.data[i];					\
   v->v.tu0 = tc0[i][0];						\
   v->v.tv0 = tc0[i][1];						\
   v->v.rhw = win[3];		                	      		\
   v->v.tu0 *= v->v.rhw;                                                \
   v->v.tv0 *= v->v.rhw;                                                \
   if ( VB->TexCoordPtr[0]->size == 4 )                                 \
      v->v.rhw *= tc0[i][3];                                            \
} while (0)

#define TEX1								\
do {									\
   GLfloat *win = VB->Win.data[i];					\
   v->v.tu1 = tc1[i][0];						\
   v->v.tv1 = tc1[i][1];						\
   v->v.rhw2 = win[3];                                                  \
   v->v.tu1 *= v->v.rhw2;                                               \
   v->v.tv1 *= v->v.rhw2;                                               \
   if ( VB->TexCoordPtr[1]->size == 4 )                                 \
      v->v.rhw2 *= tc1[i][3];                                           \
} while (0)

#define COORD								\
do {									\
   GLfloat *win = VB->Win.data[i];					\
   v->v.x =   win[0] + xoffset;						\
   v->v.y = - win[1] + yoffset;						\
   v->v.z =   win[2];							\
} while (0)

#define TEX0_4

#else

#define TEX0_4								\
do {									\
   if (VB->TexCoordPtr[0]->size == 4) {					\
      GLfloat (*tc)[4] = VB->TexCoordPtr[0]->data;			\
      v = &(MACH64_DRIVER_DATA(VB)->verts[start]);			\
      for (i = start; i < end; i++, v++)   {				\
	 float oow = 1.0 / tc[i][3];					\
	 v->v.rhw *= tc[i][3];						\
	 v->v.tu0 *= oow;						\
	 v->v.tv0 *= oow;						\
      }									\
   }									\
} while (0)

#define COORD								\
do {									\
   GLfloat *win = VB->Win.data[i];					\
   v->v.x =   win[0] + xoffset;						\
   v->v.y = - win[1] + yoffset;						\
   v->v.z =   win[2];							\
   v->v.rhw = win[3];							\
} while (0)

#endif /* MACH64_PREMULT_TEXCOORDS */

#define NOP

/* Setup the mach64 vertex buffer entries */
#define SETUPFUNC(name,win,col,tex0,tex1,tex0_4,spec,fog)		\
static void name(struct vertex_buffer *VB, GLuint start, GLuint end)	\
{									\
   mach64ContextPtr mmesa = MACH64_CONTEXT(VB->ctx);			\
   __DRIdrawablePrivate *dPriv = mmesa->driDrawable;			\
   mach64VertexPtr v;							\
   GLfloat (*tc0)[4];							\
   GLfloat (*tc1)[4];							\
   const GLfloat depth_scale = mmesa->depth_scale;			\
   const GLfloat xoffset = dPriv->x + SUBPIXEL_X;			\
   const GLfloat yoffset = dPriv->h + dPriv->y + SUBPIXEL_X;		\
   int i;								\
									\
   (void) mmesa; (void) xoffset; (void) yoffset; (void) depth_scale;	\
									\
   gl_import_client_data( VB, VB->ctx->RenderFlags,			\
			  (VB->ClipOrMask				\
			   ? VEC_WRITABLE | VEC_GOOD_STRIDE		\
			   : VEC_GOOD_STRIDE) );			\
									\
   tc0 = VB->TexCoordPtr[mmesa->tmu_source[0]]->data;			\
   tc1 = VB->TexCoordPtr[mmesa->tmu_source[1]]->data;			\
									\
   v = &(MACH64_DRIVER_DATA(VB)->verts[start]);				\
									\
   if ( VB->ClipOrMask == 0 ) {						\
      for ( i = start ; i < end ; i++, v++ ) {				\
	 win;								\
	 col;								\
	 spec;								\
	 fog;								\
	 tex0;								\
	 tex1;								\
      }									\
   } else {								\
      for ( i = start ; i < end ; i++, v++ ) {				\
	 if ( VB->ClipMask[i] == 0 ) {					\
	    win;							\
	    spec;							\
	    fog;							\
	    tex0;							\
	    tex1;							\
	 }								\
	 col;								\
      }									\
   }									\
   tex0_4;								\
}



SETUPFUNC(rs_wt0,	COORD, NOP, TEX0, NOP,  TEX0_4, NOP, NOP)
SETUPFUNC(rs_wt0t1,	COORD, NOP, TEX0, TEX1, TEX0_4, NOP, NOP)
SETUPFUNC(rs_wft0,	COORD, NOP, TEX0, NOP,  TEX0_4, NOP, FOG)
SETUPFUNC(rs_wft0t1,	COORD, NOP, TEX0, TEX1, TEX0_4, NOP, FOG)
SETUPFUNC(rs_wg,	COORD, COL, NOP,  NOP,  NOP,    NOP, NOP)
SETUPFUNC(rs_wgs,	COORD, COL, NOP,  NOP,  NOP,    SPC, NOP)
SETUPFUNC(rs_wgt0,	COORD, COL, TEX0, NOP,  TEX0_4, NOP, NOP)
SETUPFUNC(rs_wgt0t1,	COORD, COL, TEX0, TEX1, TEX0_4, NOP, NOP)
SETUPFUNC(rs_wgst0,	COORD, COL, TEX0, NOP,  TEX0_4, SPC, NOP)
SETUPFUNC(rs_wgst0t1,	COORD, COL, TEX0, TEX1, TEX0_4, SPC, NOP)
SETUPFUNC(rs_wgf,	COORD, COL, NOP,  NOP,  NOP,    NOP, FOG)
SETUPFUNC(rs_wgfs,	COORD, COL, NOP,  NOP,  NOP,    SPC, FOG)
SETUPFUNC(rs_wgft0,	COORD, COL, TEX0, NOP,  TEX0_4, NOP, FOG)
SETUPFUNC(rs_wgft0t1,	COORD, COL, TEX0, TEX1, TEX0_4, NOP, FOG)
SETUPFUNC(rs_wgfst0,	COORD, COL, TEX0, NOP,  TEX0_4, SPC, FOG)
SETUPFUNC(rs_wgfst0t1,	COORD, COL, TEX0, TEX1, TEX0_4, SPC, FOG)

SETUPFUNC(rs_t0,	NOP,   NOP, TEX0, NOP,  TEX0_4, NOP, NOP)
SETUPFUNC(rs_t0t1,	NOP,   NOP, TEX0, TEX1, TEX0_4, NOP, NOP)
SETUPFUNC(rs_f,		NOP,   NOP, NOP,  NOP,  NOP,    NOP, FOG)
SETUPFUNC(rs_ft0,	NOP,   NOP, TEX0, NOP,  TEX0_4, NOP, FOG)
SETUPFUNC(rs_ft0t1,	NOP,   NOP, TEX0, TEX1, TEX0_4, NOP, FOG)
SETUPFUNC(rs_g,		NOP,   COL, NOP,  NOP,  NOP,    NOP, NOP)
SETUPFUNC(rs_gs,	NOP,   COL, NOP,  NOP,  NOP,    SPC, NOP)
SETUPFUNC(rs_gt0,	NOP,   COL, TEX0, NOP,  TEX0_4, NOP, NOP)
SETUPFUNC(rs_gt0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, NOP, NOP)
SETUPFUNC(rs_gst0,	NOP,   COL, TEX0, NOP,  TEX0_4, SPC, NOP)
SETUPFUNC(rs_gst0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, SPC, NOP)
SETUPFUNC(rs_gf,	NOP,   COL, NOP,  NOP,  NOP,    NOP, FOG)
SETUPFUNC(rs_gfs,	NOP,   COL, NOP,  NOP,  NOP,    SPC, FOG)
SETUPFUNC(rs_gft0,	NOP,   COL, TEX0, NOP,  TEX0_4, NOP, FOG)
SETUPFUNC(rs_gft0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, NOP, FOG)
SETUPFUNC(rs_gfst0,	NOP,   COL, TEX0, NOP,  TEX0_4, SPC, FOG)
SETUPFUNC(rs_gfst0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, SPC, FOG)


static void rs_invalid( struct vertex_buffer *VB, GLuint start, GLuint end )
{
   fprintf( stderr, "mach64RasterSetup(): invalid setup function\n" );
}

typedef void (*setup_func_t)( struct vertex_buffer *, GLuint, GLuint );
static setup_func_t setup_func[MACH64_MAX_SETUPFUNC];

/* Initialize the table of vertex buffer setup functions */
void mach64DDSetupInit( void )
{
   int i;

   for ( i = 0 ; i < MACH64_MAX_SETUPFUNC ; i++ ) {
      setup_func[i] = rs_invalid;
   }

   /* Functions to build vertices from scratch.
    */
   setup_func[MACH64_WIN_BIT|MACH64_TEX0_BIT] = rs_wt0;
   setup_func[MACH64_WIN_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_wt0t1;
   setup_func[MACH64_WIN_BIT|MACH64_FOG_BIT|MACH64_TEX0_BIT] = rs_wft0;
   setup_func[MACH64_WIN_BIT|MACH64_FOG_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_wft0t1;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT] = rs_wg;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_SPEC_BIT] = rs_wgs;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_TEX0_BIT] = rs_wgt0;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_wgt0t1;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT] = rs_wgst0;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_wgst0t1;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_FOG_BIT] = rs_wgf;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_SPEC_BIT] = rs_wgfs;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_TEX0_BIT] = rs_wgft0;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_wgft0t1;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT] = rs_wgfst0;
   setup_func[MACH64_WIN_BIT|MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_wgfst0t1;

   /* Repair functions.
    */
   setup_func[MACH64_TEX0_BIT] = rs_t0;
   setup_func[MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_t0t1;
   setup_func[MACH64_FOG_BIT] = rs_f;
   setup_func[MACH64_FOG_BIT|MACH64_TEX0_BIT] = rs_ft0;
   setup_func[MACH64_FOG_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_ft0t1;
   setup_func[MACH64_RGBA_BIT] = rs_g;
   setup_func[MACH64_RGBA_BIT|MACH64_SPEC_BIT] = rs_gs;
   setup_func[MACH64_RGBA_BIT|MACH64_TEX0_BIT] = rs_gt0;
   setup_func[MACH64_RGBA_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_gt0t1;
   setup_func[MACH64_RGBA_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT] = rs_gst0;
   setup_func[MACH64_RGBA_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_gst0t1;
   setup_func[MACH64_RGBA_BIT|MACH64_FOG_BIT] = rs_gf;
   setup_func[MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_SPEC_BIT] = rs_gfs;
   setup_func[MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_TEX0_BIT] = rs_gft0;
   setup_func[MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_gft0t1;
   setup_func[MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT] = rs_gfst0;
   setup_func[MACH64_RGBA_BIT|MACH64_FOG_BIT|MACH64_SPEC_BIT|MACH64_TEX0_BIT|MACH64_TEX1_BIT] = rs_gfst0t1;
}

void mach64PrintSetupFlags( char *msg, GLuint flags )
{
   fprintf( stderr, "%s: %d %s%s%s%s%s%s\n",
	    msg,
	    (int)flags,
	    (flags & MACH64_WIN_BIT)	? " xyzw," : "",
	    (flags & MACH64_RGBA_BIT)	? " rgba," : "",
	    (flags & MACH64_SPEC_BIT)	? " spec," : "",
	    (flags & MACH64_FOG_BIT)	? " fog," : "",
	    (flags & MACH64_TEX0_BIT)	? " tex-0," : "",
	    (flags & MACH64_TEX1_BIT)	? " tex-1," : "" );
}

/* Initialize the vertex buffer setup functions based on the current
 * rendering state.
 */
void mach64DDChooseRasterSetupFunc( GLcontext *ctx )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   int index = MACH64_WIN_BIT | MACH64_RGBA_BIT;

   mmesa->multitex = 0;
   mmesa->vertsize = 8;
   mmesa->tmu_source[0] = 0;
   mmesa->tmu_source[1] = 1;
   mmesa->tex_dest[0] = MACH64_TEX0_BIT;
   mmesa->tex_dest[1] = MACH64_TEX1_BIT;

   if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 ) {
      index |= MACH64_TEX0_BIT;
   }

   if ( ctx->Texture.ReallyEnabled & ENABLE_TEX1 ) {
      if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 ) {
	 mmesa->multitex = 1;
	 mmesa->vertsize = 10;
	 index |= MACH64_TEX1_BIT;
      } else {
	 /* Just a funny way of doing single texturing.
	  */
	 mmesa->tmu_source[0] = 1;
	 mmesa->tex_dest[1] = MACH64_TEX0_BIT;

	 index |= MACH64_TEX0_BIT;
      }
   }

   if ( ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR )
      index |= MACH64_SPEC_BIT;

   if ( ctx->Fog.Enabled )
      index |= MACH64_FOG_BIT;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_MSG ) {
      fprintf( stderr, "\n" );
      mach64PrintSetupFlags( "full setup function", index );
   }

   mmesa->new_state |= MACH64_NEW_TEXTURE;
   mmesa->SetupIndex = index;

   ctx->Driver.RasterSetup = setup_func[index];
}

/* Check to see if any updates of the vertex buffer entries are needed.
 */
void mach64DDCheckPartialRasterSetup( GLcontext *ctx,
				      struct gl_pipeline_stage *s )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   int tmp = mmesa->SetupDone;

   s->type = 0;
   mmesa->SetupDone = GL_FALSE;

   if ( (ctx->Array.Summary & VERT_OBJ_ANY) == 0 ) return;
   if ( ctx->IndirectTriangles ) return;

   mmesa->SetupDone = tmp;
}


/* Repair existing precalculated vertices with new data.
 */
void mach64DDPartialRasterSetup( struct vertex_buffer *VB )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(VB->ctx);
   int new = VB->pipeline->new_outputs;
   int available = VB->pipeline->outputs;
   int index = 0;

   if ( new & VERT_WIN ) {
      new = available;
      index |= MACH64_WIN_BIT | MACH64_FOG_BIT;
   }

   if ( new & VERT_RGBA )
      index |= MACH64_RGBA_BIT | MACH64_SPEC_BIT;

   if ( new & VERT_TEX0_ANY )
      index |= MACH64_TEX0_BIT;

   if ( new & VERT_TEX1_ANY )
      index |= mmesa->tex_dest[1];

   if ( new & VERT_FOG_COORD )
      index |= MACH64_FOG_BIT;

   mmesa->SetupDone &= ~index;
   index &= mmesa->SetupIndex;
   mmesa->SetupDone |= index;

   if ( MACH64_DEBUG & DEBUG_VERBOSE_MSG )
      mach64PrintSetupFlags( "partial setup function", index );

   if ( index )
      setup_func[index]( VB, VB->Start, VB->Count );
}

/* Perform the raster setup for the fast path, if using CVA.
 */
void mach64DDDoRasterSetup( struct vertex_buffer *VB )
{
   GLcontext *ctx = VB->ctx;

   if ( VB->Type == VB_CVA_PRECALC ) {
      mach64DDPartialRasterSetup( VB );
   } else if ( ctx->Driver.RasterSetup ) {
      ctx->Driver.RasterSetup( VB, VB->CopyStart, VB->Count );
   }
}

/* Resize an existing vertex buffer.
 */
void mach64DDResizeVB( struct vertex_buffer *VB, GLuint size )
{
   mach64VertexBufferPtr mvb = MACH64_DRIVER_DATA(VB);

   while ( mvb->size < size )
      mvb->size *= 2;

   ALIGN_FREE( mvb->vert_store );
   mvb->vert_store = ALIGN_MALLOC( sizeof(mach64Vertex) * mvb->size, 32 );
   if ( !mvb->vert_store ) {
      fprintf( stderr, "Cannot allocate vertex store!  Exiting...\n" );
      exit( 1 );
   }

   mvb->verts = (mach64VertexPtr)mvb->vert_store;

   gl_vector1ui_free( &mvb->clipped_elements );
   gl_vector1ui_alloc( &mvb->clipped_elements, VEC_WRITABLE, mvb->size, 32 );
   if ( !mvb->clipped_elements.start ) {
      fprintf( stderr, "Cannot allocate clipped elements!  Exiting...\n" );
      exit( 1 );
   }

   ALIGN_FREE( VB->ClipMask );
   VB->ClipMask = (GLubyte *)ALIGN_MALLOC( sizeof(GLubyte) * mvb->size, 32 );
   if ( !VB->ClipMask ) {
      fprintf( stderr, "Cannot allocate clipmask!  Exiting...\n" );
      exit( 1 );
   }
}

/* Create a new device-dependent vertex buffer.
 */
void mach64DDRegisterVB( struct vertex_buffer *VB )
{
   mach64VertexBufferPtr mvb;

   mvb = (mach64VertexBufferPtr)CALLOC( sizeof(*mvb) );

   mvb->size = VB->Size * 4;
   mvb->vert_store = ALIGN_MALLOC( sizeof(mach64Vertex) * mvb->size, 32 );
   if ( !mvb->vert_store ) {
      fprintf( stderr, "Cannot allocate vertex store!  Exiting...\n" );
      exit( 1 );
   }

   mvb->verts = (mach64VertexPtr)mvb->vert_store;

   gl_vector1ui_alloc( &mvb->clipped_elements,
		       VEC_WRITABLE, mvb->size, 32 );
   if ( !mvb->clipped_elements.start ) {
      fprintf( stderr, "Cannot allocate clipped elements!  Exiting...\n" );
      exit( 1 );
   }

   ALIGN_FREE( VB->ClipMask );
   VB->ClipMask = (GLubyte *)ALIGN_MALLOC( sizeof(GLubyte) * mvb->size, 32 );
   if ( !VB->ClipMask ) {
      fprintf( stderr, "Cannot allocate clipmask!  Exiting...\n" );
      exit( 1 );
   }

   VB->driver_data = mvb;
}

/* Destroy a device-dependent vertex buffer.
 */
void mach64DDUnregisterVB( struct vertex_buffer *VB )
{
   mach64VertexBufferPtr mvb = MACH64_DRIVER_DATA(VB);

   if ( mvb ) {
      if ( mvb->vert_store ) ALIGN_FREE( mvb->vert_store );
      gl_vector1ui_free( &mvb->clipped_elements );
      FREE( mvb );
      VB->driver_data = 0;
   }
}
