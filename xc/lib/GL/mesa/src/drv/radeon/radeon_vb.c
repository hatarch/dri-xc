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
 *   Kevin E. Martin <martin@valinux.com>
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "radeon_context.h"
#include "radeon_ioctl.h"
#include "radeon_state.h"
#include "radeon_vb.h"

#include "mem.h"
#include "stages.h"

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

#define TEX0_4								\
do {									\
   if (VB->TexCoordPtr[0]->size == 4) {					\
      GLfloat (*tc)[4] = VB->TexCoordPtr[0]->data;			\
      v = &(RADEON_DRIVER_DATA(VB)->verts[start]);			\
      for (i = start; i < end; i++, v++)   {				\
	 float oow = 1.0 / tc[i][3];					\
	 v->v.rhw *= tc[i][3];						\
	 v->v.tu0 *= oow;						\
	 v->v.tv0 *= oow;						\
      }									\
   }									\
} while (0)

#if USE_RHW2

#define TEX1_4								\
do {									\
   if (VB->TexCoordPtr[1]->size == 4) {					\
      GLfloat (*tc)[4] = VB->TexCoordPtr[1]->data;			\
      v = &(RADEON_DRIVER_DATA(VB)->verts[start]);			\
      for (i = start; i < end; i++, v++)   {				\
	 float oow = 1.0 / tc[i][3];					\
	 v->v.rhw2 *= tc[i][3];						\
	 v->v.tu1 *= oow;						\
	 v->v.tv1 *= oow;						\
      }									\
   }									\
} while (0)

#define COORD								\
do {									\
   GLfloat *win = VB->Win.data[i];					\
   v->v.x =                   win[0] + x_offset;			\
   v->v.y =   radeon_height - win[1] + y_offset;			\
   v->v.z =           scale * win[2];					\
   v->v.rhw =     v->v.rhw2 = win[3];					\
} while (0)

#else /* USE_RHW2 */

#define TEX1_4

#define COORD								\
do {									\
    GLfloat *win = VB->Win.data[i];					\
    v->v.x =                   win[0] + x_offset;			\
    v->v.y =   radeon_height - win[1] + y_offset;			\
    v->v.z =           scale * win[2];					\
    v->v.rhw =                 win[3];					\
} while (0)								\

#endif /* USE_RHW2 */

#define NOP

/* Setup the Radeon vertex buffer entries */
#define SETUPFUNC(name,win,col,tex0,tex1,tex0_4,tex1_4,spec,fog)	\
static void name(struct vertex_buffer *VB, GLuint start, GLuint end)	\
{									\
   radeonContextPtr      radeon_ctx = RADEON_CONTEXT(VB->ctx);		\
   __DRIdrawablePrivate *dPriv      = radeon_ctx->driDrawable;		\
   radeonVertexPtr       v;						\
   GLfloat               (*tc0)[4];					\
   GLfloat               (*tc1)[4];					\
   GLfloat               radeon_height = dPriv->h;			\
   GLfloat               scale = radeon_ctx->depth_scale;		\
   GLfloat               x_offset = dPriv->x + SUBPIXEL_X;		\
   GLfloat               y_offset = dPriv->y + SUBPIXEL_Y;		\
   int                   i;						\
									\
   (void) radeon_height; (void) radeon_ctx; (void) scale;		\
   (void) x_offset; (void) y_offset;					\
									\
   gl_import_client_data(VB, VB->ctx->RenderFlags,			\
			 (VB->ClipOrMask				\
			  ? VEC_WRITABLE | VEC_GOOD_STRIDE		\
			  : VEC_GOOD_STRIDE));				\
									\
   tc0 = VB->TexCoordPtr[radeon_ctx->tmu_source[0]]->data;		\
   tc1 = VB->TexCoordPtr[radeon_ctx->tmu_source[1]]->data;		\
									\
   v = &(RADEON_DRIVER_DATA(VB)->verts[start]);				\
									\
   if (VB->ClipOrMask == 0) {						\
      for (i = start; i < end; i++, v++) {				\
	 win;								\
	 col;								\
	 spec;								\
	 fog;								\
	 tex0;								\
	 tex1;								\
      }									\
   } else {								\
      for (i = start; i < end; i++, v++) {				\
	 if (VB->ClipMask[i] == 0) {					\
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
   tex1_4;								\
}


SETUPFUNC(rs_wt0,	COORD, NOP, TEX0, NOP,  TEX0_4, NOP,    NOP, NOP)
SETUPFUNC(rs_wt0t1,	COORD, NOP, TEX0, TEX1, TEX0_4, TEX1_4, NOP, NOP)
SETUPFUNC(rs_wft0,	COORD, NOP, TEX0, NOP,  TEX0_4, NOP,    NOP, FOG)
SETUPFUNC(rs_wft0t1,	COORD, NOP, TEX0, TEX1, TEX0_4, TEX1_4, NOP, FOG)
SETUPFUNC(rs_wg,	COORD, COL, NOP,  NOP,  NOP,    NOP,    NOP, NOP)
SETUPFUNC(rs_wgs,	COORD, COL, NOP,  NOP,  NOP,    NOP,    SPC, NOP)
SETUPFUNC(rs_wgt0,	COORD, COL, TEX0, NOP,  TEX0_4, NOP,    NOP, NOP)
SETUPFUNC(rs_wgt0t1,	COORD, COL, TEX0, TEX1, TEX0_4, TEX1_4, NOP, NOP)
SETUPFUNC(rs_wgst0,	COORD, COL, TEX0, NOP,  TEX0_4, NOP,    SPC, NOP)
SETUPFUNC(rs_wgst0t1,	COORD, COL, TEX0, TEX1, TEX0_4, TEX1_4, SPC, NOP)
SETUPFUNC(rs_wgf,	COORD, COL, NOP,  NOP,  NOP,    NOP,    NOP, FOG)
SETUPFUNC(rs_wgfs,	COORD, COL, NOP,  NOP,  NOP,    NOP,    SPC, FOG)
SETUPFUNC(rs_wgft0,	COORD, COL, TEX0, NOP,  TEX0_4, NOP,    NOP, FOG)
SETUPFUNC(rs_wgft0t1,	COORD, COL, TEX0, TEX1, TEX0_4, TEX1_4, NOP, FOG)
SETUPFUNC(rs_wgfst0,	COORD, COL, TEX0, NOP,  TEX0_4, NOP,    SPC, FOG)
SETUPFUNC(rs_wgfst0t1,	COORD, COL, TEX0, TEX1, TEX0_4, TEX1_4, SPC, FOG)

SETUPFUNC(rs_t0,	NOP,   NOP, TEX0, NOP,  TEX0_4, NOP,    NOP, NOP)
SETUPFUNC(rs_t0t1,	NOP,   NOP, TEX0, TEX1, TEX0_4, TEX1_4, NOP, NOP)
SETUPFUNC(rs_f,		NOP,   NOP, NOP,  NOP,  NOP,    NOP,    NOP, FOG)
SETUPFUNC(rs_ft0,	NOP,   NOP, TEX0, NOP,  TEX0_4, NOP,    NOP, FOG)
SETUPFUNC(rs_ft0t1,	NOP,   NOP, TEX0, TEX1, TEX0_4, TEX1_4, NOP, FOG)
SETUPFUNC(rs_g,		NOP,   COL, NOP,  NOP,  NOP,    NOP,    NOP, NOP)
SETUPFUNC(rs_gs,	NOP,   COL, NOP,  NOP,  NOP,    NOP,    SPC, NOP)
SETUPFUNC(rs_gt0,	NOP,   COL, TEX0, NOP,  TEX0_4, NOP,    NOP, NOP)
SETUPFUNC(rs_gt0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, TEX1_4, NOP, NOP)
SETUPFUNC(rs_gst0,	NOP,   COL, TEX0, NOP,  TEX0_4, NOP,    SPC, NOP)
SETUPFUNC(rs_gst0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, TEX1_4, SPC, NOP)
SETUPFUNC(rs_gf,	NOP,   COL, NOP,  NOP,  NOP,    NOP,    NOP, FOG)
SETUPFUNC(rs_gfs,	NOP,   COL, NOP,  NOP,  NOP,    NOP,    SPC, FOG)
SETUPFUNC(rs_gft0,	NOP,   COL, TEX0, NOP,  TEX0_4, NOP,    NOP, FOG)
SETUPFUNC(rs_gft0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, TEX1_4, NOP, FOG)
SETUPFUNC(rs_gfst0,	NOP,   COL, TEX0, NOP,  TEX0_4, NOP,    SPC, FOG)
SETUPFUNC(rs_gfst0t1,	NOP,   COL, TEX0, TEX1, TEX0_4, TEX1_4, SPC, FOG)


static void rs_invalid( struct vertex_buffer *VB, GLuint start, GLuint end )
{
   fprintf(stderr, "radeonRasterSetup(): invalid setup function\n");
}

typedef void (*setupFunc)(struct vertex_buffer *, GLuint, GLuint);
static setupFunc setup_func[0x40];

/* Initialize the table of vertex buffer setup functions */
void radeonDDSetupInit( void )
{
   int i;

   for (i = 0; i < 0x20; i++) setup_func[i] = rs_invalid;

   /* Functions to build vertices from scratch */
   setup_func[RADEON_WIN_BIT|RADEON_TEX0_BIT] = rs_wt0;
   setup_func[RADEON_WIN_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_wt0t1;
   setup_func[RADEON_WIN_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT] = rs_wft0;
   setup_func[RADEON_WIN_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_wft0t1;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT] = rs_wg;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT] = rs_wgs;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT] = rs_wgt0;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_wgt0t1;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT] = rs_wgst0;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_wgst0t1;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT] = rs_wgf;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT] = rs_wgfs;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT] = rs_wgft0;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_wgft0t1;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT] = rs_wgfst0;
   setup_func[RADEON_WIN_BIT|RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_wgfst0t1;

   /* Repair functions */
   setup_func[RADEON_TEX0_BIT] = rs_t0;
   setup_func[RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_t0t1;
   setup_func[RADEON_FOG_BIT] = rs_f;
   setup_func[RADEON_FOG_BIT|RADEON_TEX0_BIT] = rs_ft0;
   setup_func[RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_ft0t1;
   setup_func[RADEON_RGBA_BIT] = rs_g;
   setup_func[RADEON_RGBA_BIT|RADEON_SPEC_BIT] = rs_gs;
   setup_func[RADEON_RGBA_BIT|RADEON_TEX0_BIT] = rs_gt0;
   setup_func[RADEON_RGBA_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_gt0t1;
   setup_func[RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT] = rs_gst0;
   setup_func[RADEON_RGBA_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_gst0t1;
   setup_func[RADEON_RGBA_BIT|RADEON_FOG_BIT] = rs_gf;
   setup_func[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT] = rs_gfs;
   setup_func[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT] = rs_gft0;
   setup_func[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_gft0t1;
   setup_func[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT] = rs_gfst0;
   setup_func[RADEON_RGBA_BIT|RADEON_FOG_BIT|RADEON_SPEC_BIT|RADEON_TEX0_BIT|RADEON_TEX1_BIT] = rs_gfst0t1;
}

void radeonPrintSetupFlags( char *msg, GLuint flags )
{
   fprintf( stderr, "%s: %d %s%s%s%s%s%s\n",
	    msg,
	    (int)flags,
	    (flags & RADEON_WIN_BIT)	? " xyzw," : "",
	    (flags & RADEON_RGBA_BIT)	? " rgba," : "",
	    (flags & RADEON_SPEC_BIT)	? " spec," : "",
	    (flags & RADEON_FOG_BIT)	? " fog," : "",
	    (flags & RADEON_TEX0_BIT)	? " tex-0," : "",
	    (flags & RADEON_TEX1_BIT)	? " tex-1," : "" );
}

/* Initialize the vertex buffer setup functions based on the current
   rendering state */
void radeonDDChooseRasterSetupFunc( GLcontext *ctx )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   int index = RADEON_WIN_BIT | RADEON_RGBA_BIT;

   radeon_ctx->vertsize = 8;
   radeon_ctx->vc_format = RADEON_TEX0_VERTEX_FORMAT;
   radeon_ctx->tmu_source[0] = 0;
   radeon_ctx->tmu_source[1] = 1;
   radeon_ctx->tex_dest[0] = RADEON_TEX0_BIT;
   radeon_ctx->tex_dest[1] = RADEON_TEX1_BIT;
   radeon_ctx->multitex = 0;

   if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 ) {
      index |= RADEON_TEX0_BIT;
   }

   if ( ctx->Texture.ReallyEnabled & ENABLE_TEX1 ) {
      if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 ) {
	 radeon_ctx->multitex = 1;
	 radeon_ctx->vertsize = 10;
	 radeon_ctx->vc_format = RADEON_TEX1_VERTEX_FORMAT;
	 index |= RADEON_TEX1_BIT;
      } else {
	 /* Just a funny way of doing single texturing.
	  */
	 radeon_ctx->tmu_source[0] = 1;
	 radeon_ctx->tex_dest[1] = RADEON_TEX0_BIT;
	 index |= RADEON_TEX0_BIT;
      }
   }

   if ( ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR )
      index |= RADEON_SPEC_BIT;

   if ( ctx->Fog.Enabled )
      index |= RADEON_FOG_BIT;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_MSG ) {
      fprintf( stderr, "\n" );
      radeonPrintSetupFlags( "full setup function", index );
   }

   radeon_ctx->new_state |= RADEON_NEW_TEXTURE;
   radeon_ctx->SetupIndex = index;

   ctx->Driver.RasterSetup = setup_func[index];
}

/* Check to see if any updates of the vertex buffer entries are needed */
void radeonDDCheckPartialRasterSetup( GLcontext *ctx,
				    struct gl_pipeline_stage *s )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( ctx );
   int tmp = radeon_ctx->SetupDone;

   s->type = 0;
   radeon_ctx->SetupDone = GL_FALSE;

   if ((ctx->Array.Summary & VERT_OBJ_ANY) == 0) return;
   if (ctx->IndirectTriangles) return;

   radeon_ctx->SetupDone = tmp;
}


/* Update the vertex buffer entries, if necessary */
void radeonDDPartialRasterSetup( struct vertex_buffer *VB )
{
   radeonContextPtr radeon_ctx = RADEON_CONTEXT( VB->ctx );
   int new = VB->pipeline->new_outputs;
   int available = VB->pipeline->outputs;
   int index = 0;

   if (new & VERT_WIN) {
      new = available;
      index |= RADEON_WIN_BIT | RADEON_FOG_BIT;
   }

   if (new & VERT_RGBA)
      index |= RADEON_RGBA_BIT | RADEON_SPEC_BIT;

   if (new & VERT_TEX0_ANY)
      index |= RADEON_TEX0_BIT;

   if (new & VERT_TEX1_ANY)
      index |= radeon_ctx->tex_dest[1];

   if (new & VERT_FOG_COORD)
      index |= RADEON_FOG_BIT;

   radeon_ctx->SetupDone &= ~index;
   index &= radeon_ctx->SetupIndex;
   radeon_ctx->SetupDone |= index;

   if ( RADEON_DEBUG & DEBUG_VERBOSE_MSG )
      radeonPrintSetupFlags( "partial setup function", index );

   if ( index )
      setup_func[index]( VB, VB->Start, VB->Count );
}

/* Perform the raster setup for the fast path, if using CVA */
void radeonDDDoRasterSetup( struct vertex_buffer *VB )
{
   GLcontext *ctx = VB->ctx;

   if ( VB->Type == VB_CVA_PRECALC ) {
      radeonDDPartialRasterSetup( VB );
   } else if ( ctx->Driver.RasterSetup ) {
      ctx->Driver.RasterSetup( VB,
			       VB->CopyStart,
			       VB->Count );
   }
}

/* Resize an existing vertex buffer */
void radeonDDResizeVB( struct vertex_buffer *VB, GLuint size )
{
   radeonVertexBufferPtr radeon_vb = RADEON_DRIVER_DATA(VB);

   while ( radeon_vb->size < size )
      radeon_vb->size *= 2;

   ALIGN_FREE( radeon_vb->vert_store );
   radeon_vb->vert_store = ALIGN_MALLOC( sizeof(radeonVertex) * radeon_vb->size, 32 );
   if ( !radeon_vb->vert_store ) {
      fprintf( stderr, "Cannot allocate vertex store!  Exiting...\n" );
      exit( 1 );
   }

   radeon_vb->verts = (radeonVertexPtr)radeon_vb->vert_store;

   gl_vector1ui_free( &radeon_vb->clipped_elements );
   gl_vector1ui_alloc( &radeon_vb->clipped_elements,
		       VEC_WRITABLE, radeon_vb->size, 32 );
   if ( !radeon_vb->clipped_elements.start ) {
      fprintf( stderr, "Cannot allocate clipped elements!  Exiting...\n" );
      exit( 1 );
   }

   ALIGN_FREE( VB->ClipMask );
   VB->ClipMask = (GLubyte *)ALIGN_MALLOC( sizeof(GLubyte) * radeon_vb->size, 32 );
   if ( !VB->ClipMask ) {
      fprintf( stderr, "Cannot allocate clipmask!  Exiting...\n" );
      exit( 1 );
   }
}

/* Create a new device-dependent vertex buffer */
void radeonDDRegisterVB( struct vertex_buffer *VB )
{
   radeonVertexBufferPtr radeon_vb;

   radeon_vb = (radeonVertexBufferPtr)CALLOC( sizeof(*radeon_vb) );

   radeon_vb->size = VB->Size * 2;
   radeon_vb->vert_store = ALIGN_MALLOC( sizeof(radeonVertex) * radeon_vb->size, 32 );
   if ( !radeon_vb->vert_store ) {
      fprintf( stderr, "Cannot allocate vertex store!  Exiting...\n" );
      exit( 1 );
   }

   radeon_vb->verts = (radeonVertexPtr)radeon_vb->vert_store;

   gl_vector1ui_alloc( &radeon_vb->clipped_elements,
		       VEC_WRITABLE, radeon_vb->size, 32 );
   if ( !radeon_vb->clipped_elements.start ) {
      fprintf( stderr, "Cannot allocate clipped elements!  Exiting...\n" );
      exit( 1 );
   }

   ALIGN_FREE( VB->ClipMask );
   VB->ClipMask = (GLubyte *)ALIGN_MALLOC( sizeof(GLubyte) * radeon_vb->size, 32 );
   if ( !VB->ClipMask ) {
      fprintf( stderr, "Cannot allocate clipmask!  Exiting...\n" );
      exit( 1 );
   }

   VB->driver_data = radeon_vb;
}

/* Destroy a device-dependent vertex buffer */
void radeonDDUnregisterVB( struct vertex_buffer *VB )
{
   radeonVertexBufferPtr radeon_vb = RADEON_DRIVER_DATA(VB);

   if ( radeon_vb ) {
      if ( radeon_vb->vert_store ) ALIGN_FREE( radeon_vb->vert_store );
      gl_vector1ui_free( &radeon_vb->clipped_elements );
      FREE( radeon_vb );
      VB->driver_data = 0;
   }
}
