/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#include "tdfx_context.h"
#include "tdfx_vb.h"

#include "stages.h"
#include "mem.h"

#define TEX0								\
do {									\
   GLfloat oow = VB->Win.data[i][3];					\
   v->v.tu0 = tc0[i][0] * sScale0 * oow;				\
   v->v.tv0 = tc0[i][1] * tScale0 * oow;				\
} while (0)

#define TEX1								\
do {									\
   GLfloat oow = VB->Win.data[i][3];					\
   v->v.tu1 = tc1[i][0] * sScale1 * oow;				\
   v->v.tv1 = tc1[i][1] * tScale1 * oow;				\
} while (0)

#define SPC

#define FOG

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
   if ( VB->TexCoordPtr[0]->size == 4 ) {				\
      GLfloat (*tc)[4] = VB->TexCoordPtr[0]->data;			\
      v = &(TDFX_DRIVER_DATA(VB)->verts[start]);			\
     printf("tex0_4\n");\
      for ( i = start ; i < end ; i++, v++ )   {			\
	 float oow = 1.0 / tc[i][3];					\
	 v->v.rhw *= tc[i][3];						\
	 v->v.tu0 *= oow;						\
	 v->v.tv0 *= oow;						\
	 v->v.tq0 = oow;						\
      }									\
   }									\
} while (0)

#define TEX1_4

#define COORD								\
do {									\
   GLfloat *win = VB->Win.data[i];					\
   v->v.x =   win[0] + xoffset;						\
   v->v.y =   win[1] + yoffset;						\
   v->v.z =   win[2];							\
   v->v.rhw = win[3];							\
} while (0)								\

#define NOP



#define SETUPFUNC(name,win,col,tex0,tex1,tex0_4,tex1_4,spec,fog)	\
static void name( struct vertex_buffer *VB, GLuint start, GLuint end )	\
{									\
   tdfxContextPtr fxMesa = TDFX_CONTEXT(VB->ctx);			\
   tdfxVertexPtr v;							\
   GLfloat (*tc0)[4];							\
   GLfloat (*tc1)[4];							\
   const GLfloat xoffset = fxMesa->x_offset + SUBPIXEL_X;		\
   const GLfloat yoffset = fxMesa->y_delta + SUBPIXEL_Y;		\
   const GLfloat sScale0 = fxMesa->sScale0;				\
   const GLfloat tScale0 = fxMesa->tScale0;				\
   const GLfloat sScale1 = fxMesa->sScale1;				\
   const GLfloat tScale1 = fxMesa->tScale1;				\
   int i;								\
   (void) xoffset; (void) yoffset;					\
   (void) sScale0; (void) tScale0;					\
   (void) sScale1; (void) tScale1;					\
									\
   gl_import_client_data( VB, VB->ctx->RenderFlags,			\
			  (VB->ClipOrMask				\
			   ? VEC_WRITABLE | VEC_GOOD_STRIDE		\
			   : VEC_GOOD_STRIDE) );			\
									\
   tc0 = VB->TexCoordPtr[fxMesa->tmu_source[0]]->data;			\
   tc1 = VB->TexCoordPtr[fxMesa->tmu_source[1]]->data;			\
									\
   v = &(TDFX_DRIVER_DATA(VB)->verts[start]);				\
									\
   if ( VB->ClipOrMask == 0 ) {						\
      for ( i = start ; i < end ; i++, v++ ) {				\
	 win;								\
	 col;								\
	 fog;								\
	 tex0;								\
	 tex1;								\
      }									\
   } else {								\
      for ( i = start ; i < end ; i++, v++ ) {				\
	 if ( VB->ClipMask[i] == 0 ) {					\
	    win;							\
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
   fprintf( stderr, "tdfxRasterSetup(): invalid setup function\n" );
}

typedef void (*setupFunc)( struct vertex_buffer *, GLuint, GLuint );

static setupFunc setup_func[0x40];


void tdfxDDSetupInit( void )
{
   int i;

   for (i = 0; i < 0x40; i++) setup_func[i] = rs_invalid;

   /* Functions to build vertices from scratch */
   setup_func[TDFX_WIN_BIT|TDFX_TEX0_BIT] = rs_wt0;
   setup_func[TDFX_WIN_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_wt0t1;
   setup_func[TDFX_WIN_BIT|TDFX_FOG_BIT|TDFX_TEX0_BIT] = rs_wft0;
   setup_func[TDFX_WIN_BIT|TDFX_FOG_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_wft0t1;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT] = rs_wg;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_SPEC_BIT] = rs_wgs;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_TEX0_BIT] = rs_wgt0;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_wgt0t1;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT] = rs_wgst0;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_wgst0t1;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_FOG_BIT] = rs_wgf;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_SPEC_BIT] = rs_wgfs;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_TEX0_BIT] = rs_wgft0;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_wgft0t1;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT] = rs_wgfst0;
   setup_func[TDFX_WIN_BIT|TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_wgfst0t1;

   /* Repair functions */
   setup_func[TDFX_TEX0_BIT] = rs_t0;
   setup_func[TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_t0t1;
   setup_func[TDFX_FOG_BIT] = rs_f;
   setup_func[TDFX_FOG_BIT|TDFX_TEX0_BIT] = rs_ft0;
   setup_func[TDFX_FOG_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_ft0t1;
   setup_func[TDFX_RGBA_BIT] = rs_g;
   setup_func[TDFX_RGBA_BIT|TDFX_SPEC_BIT] = rs_gs;
   setup_func[TDFX_RGBA_BIT|TDFX_TEX0_BIT] = rs_gt0;
   setup_func[TDFX_RGBA_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_gt0t1;
   setup_func[TDFX_RGBA_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT] = rs_gst0;
   setup_func[TDFX_RGBA_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_gst0t1;
   setup_func[TDFX_RGBA_BIT|TDFX_FOG_BIT] = rs_gf;
   setup_func[TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_SPEC_BIT] = rs_gfs;
   setup_func[TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_TEX0_BIT] = rs_gft0;
   setup_func[TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_gft0t1;
   setup_func[TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT] = rs_gfst0;
   setup_func[TDFX_RGBA_BIT|TDFX_FOG_BIT|TDFX_SPEC_BIT|TDFX_TEX0_BIT|TDFX_TEX1_BIT] = rs_gfst0t1;
}


void tdfxPrintSetupFlags( char *msg, GLuint flags )
{
   fprintf( stderr, "%s: %d %s%s%s%s%s%s\n",
	    msg,
	    (int)flags,
	    (flags & TDFX_WIN_BIT)	? " xyzw," : "",
	    (flags & TDFX_RGBA_BIT)	? " rgba," : "",
	    (flags & TDFX_SPEC_BIT)	? " spec," : "",
	    (flags & TDFX_FOG_BIT)	? " fog," : "",
	    (flags & TDFX_TEX0_BIT)	? " tex-0," : "",
	    (flags & TDFX_TEX1_BIT)	? " tex-1," : "" );
}


/* ================================================================
 * Raster Setup
 */

void tdfxDDChooseRasterSetupFunc( GLcontext *ctx )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( ctx );
   int index = TDFX_WIN_BIT | TDFX_RGBA_BIT;
   int multitex = fxMesa->multitex;

   fxMesa->vertsize = 8;
   fxMesa->tmu_source[0] = 0;
   fxMesa->tmu_source[1] = 1;
   fxMesa->tex_dest[0] = TDFX_TEX0_BIT;
   fxMesa->tex_dest[1] = TDFX_TEX1_BIT;
   fxMesa->multitex = 0;

   if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 ) {
      index |= TDFX_TEX0_BIT;
   }

   if ( ctx->Texture.ReallyEnabled & ENABLE_TEX1 ) {
      if ( ctx->Texture.ReallyEnabled & ENABLE_TEX0 ) {
	 fxMesa->multitex = 1;
	 fxMesa->vertsize = 10;
	 index |= TDFX_TEX1_BIT;
      } else {
	 /* Just a funny way of doing single texturing.
	  */
	 fxMesa->tmu_source[0] = 1;
	 fxMesa->tex_dest[1] = TDFX_TEX0_BIT;
	 index |= TDFX_TEX0_BIT;
      }
   }

   if ( fxMesa->multitex != multitex ) {
      fxMesa->dirty |= TDFX_UPLOAD_VERTEX_LAYOUT;
   }

#if 0
   /* FIXME: Leave this in here for now, but separate specular should
    * cause a software fallback.  This is done in tdfxDDLightModelfv().
    */
   if ( ctx->Light.Model.ColorControl == GL_SEPARATE_SPECULAR_COLOR )
      index |= TDFX_SPEC_BIT;
#endif

   if ( ctx->Fog.Enabled )
      index |= TDFX_FOG_BIT;

   if ( TDFX_DEBUG & DEBUG_VERBOSE_MSG ) {
      tdfxPrintSetupFlags( "full setup function", index );
   }

   fxMesa->SetupIndex = index;

   ctx->Driver.RasterSetup = setup_func[index];
}

/* Check to see if vertices need repairing.
 */
void tdfxDDCheckPartialRasterSetup( GLcontext *ctx,
				    struct gl_pipeline_stage *d )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT(ctx);
   int tmp = fxMesa->SetupDone;

   d->type = 0;
   fxMesa->SetupDone = 0;	/* cleared if we return */

   if ( (ctx->Array.Summary & VERT_OBJ_ANY) == 0 )
      return;
   if ( ctx->IndirectTriangles )
      return;

   fxMesa->SetupDone = tmp;
}

/* Repair existing precalculated vertices with new data.
 */
void tdfxDDPartialRasterSetup( struct vertex_buffer *VB )
{
   tdfxContextPtr fxMesa = TDFX_CONTEXT( VB->ctx );
   GLuint new = VB->pipeline->new_outputs;
   GLuint available = VB->pipeline->outputs;
   GLuint index = 0;

   if ( new & VERT_WIN ) {
      new = available;
      index |= TDFX_WIN_BIT | TDFX_FOG_BIT;
   }

   if ( new & VERT_RGBA )
      index |= TDFX_RGBA_BIT | TDFX_SPEC_BIT;

   if ( new & VERT_TEX0_ANY )
      index |= TDFX_TEX0_BIT;

   if ( new & VERT_TEX1_ANY )
      index |= fxMesa->tex_dest[1];

   if ( new & VERT_FOG_COORD )
      index |= TDFX_FOG_BIT;

   fxMesa->SetupDone &= ~index;
   index &= fxMesa->SetupIndex;
   fxMesa->SetupDone |= index;

   if ( 0 )
      tdfxPrintSetupFlags( "partial setup function", index );

   if ( index )
      setup_func[index]( VB, VB->Start, VB->Count );
}

void tdfxDDDoRasterSetup( struct vertex_buffer *VB )
{
   GLcontext *ctx = VB->ctx;

   if ( VB->Type == VB_CVA_PRECALC ) {
      tdfxDDPartialRasterSetup( VB );
   } else if ( ctx->Driver.RasterSetup ) {
      ctx->Driver.RasterSetup( VB, VB->CopyStart, VB->Count );
   }
}


/* ================================================================
 * Device-specific Vertex Buffers
 */

void tdfxDDResizeVB( struct vertex_buffer *VB, GLuint size )
{
   tdfxVertexBufferPtr fxVB = TDFX_DRIVER_DATA(VB);

   while ( fxVB->size < size )
      fxVB->size *= 2;

   ALIGN_FREE( fxVB->vert_store );
   fxVB->vert_store = ALIGN_MALLOC( sizeof(tdfxVertex) * fxVB->size, 32 );
   if ( !fxVB->vert_store ) {
      fprintf( stderr, "Cannot allocate vertex store!  Exiting...\n" );
      exit( 1 );
   }

   fxVB->verts = (tdfxVertexPtr)fxVB->vert_store;

   gl_vector1ui_free( &fxVB->clipped_elements );
   gl_vector1ui_alloc( &fxVB->clipped_elements,
		       VEC_WRITABLE, fxVB->size, 32 );
   if ( !fxVB->clipped_elements.start ) {
      fprintf( stderr, "Cannot allocate clipped elements!  Exiting...\n" );
      exit( 1 );
   }

   ALIGN_FREE( VB->ClipMask );
   VB->ClipMask = (GLubyte *)ALIGN_MALLOC( sizeof(GLubyte) * fxVB->size, 32 );
   if ( !VB->ClipMask ) {
      fprintf( stderr, "Cannot allocate clipmask!  Exiting...\n" );
      exit( 1 );
   }
}

void tdfxDDResizeElts( struct vertex_buffer *VB, GLuint size )
{
#if 0
   tdfxVertexBufferPtr fxVB = TDFX_DRIVER_DATA(VB);

   if ( VB->Type == VB_CVA_PRECALC ) {
      while ( fxVB->elt_size < size )
	 fxVB->elt_size *= 2;

      ALIGN_FREE( fxVB->elts );
      fxVB->elts = ALIGN_MALLOC( sizeof(void *) * fxVB->elt_size, 32 );
      if ( !fxVB->elts ) {
	 fprintf( stderr, "Cannot allocate CVA elements!  Exiting...\n" );
	 exit( 1 );
      }
   }
#endif
}

void tdfxDDRegisterVB( struct vertex_buffer *VB )
{
   tdfxVertexBufferPtr fxVB;

   fxVB = (tdfxVertexBufferPtr) CALLOC( sizeof(*fxVB) );

   fxVB->size = VB->Size * 2;
   fxVB->vert_store = ALIGN_MALLOC( sizeof(tdfxVertex) * fxVB->size, 32 );
   if ( !fxVB->vert_store ) {
      fprintf( stderr, "Cannot allocate vertex store!  Exiting...\n" );
      exit( 1 );
   }

   fxVB->verts = (tdfxVertexPtr)fxVB->vert_store;

   gl_vector1ui_alloc( &fxVB->clipped_elements,
		       VEC_WRITABLE, fxVB->size, 32 );
   if ( !fxVB->clipped_elements.start ) {
      fprintf( stderr, "Cannot allocate clipped elements!  Exiting...\n" );
      exit( 1 );
   }

#if 0
   if ( VB->Type == VB_CVA_PRECALC ) {
      fxVB->elt_size = 16 * 1024;
      fxVB->elts = ALIGN_MALLOC( sizeof(void *) * fxVB->elt_size, 32 );
      if ( !fxVB->elts ) {
	 fprintf( stderr, "Cannot allocate CVA elements!  Exiting...\n" );
	 exit( 1 );
      }
   }
#endif

   ALIGN_FREE( VB->ClipMask );
   VB->ClipMask = (GLubyte *)ALIGN_MALLOC( sizeof(GLubyte) * fxVB->size, 32 );
   if ( !VB->ClipMask ) {
      fprintf( stderr, "Cannot allocate clipmask!  Exiting...\n" );
      exit( 1 );
   }

   VB->driver_data = fxVB;
}

void tdfxDDUnregisterVB( struct vertex_buffer *VB )
{
   tdfxVertexBufferPtr fxVB = TDFX_DRIVER_DATA(VB);

   if ( fxVB ) {
      if ( fxVB->vert_store ) ALIGN_FREE( fxVB->vert_store );
      if ( fxVB->elts ) ALIGN_FREE( fxVB->elts );
      gl_vector1ui_free( &fxVB->clipped_elements );
      FREE( fxVB );
      VB->driver_data = NULL;
   }
}
