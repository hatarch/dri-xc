/* $XFree86$ */
/**************************************************************************

Copyright 2000, 2001 ATI Technologies Inc., Ontario, Canada, and
                     Tungsten Graphics Inc., Cedar Park, Texas.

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
ATI, TUNGSTEN GRAPHICS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Keith Whitwell <keith@tungstengraphics.com>
 *
 */
#include "radeon_context.h"
#include "radeon_state.h"
#include "radeon_ioctl.h"
#include "radeon_tex.h"
#include "radeon_tcl.h"
#include "radeon_vtxfmt.h"

#include "api_noop.h"
#include "api_arrayelt.h"
#include "context.h"
#include "mem.h"
#include "mmath.h"
#include "mtypes.h"
#include "enums.h"
#include "glapi.h"
#include "colormac.h"
#include "light.h"
#include "state.h"
#include "vtxfmt.h"

#include "tnl/tnl.h"
#include "tnl/t_context.h"
#include "tnl/t_array_api.h"

/* Parameterization and other state for vertex engine.  
 */
static struct _vb {
   /* Keep these first: referenced from codegen templates:
    */
   int counter;
   void (*notify)( void );
   union { float f; int i; GLubyte ub4[4]; } vertex[15];

   GLcontext *context;		/* current context : Single thread only! */
   radeonContextPtr rmesa;	/* current context : Single thread only! */
   GLenum *prim;		/* &ctx->Driver.CurrentExecPrimitive */
   GLuint primflags;
   GLboolean installed;
   int *dmaptr;
   int vertex_size;

   GLubyte tmpcolor[4];

   float *normalptr;
   char *colorptr;		/* only doing ubyte color for now */
   float *texcoordptr[2];
   
   GLvertexformat vtxfmt;
} vb;


static void copy_to_current( GLcontext *ctx ) 
{
   COPY_3V( ctx->Current.Normal, vb.normalptr );

   ctx->Current.Color[0] = UBYTE_TO_FLOAT( (int)vb.colorptr[0] );
   ctx->Current.Color[1] = UBYTE_TO_FLOAT( (int)vb.colorptr[1] );
   ctx->Current.Color[2] = UBYTE_TO_FLOAT( (int)vb.colorptr[2] );
   ctx->Current.Color[3] = UBYTE_TO_FLOAT( (int)vb.colorptr[3] );

   ctx->Current.Texcoord[0][0] = vb.texcoordptr[0][0];
   ctx->Current.Texcoord[0][1] = vb.texcoordptr[0][1];
   ctx->Current.Texcoord[0][2] = 0.0F;
   ctx->Current.Texcoord[0][3] = 1.0F;

   ctx->Current.Texcoord[1][0] = vb.texcoordptr[1][0];
   ctx->Current.Texcoord[1][1] = vb.texcoordptr[1][1];
   ctx->Current.Texcoord[1][2] = 0.0F;
   ctx->Current.Texcoord[1][3] = 1.0F;

   ctx->Driver.NeedFlush &= ~FLUSH_UPDATE_CURRENT;
}

static void copy_from_current( GLcontext *ctx )
{
   assert(!(ctx->Driver.NeedFlush & FLUSH_UPDATE_CURRENT));

   vb.normalptr[0] = ctx->Current.Normal[0];
   vb.normalptr[1] = ctx->Current.Normal[1];
   vb.normalptr[2] = ctx->Current.Normal[2];

#define FLOAT_TO_UBYTE(i) (GLubyte)((i)*255.0)
   vb.colorptr[0] = FLOAT_TO_UBYTE( ctx->Current.Color[0] );
   vb.colorptr[1] = FLOAT_TO_UBYTE( ctx->Current.Color[1] );
   vb.colorptr[2] = FLOAT_TO_UBYTE( ctx->Current.Color[2] );
   vb.colorptr[3] = FLOAT_TO_UBYTE( ctx->Current.Color[3] );

   vb.texcoordptr[0][0] = ctx->Current.Texcoord[0][0];
   vb.texcoordptr[0][1] = ctx->Current.Texcoord[0][1];

   vb.texcoordptr[1][0] = ctx->Current.Texcoord[1][0];
   vb.texcoordptr[1][1] = ctx->Current.Texcoord[1][1];
}


static void erase_vertex( void )
{
   vb.dmaptr -= vb.vertex_size;
   vb.counter = 1;
}

static void emit_line_loop_elts( void )
{
}

static void emit_quad_elts( void )
{
}


static void emit_last_prim( radeonContextPtr rmesa )
{
   GLuint nr = ((GLuint)vb.dmaptr - rmesa->dma.low) / rmesa->vertex_size * 4;
   GLuint hwprim;

   /* Do we need to back out one or more vertices to finish on a good
    * number for the primitive?  (Don't update vb as copying will
    * reference this)
    */
   switch (vb.prim[0]) {
   case GL_POINTS:
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_POINT;
      break;

   case GL_LINES:
      if (nr < 2) return;
      nr -= nr%2;
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_LINE;
      break;

   case GL_LINE_STRIP:
      if (nr < 2) return;
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_LINE_STRIP;
      break;

   case GL_LINE_LOOP:
      if (nr < 2) return;
      emit_line_loop_elts();
      return;

   case GL_TRIANGLES:
      if (nr < 3) return;
      nr -= nr%3;
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_LIST;
      break;

   case GL_TRIANGLE_STRIP:
      if (nr < 3) return;
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_STRIP; 
      break;

   case GL_TRIANGLE_FAN:
      if (nr < 3) return;
      break;

   case GL_QUADS:
      if (nr < 4) return;
      nr -= nr%4;
      emit_quad_elts();
      return;
      
   case GL_QUAD_STRIP:
      if (nr < 4) return;
      nr -= nr%2;
      break;

   default:
      return;
   }

   rmesa->dma.high = rmesa->dma.last_prim + nr * rmesa->vertex_size;
   RADEON_NEWPRIM( rmesa );
}

static void copy_vertex( radeonContextPtr rmesa, GLuint n, GLfloat *dst )
{
   GLuint i;
   GLfloat *src = (GLfloat *)(rmesa->dma.last_prim + 
			      n * rmesa->vertex_size * 4);

   for (i = 0 ; i < vb.vertex_size; i++) 
      dst[i] = src[i];
}

static GLuint copy_dma_verts( radeonContextPtr rmesa, GLfloat (*tmp)[15] )
{
   GLuint ovf, i;
   GLuint nr;
   
   nr = (rmesa->dma.low - rmesa->dma.last_prim) / (rmesa->vertex_size * 4);

   switch( vb.prim[0] )
   {
   case GL_POINTS:
      return 0;
   case GL_LINES:
      ovf = nr%2;
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   case GL_TRIANGLES:
      ovf = nr%3;
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   case GL_QUADS:
      ovf = nr%4;
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   case GL_LINE_STRIP:
      copy_vertex( rmesa, nr, tmp[0] );
      return 1;
   case GL_LINE_LOOP:
   case GL_TRIANGLE_FAN:
   case GL_POLYGON:
      copy_vertex( rmesa, 0, tmp[0] );
      copy_vertex( rmesa, nr, tmp[1] );
      return 2;
   case GL_TRIANGLE_STRIP:
   case GL_QUAD_STRIP:
      copy_vertex( rmesa, nr-1, tmp[0] );
      copy_vertex( rmesa, nr, tmp[1] );
      return 2;
   default:
      return 0;
   }
}

static void VFMT_FALLBACK_OUTSIDE_BEGIN_END( void )
{
   GLcontext *ctx = vb.context;
   ctx->Driver.CurrentExecPrimitive = GL_POLYGON+1;
   copy_to_current( ctx );
   _tnl_wakeup_exec( ctx );
}


static void VFMT_FALLBACK( void )
{
   GLcontext *ctx = vb.context;
   radeonContextPtr rmesa = vb.rmesa;
   GLfloat tmp[3][15];
   GLuint i;
   GLuint ind = rmesa->vertex_format;
   GLuint nrverts;

   if (vb.prim[0] == GL_POLYGON+1) {
      VFMT_FALLBACK_OUTSIDE_BEGIN_END();
      return;
   }

   /* Copy vertices out of dma:
    */
   nrverts = copy_dma_verts( rmesa, tmp );

   /* Finish the prim at this point:
    */
   emit_last_prim( rmesa );

   /* Update ctx->Driver.CurrentExecPrimitive and swap in swtnl.  If
    * this was the first vertex of the primitive, replay the Begin as
    * well.
    */
   if (rmesa->dma.last_prim == (int)vb.dmaptr) {
      ctx->Driver.CurrentExecPrimitive = GL_POLYGON+1;
      _tnl_wakeup_exec( ctx );
      glBegin( vb.prim[0] );
   } 
   else {
      ctx->Driver.CurrentExecPrimitive = vb.prim[0];
      _tnl_wakeup_exec( ctx );
   }
   
   /* Replay saved vertices
    */
   for (i = 0 ; i < nrverts; i++) {
      GLuint offset = 3;
      if (ind & RADEON_CP_VC_FRMT_N0) {
	 glNormal3fv( &tmp[i][offset] ); 
	 offset += 3;
      }
      if (ind & RADEON_CP_VC_FRMT_PKCOLOR) {
	 glColor4ubv( (GLubyte *)&tmp[i][offset] ); 
	 offset++;
      }
      if (ind & RADEON_CP_VC_FRMT_ST0) {
	 glTexCoord2fv( &tmp[i][offset] ); 
	 offset += 2;
      }
      if (ind & RADEON_CP_VC_FRMT_ST1) {
	 glMultiTexCoord2fvARB( GL_TEXTURE1_ARB, &tmp[i][offset] );
	 offset += 2;
      }
      glVertex3fv( &tmp[i][0] );
   }

   /* Replay current vertex
    */
   if (ind & RADEON_CP_VC_FRMT_N0) 
      glNormal3fv( vb.normalptr );

   if (ind & RADEON_CP_VC_FRMT_PKCOLOR) 
      glColor4ubv( vb.colorptr );

   if (ind & RADEON_CP_VC_FRMT_ST0) 
      glTexCoord2fv( vb.texcoordptr[0] );

   if (ind & RADEON_CP_VC_FRMT_ST1) 
      glMultiTexCoord2fvARB( GL_TEXTURE1_ARB, vb.texcoordptr[1] );
}



static void wrap_buffer( void )
{
   radeonContextPtr rmesa = vb.rmesa;
   GLfloat tmp[3][15];
   GLuint i, nrverts;

   /* Copy vertices out of dma:
    */
   nrverts = copy_dma_verts( rmesa, tmp );

   /* Finish the prim at this point:
    */
   emit_last_prim( rmesa );

   /* Get new buffer
    */
   radeonRefillCurrentDmaRegion( rmesa );

   /* Reemit saved vertices
    */
   for (i = 0 ; i < nrverts; i++) {
      memcpy( vb.dmaptr, tmp[i], vb.vertex_size * 4 );
      vb.dmaptr += vb.vertex_size;
   }

   /* Reset counter
    */
   vb.counter = (rmesa->dma.high - rmesa->dma.low) / (rmesa->vertex_size * 4);
   vb.counter -= vb.counter & 1;
   vb.notify = wrap_buffer;
}


/* Called when rmesa->vertex_format changes
 */
static GLboolean check_vtx_fmt( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint ind = rmesa->vertex_format;

   if (ctx->Driver.NeedFlush & FLUSH_UPDATE_CURRENT) 
      copy_to_current( ctx );
   
   if (ind & (RADEON_CP_VC_FRMT_W0|RADEON_CP_VC_FRMT_Q0)) 
      return GL_FALSE;

   if ((ind & RADEON_CP_VC_FRMT_ST0) && ctx->Current.Texcoord[0][2] != 0.0F) 
      return GL_FALSE;

   if ((ind & RADEON_CP_VC_FRMT_ST1) && ctx->Current.Texcoord[1][2] != 0.0F) 
      return GL_FALSE;


   vb.vertex_size = 3;
   vb.prim = &ctx->Driver.CurrentExecPrimitive;

   if (ind & RADEON_CP_VC_FRMT_N0) {
      vb.normalptr = &vb.vertex[vb.vertex_size].f;
      COPY_3V( ctx->Current.Color, vb.normalptr );
      vb.vertex_size += 3;
   }
   else
      vb.normalptr = ctx->Current.Normal;

   if (ind & RADEON_CP_VC_FRMT_PKCOLOR) {
      vb.colorptr = &vb.vertex[vb.vertex_size].ub4[0];
      UNCLAMPED_FLOAT_TO_RGB_CHAN( vb.colorptr, ctx->Current.Color );
      vb.vertex_size += 1;
   } else {
      vb.colorptr = vb.tmpcolor;
      UNCLAMPED_FLOAT_TO_RGB_CHAN( vb.colorptr, ctx->Current.Color );
   }
   
   if (ind & RADEON_CP_VC_FRMT_ST0) {
      vb.texcoordptr[0] = &vb.vertex[vb.vertex_size].f;
      COPY_2V( ctx->Current.Texcoord[0], vb.texcoordptr[0] );
      vb.vertex_size += 2;
   } else
      vb.texcoordptr[0] = ctx->Current.Texcoord[0];

   if (ind & RADEON_CP_VC_FRMT_ST1) {
      vb.texcoordptr[1] = &vb.vertex[vb.vertex_size].f;
      COPY_2V( ctx->Current.Texcoord[1], vb.texcoordptr[1] );
      vb.vertex_size += 2;
   } else
      vb.texcoordptr[1] = ctx->Current.Texcoord[1];

   RADEON_NEWPRIM(rmesa);

   if (rmesa->dma.low <= rmesa->dma.high + 12*rmesa->vertex_size*4)
      radeonRefillCurrentDmaRegion( rmesa );

   vb.dmaptr = (int *)(rmesa->dma.low + rmesa->dma.address);
   vb.counter = 1;
   vb.notify = erase_vertex;
   
   assert(vb.vertex_size = rmesa->vertex_size);
   return GL_TRUE;
}

static void radeonFlushVertices( GLcontext *ctx, GLuint flags )
{
   if (flags & FLUSH_UPDATE_CURRENT)
      copy_to_current( ctx );
}

void radeonUpdateVtxFmt( GLcontext *ctx )
{
   if (check_vtx_fmt( ctx )) {
      if (!vb.installed) {
	 _mesa_install_exec_vtxfmt( ctx, &vb.vtxfmt );
	 vb.installed = GL_TRUE;
	 ctx->Driver.NeedFlush |= FLUSH_UPDATE_CURRENT;
	 ctx->Driver.FlushVertices = radeonFlushVertices;
      }
   } 
   else {
      if (vb.installed) {
	 _tnl_wakeup_exec( ctx );
	 vb.installed = GL_FALSE;
      }
   }      
}


static void radeon_Vertex3f( GLfloat x, GLfloat y, GLfloat z )
{
   int i;

   *vb.dmaptr++ = *(int *)&x;
   *vb.dmaptr++ = *(int *)&y;
   *vb.dmaptr++ = *(int *)&z;

   for (i = 3; i < vb.vertex_size; i++)
      *vb.dmaptr++ = vb.vertex[i].i;
   
   if (--vb.counter == 0)
      vb.notify();
}


static void radeon_Vertex3fv( const GLfloat *v )
{
   int i;

   *vb.dmaptr++ = *(int *)&v[0];
   *vb.dmaptr++ = *(int *)&v[1];
   *vb.dmaptr++ = *(int *)&v[2];

   for (i = 3; i < vb.vertex_size; i++)
      *vb.dmaptr++ = vb.vertex[i].i;
   
   if (--vb.counter == 0)
      vb.notify();
}


static void radeon_Vertex2f( GLfloat x, GLfloat y )
{
   int i;

   *vb.dmaptr++ = *(int *)&x;
   *vb.dmaptr++ = *(int *)&y;
   *vb.dmaptr++ = 0;

   for (i = 3; i < vb.vertex_size; i++)
      *vb.dmaptr++ = *(int *)&vb.vertex[i];
   
   if (--vb.counter == 0)
      vb.notify();
}


static void radeon_Vertex2fv( const GLfloat *v )
{
   int i;

   *vb.dmaptr++ = *(int *)&v[0];
   *vb.dmaptr++ = *(int *)&v[1];
   *vb.dmaptr++ = 0;

   for (i = 3; i < vb.vertex_size; i++)
      *vb.dmaptr++ = vb.vertex[i].i;
   
   if (--vb.counter == 0)
      vb.notify();
}



static void radeon_Color3ub( GLubyte r, GLubyte g, GLubyte b )
{
   GLubyte *dest = vb.colorptr;
   dest[0] = r;
   dest[1] = g;
   dest[2] = b;
   dest[3] = 0xff;
}

static void radeon_Color3ubv( const GLubyte *v )
{
   GLubyte *dest = vb.colorptr;
   dest[0] = v[0];
   dest[1] = v[1];
   dest[2] = v[2];
   dest[3] = 0xff;
}

static void radeon_Color4ub( GLubyte r, GLubyte g, GLubyte b, GLubyte a )
{
   GLubyte *dest = vb.colorptr;
   dest[0] = r;
   dest[1] = g;
   dest[2] = b;
   dest[3] = a;
}

static void radeon_Color4ubv( const GLubyte *v )
{
   GLubyte *dest = vb.colorptr;
   *(int *)dest = *(int *)v;
}


static void radeon_Color3f( GLfloat r, GLfloat g, GLfloat b )
{
   GLubyte tmp[4];
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[0], r );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[1], g );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[2], b );
   tmp[3] = 255;
   radeon_Color4ubv( tmp );
}

static void radeon_Color3fv( const GLfloat *v )
{
   GLubyte tmp[4];
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[0], v[0] );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[1], v[1] );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[2], v[2] );
   tmp[3] = 255;
   radeon_Color4ubv( tmp );
}

static void radeon_Color4f( GLfloat r, GLfloat g, GLfloat b, GLfloat a )
{
   GLubyte tmp[4];
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[0], r );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[1], g );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[2], b );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[3], a );
   radeon_Color4ubv( tmp );
}

static void radeon_Color4fv( const GLfloat *v )
{
   GLubyte tmp[4];
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[0], v[0] );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[1], v[1] );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[2], v[2] );
   UNCLAMPED_FLOAT_TO_UBYTE( tmp[3], v[3] );
   radeon_Color4ubv( tmp );
}



/* Normal
 */
static void radeon_Normal3f( GLfloat n0, GLfloat n1, GLfloat n2 )
{
   GLfloat *dest = vb.normalptr;
   dest[0] = n0;
   dest[1] = n1;
   dest[2] = n2;
}

static void radeon_Normal3fv( const GLfloat *v )
{
   GLfloat *dest = vb.normalptr;
   dest[0] = v[0];
   dest[1] = v[1];
   dest[2] = v[2];
}


/* TexCoord
 */
static void radeon_TexCoord1f( GLfloat s )
{
   GLfloat *dest = vb.texcoordptr[0];
   dest[0] = s;
   dest[1] = 0;
}

static void radeon_TexCoord1fv( const GLfloat *v )
{
   GLfloat *dest = vb.texcoordptr[0];
   dest[0] = v[0];
   dest[1] = 0;
}

static void radeon_TexCoord2f( GLfloat s, GLfloat t )
{
   GLfloat *dest = vb.texcoordptr[0];
   dest[0] = s;
   dest[1] = t;
}

static void radeon_TexCoord2fv( const GLfloat *v )
{
   GLfloat *dest = vb.texcoordptr[0];
   dest[0] = v[0];
   dest[1] = v[1];
}


/* MultiTexcoord
 */
static void radeon_MultiTexCoord1fARB( GLenum target, GLfloat s  )
{
   GLfloat *dest = vb.texcoordptr[(target - GL_TEXTURE0_ARB)&1];
   dest[0] = s;
   dest[1] = 0;
}

static void radeon_MultiTexCoord1fvARB( GLenum target, const GLfloat *v )
{
   GLfloat *dest = vb.texcoordptr[(target - GL_TEXTURE0_ARB)&1];
   dest[0] = v[0];
   dest[1] = 0;
}

static void radeon_MultiTexCoord2fARB( GLenum target, GLfloat s, GLfloat t )
{
   GLfloat *dest = vb.texcoordptr[(target - GL_TEXTURE0_ARB)&1];
   dest[0] = s;
   dest[1] = t;
}

static void radeon_MultiTexCoord2fvARB( GLenum target, const GLfloat *v )
{
   GLfloat *dest = vb.texcoordptr[(target - GL_TEXTURE0_ARB)&1];
   dest[0] = v[0];
   dest[1] = v[1];
}




/* Materials:
 */
static void radeon_Materialfv( GLenum face, GLenum pname, 
			       const GLfloat *params )
{
   if (vb.prim[0] != GL_POLYGON+1) {
      VFMT_FALLBACK();
      glMaterialfv( face, pname, params );
      return;
   }
   _mesa_noop_Materialfv( face, pname, params );
   radeonUpdateMaterial( vb.context );
}


/* Begin/End
 */
static void radeon_Begin( GLenum mode )
{
   GLcontext *ctx = vb.context;
   radeonContextPtr rmesa = vb.rmesa;
   
   if (mode > GL_POLYGON) {
      _mesa_error( ctx, GL_INVALID_ENUM, "glBegin" );
      return;
   }
   if (vb.prim[0] != GL_POLYGON+1) {
      _mesa_error( ctx, GL_INVALID_OPERATION, "glBegin" );
      return;
   }
   if (ctx->NewState) 
      _mesa_update_state( ctx );

   if (rmesa->NewGLState)
      radeonValidateState( ctx );

   if (!vb.installed) {
      glBegin( mode );
      return;
   }
   
   /* Need to arrange to save vertices here?  Or always copy from dma (yuk)?
    */
   vb.prim[0] = mode;
   vb.primflags = PRIM_BEGIN;

   if (rmesa->dma.low <= rmesa->dma.high + 12*rmesa->vertex_size*4)
      radeonRefillCurrentDmaRegion( rmesa );

   vb.dmaptr = (int *)(rmesa->dma.address + rmesa->dma.low);
   vb.counter = (rmesa->dma.high - rmesa->dma.low) / (rmesa->vertex_size * 4);
   vb.counter -= vb.counter & 1;
   vb.notify = wrap_buffer;
}



static void radeon_End( void )
{
   radeonContextPtr rmesa = vb.rmesa;
   GLcontext *ctx = vb.context;

   if (vb.prim[0] == GL_POLYGON+1) {
      _mesa_error( ctx, GL_INVALID_OPERATION, "glEnd" );
      return;
   }
	  
   emit_last_prim( rmesa );
   vb.prim[0] = GL_POLYGON+1;
   vb.counter = 1;
   vb.notify = erase_vertex;
}


/* Fallback on difficult entrypoints:
 */
#define PRE_LOOPBACK( FUNC ) VFMT_FALLBACK()
#define TAG(x) radeon_fallback_##x
#include "vtxfmt_tmp.h"



void radeonInitTnlModule( GLcontext *ctx )
{
   GLvertexformat *vfmt = &(vb.vtxfmt);

   MEMSET( vfmt, 0, sizeof(GLvertexformat) );

   /* Handled fully in supported states:
    */
   vfmt->ArrayElement = _ae_loopback_array_elt;	        /* generic helper */
   vfmt->Rectf = _mesa_noop_Rectf;			/* generic helper */
   vfmt->Color3f = radeon_Color3f;
   vfmt->Color3fv = radeon_Color3fv;
   vfmt->Color3ub = radeon_Color3ub;
   vfmt->Color3ubv = radeon_Color3ubv;
   vfmt->Color4f = radeon_Color4f;
   vfmt->Color4fv = radeon_Color4fv;
   vfmt->Color4ub = radeon_Color4ub;
   vfmt->Color4ubv = radeon_Color4ubv;
   vfmt->Materialfv = radeon_Materialfv;
   vfmt->MultiTexCoord1fARB = radeon_MultiTexCoord1fARB;
   vfmt->MultiTexCoord1fvARB = radeon_MultiTexCoord1fvARB;
   vfmt->MultiTexCoord2fARB = radeon_MultiTexCoord2fARB;
   vfmt->MultiTexCoord2fvARB = radeon_MultiTexCoord2fvARB;
   vfmt->Normal3f = radeon_Normal3f;
   vfmt->Normal3fv = radeon_Normal3fv;
   vfmt->TexCoord1f = radeon_TexCoord1f;
   vfmt->TexCoord1fv = radeon_TexCoord1fv;
   vfmt->TexCoord2f = radeon_TexCoord2f;
   vfmt->TexCoord2fv = radeon_TexCoord2fv;
   vfmt->Vertex2f = radeon_Vertex2f;
   vfmt->Vertex2fv = radeon_Vertex2fv;
   vfmt->Vertex3f = radeon_Vertex3f;
   vfmt->Vertex3fv = radeon_Vertex3fv;
   vfmt->Begin = radeon_Begin;
   vfmt->End = radeon_End;

   /* Use the swtnl versions 
    * (this is ok as long as we keep calling _tnl_InvalidateState).
    */
   vfmt->DrawArrays = _tnl_DrawArrays;
   vfmt->DrawElements = _tnl_DrawElements;
   vfmt->DrawRangeElements = _tnl_DrawRangeElements; 


   /* Not active in supported states; just keep ctx->Current uptodate:
    */
   vfmt->SecondaryColor3ubEXT = _mesa_noop_SecondaryColor3ubEXT;
   vfmt->SecondaryColor3ubvEXT = _mesa_noop_SecondaryColor3ubvEXT;
   vfmt->SecondaryColor3fEXT = _mesa_noop_SecondaryColor3fEXT;
   vfmt->SecondaryColor3fvEXT = _mesa_noop_SecondaryColor3fvEXT;
   vfmt->FogCoordfvEXT = _mesa_noop_FogCoordfvEXT;
   vfmt->FogCoordfEXT = _mesa_noop_FogCoordfEXT;
   vfmt->EdgeFlag = _mesa_noop_EdgeFlag;
   vfmt->EdgeFlagv = _mesa_noop_EdgeFlagv;
   vfmt->Indexi = _mesa_noop_Indexi;
   vfmt->Indexiv = _mesa_noop_Indexiv;


   /* Active but unsupported -- fallback if we receive these:
    */
   vfmt->CallList = radeon_fallback_CallList;
   vfmt->EvalCoord1f = radeon_fallback_EvalCoord1f;
   vfmt->EvalCoord1fv = radeon_fallback_EvalCoord1fv;
   vfmt->EvalCoord2f = radeon_fallback_EvalCoord2f;
   vfmt->EvalCoord2fv = radeon_fallback_EvalCoord2fv;
   vfmt->EvalMesh1 = radeon_fallback_EvalMesh1;
   vfmt->EvalMesh2 = radeon_fallback_EvalMesh2;
   vfmt->EvalPoint1 = radeon_fallback_EvalPoint1;
   vfmt->EvalPoint2 = radeon_fallback_EvalPoint2;
   vfmt->TexCoord3f = radeon_fallback_TexCoord3f;
   vfmt->TexCoord3fv = radeon_fallback_TexCoord3fv;
   vfmt->TexCoord4f = radeon_fallback_TexCoord4f;
   vfmt->TexCoord4fv = radeon_fallback_TexCoord4fv;
   vfmt->MultiTexCoord3fARB = radeon_fallback_MultiTexCoord3fARB;
   vfmt->MultiTexCoord3fvARB = radeon_fallback_MultiTexCoord3fvARB;
   vfmt->MultiTexCoord4fARB = radeon_fallback_MultiTexCoord4fARB;
   vfmt->MultiTexCoord4fvARB = radeon_fallback_MultiTexCoord4fvARB;
   vfmt->Vertex4f = radeon_fallback_Vertex4f;
   vfmt->Vertex4fv = radeon_fallback_Vertex4fv;

   (void)radeon_fallback_vtxfmt;
}

