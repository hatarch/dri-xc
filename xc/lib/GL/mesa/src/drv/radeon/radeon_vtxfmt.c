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

struct _vb vb;

static void count_func( const char *name,  struct dynfn *l )
{
   int i = 0;
   struct dynfn *f;
   foreach (f, l) i++;
   if (i) fprintf(stderr, "%s: %d\n", name, i );
}

static void count_funcs( void )
{
   count_func( "Vertex2f", &vb.dfn_cache.Vertex2f );
   count_func( "Vertex2fv", &vb.dfn_cache.Vertex2fv );
   count_func( "Vertex3f", &vb.dfn_cache.Vertex3f );
   count_func( "Vertex3fv", &vb.dfn_cache.Vertex3fv );
   count_func( "Color4ub", &vb.dfn_cache.Color4ub );
   count_func( "Color4ubv", &vb.dfn_cache.Color4ubv );
   count_func( "Color3ub", &vb.dfn_cache.Color3ub );
   count_func( "Color3ubv", &vb.dfn_cache.Color3ubv );
   count_func( "Color4f", &vb.dfn_cache.Color4f );
   count_func( "Color4fv", &vb.dfn_cache.Color4fv );
   count_func( "Color3f", &vb.dfn_cache.Color3f );
   count_func( "Color3fv", &vb.dfn_cache.Color3fv );
   count_func( "Normal3f", &vb.dfn_cache.Normal3f );
   count_func( "Normal3fv", &vb.dfn_cache.Normal3fv );
   count_func( "TexCoord2f", &vb.dfn_cache.TexCoord2f );
   count_func( "TexCoord2fv", &vb.dfn_cache.TexCoord2fv );
   count_func( "TexCoord1f", &vb.dfn_cache.TexCoord1f );
   count_func( "TexCoord1fv", &vb.dfn_cache.TexCoord1fv );
   count_func( "MultiTexCoord2fARB", &vb.dfn_cache.MultiTexCoord2fARB );
   count_func( "MultiTexCoord2fvARB", &vb.dfn_cache.MultiTexCoord2fvARB );
   count_func( "MultiTexCoord1fARB", &vb.dfn_cache.MultiTexCoord1fARB );
   count_func( "MultiTexCoord1fvARB", &vb.dfn_cache.MultiTexCoord1fvARB );
}


void radeon_copy_to_current( GLcontext *ctx ) 
{
   assert(ctx->Driver.NeedFlush & FLUSH_UPDATE_CURRENT);

   if (vb.vertex_format & RADEON_CP_VC_FRMT_N0) {
      ctx->Current.Normal[0] = vb.normalptr[0];
      ctx->Current.Normal[1] = vb.normalptr[1];
      ctx->Current.Normal[2] = vb.normalptr[2];
   }

   if (vb.vertex_format & RADEON_CP_VC_FRMT_PKCOLOR) {
      ctx->Current.Color[0] = UBYTE_TO_FLOAT( vb.ubytecolorptr[0] );
      ctx->Current.Color[1] = UBYTE_TO_FLOAT( vb.ubytecolorptr[1] );
      ctx->Current.Color[2] = UBYTE_TO_FLOAT( vb.ubytecolorptr[2] );
      ctx->Current.Color[3] = UBYTE_TO_FLOAT( vb.ubytecolorptr[3] );
   } 
   
   if (vb.vertex_format & RADEON_CP_VC_FRMT_FPCOLOR) {
      ctx->Current.Color[0] = vb.floatcolorptr[0];
      ctx->Current.Color[1] = vb.floatcolorptr[1];
      ctx->Current.Color[2] = vb.floatcolorptr[2];
   }

   if (vb.vertex_format & RADEON_CP_VC_FRMT_FPALPHA)
      ctx->Current.Color[3] = vb.floatcolorptr[3];
      
   if (vb.vertex_format & RADEON_CP_VC_FRMT_ST0) {
      ctx->Current.Texcoord[0][0] = vb.texcoordptr[0][0];
      ctx->Current.Texcoord[0][1] = vb.texcoordptr[0][1];
      ctx->Current.Texcoord[0][2] = 0.0F;
      ctx->Current.Texcoord[0][3] = 1.0F;
   }

   if (vb.vertex_format & RADEON_CP_VC_FRMT_ST1) {
      ctx->Current.Texcoord[1][0] = vb.texcoordptr[1][0];
      ctx->Current.Texcoord[1][1] = vb.texcoordptr[1][1];
      ctx->Current.Texcoord[1][2] = 0.0F;
      ctx->Current.Texcoord[1][3] = 1.0F;
   }

   ctx->Driver.NeedFlush &= ~FLUSH_UPDATE_CURRENT;
}


static void erase_vertex( void )
{
   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);
   vb.dmaptr -= vb.vertex_size;
   vb.counter = 1;
   vb.initial_counter = vb.counter;
}

static void set_primitive( GLcontext *ctx, GLenum prim )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint se_cntl = (rmesa->hw.set.cmd[SET_SE_CNTL] &
		     ~RADEON_FLAT_SHADE_VTX_LAST);

   if (prim == GL_POLYGON && (ctx->_TriangleCaps & DD_FLATSHADE)) 
      se_cntl |= RADEON_FLAT_SHADE_VTX_0;
   else
      se_cntl |= RADEON_FLAT_SHADE_VTX_LAST;

   if (se_cntl != rmesa->hw.set.cmd[SET_SE_CNTL]) {
      RADEON_STATECHANGE( rmesa, set );
      rmesa->hw.set.cmd[SET_SE_CNTL] = se_cntl;
   }
}


static void emit_last_prim( radeonContextPtr rmesa )
{
   GLuint nr = vb.initial_counter - vb.counter;
   GLuint prim = vb.prim[0];
   GLuint hwprim;

   vb.initial_counter = vb.counter; /* mark vertices as fired */

   /* Do we need to back out one or more vertices to finish on a good
    * number for the primitive?  (Don't update vb as copying will
    * reference this)
    */
   switch (prim) {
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
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_LINE_STRIP; /* bogus */
      break;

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
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_FAN; 
      break;

   case GL_QUADS:
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_LINE; /* bogus */
      if (nr < 4) return;
      nr -= nr%4;
      break;
      
   case GL_QUAD_STRIP:
      if (nr < 4) return;
      nr -= nr%2;
      hwprim = RADEON_CP_VC_CNTL_PRIM_TYPE_TRI_STRIP; 
      break;

   default:
      return;
   }

   if (RADEON_DEBUG & (DEBUG_VFMT|DEBUG_PRIMS))
      fprintf(stderr, "%s: prim %x nrverts %d vertsize %d\n", 
	      __FUNCTION__, hwprim, nr, vb.vertex_size);

   set_primitive( rmesa->glCtx, prim );
   
   radeonEmitVertexAOS( rmesa,
			vb.vertex_size,
			(rmesa->dri.agp_buffer_offset +
			 rmesa->dma.current.buf->buf->idx * 
			 RADEON_BUFFER_SIZE +
			 rmesa->dma.current.start));

   radeonEmitVbufPrim( rmesa,
		       vb.vertex_format,
		       hwprim | RADEON_CP_VC_CNTL_TCL_ENABLE,
		       nr );

   /* Don't do any alignment stuff here as that would screw up
    * vb.dmaptr. 
    */
   rmesa->dma.current.ptr = 
      rmesa->dma.current.start += nr * vb.vertex_size * 4; 
}

static void radeon_vfmt_dma_flush( radeonContextPtr rmesa )
{
   /* Nothing to do yet as we always fire primitives on glEnd.
    */
   assert( vb.counter == vb.initial_counter );
   rmesa->dma.flush = 0;
}

static void copy_vertex( radeonContextPtr rmesa, GLuint n, GLfloat *dst )
{
   GLuint i;
   GLfloat *src = (GLfloat *)(rmesa->dma.current.address + 
			      rmesa->dma.current.ptr + 
			      n * vb.vertex_size * 4);

   if (RADEON_DEBUG & DEBUG_VFMT) 
      fprintf(stderr, "copy_vertex %d\n", n);

   for (i = 0 ; i < vb.vertex_size; i++) {
      dst[i] = src[i];
   }
}

/* NOTE: This actually reads the copied vertices back from uncached
 * memory.  Could also use the counter/notify mechanism to populate
 * tmp on the fly as vertices are generated.  
 */
static GLuint copy_dma_verts( radeonContextPtr rmesa, GLfloat (*tmp)[15] )
{
   GLuint ovf, i;
   GLuint nr = vb.initial_counter - vb.counter;

   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);

   switch( vb.prim[0] )
   {
   case GL_POINTS:
      return 0;
   case GL_LINES:
      ovf = nr&1;
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   case GL_TRIANGLES:
      ovf = nr%3;
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   case GL_QUADS:
      ovf = nr&3;
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   case GL_LINE_STRIP:
      if (nr == 0) 
	 return 0;
      copy_vertex( rmesa, nr-1, tmp[0] );
      return 1;
   case GL_LINE_LOOP:
   case GL_TRIANGLE_FAN:
   case GL_POLYGON:
      if (nr == 0) 
	 return 0;
      else if (nr == 1) {
	 copy_vertex( rmesa, 0, tmp[0] );
	 return 1;
      } else {
	 copy_vertex( rmesa, 0, tmp[0] );
	 copy_vertex( rmesa, nr-1, tmp[1] );
	 return 2;
      }
   case GL_TRIANGLE_STRIP:
      ovf = MIN2( nr-1, 2 );
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   case GL_QUAD_STRIP:
      ovf = MIN2( nr, 2 );
      if (nr > 2) ovf += nr&1;
      for (i = 0 ; i < ovf ; i++)
	 copy_vertex( rmesa, nr-ovf+i, tmp[i] );
      return i;
   default:
      return 0;
   }
}

static void VFMT_FALLBACK_OUTSIDE_BEGIN_END( const char *caller )
{
   GLcontext *ctx = vb.context;
   radeonContextPtr rmesa = vb.rmesa;

   if (RADEON_DEBUG & (DEBUG_VFMT|DEBUG_FALLBACKS))
      fprintf(stderr, "%s from %s\n", __FUNCTION__, caller);

   if (ctx->Driver.NeedFlush & FLUSH_UPDATE_CURRENT) 
      radeon_copy_to_current( ctx );

   _tnl_wakeup_exec( ctx );

   RADEON_NEWPRIM( rmesa );
   vb.fell_back = GL_TRUE;
   vb.installed = GL_FALSE;
}


static void VFMT_FALLBACK( const char *caller )
{
   GLcontext *ctx = vb.context;
   radeonContextPtr rmesa = vb.rmesa;
   GLfloat tmp[3][15];
   GLuint i, prim;
   GLuint ind = vb.vertex_format;
   GLuint nrverts;
   GLfloat alpha = 1.0;

   if (RADEON_DEBUG & (DEBUG_FALLBACKS|DEBUG_VFMT))
      fprintf(stderr, "%s from %s\n", __FUNCTION__, caller);

   if (vb.prim[0] == GL_POLYGON+1) {
      VFMT_FALLBACK_OUTSIDE_BEGIN_END( __FUNCTION__ );
      return;
   }

   /* Copy vertices out of dma:
    */
   nrverts = copy_dma_verts( rmesa, tmp );

   /* Finish the prim at this point:
    */
   emit_last_prim( rmesa );

   /* Update ctx->Driver.CurrentExecPrimitive and swap in swtnl. 
    */
   prim = vb.prim[0];
   ctx->Driver.CurrentExecPrimitive = GL_POLYGON+1;
   _tnl_wakeup_exec( ctx );

   RADEON_NEWPRIM( rmesa );
   vb.fell_back = GL_TRUE;
   vb.installed = GL_FALSE;
   glBegin( prim );
   
   if (vb.installed_color_3f_sz == 4)
      alpha = ctx->Current.Color[3];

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
      else if (ind & RADEON_CP_VC_FRMT_FPALPHA) {
	 glColor4fv( &tmp[i][offset] ); 
	 offset+=4;
      } 
      else if (ind & RADEON_CP_VC_FRMT_FPCOLOR) {
	 glColor3fv( &tmp[i][offset] ); 
	 offset+=3;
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
      glColor4ubv( vb.ubytecolorptr );
   else if (ind & RADEON_CP_VC_FRMT_FPALPHA)
      glColor4fv( vb.floatcolorptr );
   else if (ind & RADEON_CP_VC_FRMT_FPCOLOR) {
      if (vb.installed_color_3f_sz == 4 && alpha != 1.0)
	 glColor4f( vb.floatcolorptr[0],
		    vb.floatcolorptr[1],
		    vb.floatcolorptr[2],
		    alpha );
      else
	 glColor3fv( vb.floatcolorptr );
   }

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

   if (RADEON_DEBUG & (DEBUG_VFMT|DEBUG_PRIMS))
      fprintf(stderr, "%s\n", __FUNCTION__);

   /* Copy vertices out of dma:
    */
   nrverts = copy_dma_verts( rmesa, tmp );

   /* Finish the prim at this point:
    */
   emit_last_prim( rmesa );

   /* Get new buffer
    */
   radeonRefillCurrentDmaRegion( rmesa );

   /* Reset counter, dmaptr
    */
   vb.dmaptr = (int *)(rmesa->dma.current.ptr + rmesa->dma.current.address);
   vb.counter = (rmesa->dma.current.end - rmesa->dma.current.ptr) / 
      (vb.vertex_size * 4);
   vb.counter -= vb.counter & 1;
   vb.initial_counter = vb.counter;
   vb.notify = wrap_buffer;

   /* Reemit saved vertices
    */
   for (i = 0 ; i < nrverts; i++) {

      if (RADEON_DEBUG & DEBUG_VERTS) {
	 int j;
	 fprintf(stderr, "re-emit vertex %d to %p\n", i, vb.dmaptr);
	 for (j = 0 ; j < vb.vertex_size; j++) 
	    fprintf(stderr, "\t%08x/%f\n", *(int*)&tmp[i][j], tmp[i][j]);
      }

      memcpy( vb.dmaptr, tmp[i], vb.vertex_size * 4 );
      vb.dmaptr += vb.vertex_size;
      vb.counter--;
   }

}



static GLboolean check_vtx_fmt( GLcontext *ctx )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);
   GLuint ind = RADEON_CP_VC_FRMT_Z;

   if (rmesa->TclFallback || vb.fell_back || ctx->CompileFlag)
      return GL_FALSE;

   if (ctx->Driver.NeedFlush & FLUSH_UPDATE_CURRENT) 
      ctx->Driver.FlushVertices( ctx, FLUSH_UPDATE_CURRENT );
   
   /* Make all this event-driven:
    */
   if (ctx->Light.Enabled) {
      ind |= RADEON_CP_VC_FRMT_N0;

      /* TODO: make this data driven: If we receive only ubytes, send
       * color as ubytes.  Also check if converting (with free
       * checking for overflow) is cheaper than sending floats
       * directly.
       */
      if (ctx->Light.ColorMaterialEnabled) {
	 ind |= RADEON_CP_VC_FRMT_FPCOLOR;
         if (ctx->Color.AlphaEnabled) {
	    ind |= RADEON_CP_VC_FRMT_FPALPHA;
         }
      }
   }
   else {
      /* TODO: make this data driven?
       */
      ind |= RADEON_CP_VC_FRMT_PKCOLOR;
	 
      if (ctx->_TriangleCaps & DD_SEPARATE_SPECULAR) {
	 ind |= RADEON_CP_VC_FRMT_PKSPEC;
      }
   }

   if (ctx->Texture.Unit[0]._ReallyEnabled) {
      if (ctx->Texture.Unit[0].TexGenEnabled) {
	 if (rmesa->TexGenNeedNormals[0]) {
	    ind |= RADEON_CP_VC_FRMT_N0;
	 }
      } else {
	 if (ctx->Current.Texcoord[0][2] != 0.0F ||
	     ctx->Current.Texcoord[0][3] != 1.0) {
	    if (RADEON_DEBUG & (DEBUG_VFMT|DEBUG_FALLBACKS))
	       fprintf(stderr, "%s: rq0\n", __FUNCTION__);
	    return GL_FALSE;
	 }
	 ind |= RADEON_CP_VC_FRMT_ST0;
      }
   }

   if (ctx->Texture.Unit[1]._ReallyEnabled) {
      if (ctx->Texture.Unit[1].TexGenEnabled) {
	 if (rmesa->TexGenNeedNormals[1]) {
	    ind |= RADEON_CP_VC_FRMT_N0;
	 }
      } else {
	 if (ctx->Current.Texcoord[1][2] != 0.0F ||
	     ctx->Current.Texcoord[1][3] != 1.0) {
	    if (RADEON_DEBUG & (DEBUG_VFMT|DEBUG_FALLBACKS))
	       fprintf(stderr, "%s: rq1\n", __FUNCTION__);
	    return GL_FALSE;
	 }
	 ind |= RADEON_CP_VC_FRMT_ST1;
      }
   }

   if (RADEON_DEBUG & (DEBUG_VFMT|DEBUG_STATE))
      fprintf(stderr, "%s: format: 0x%x\n", __FUNCTION__, ind );

   RADEON_NEWPRIM(rmesa);
   vb.vertex_format = ind;
   vb.vertex_size = 3;
   vb.prim = &ctx->Driver.CurrentExecPrimitive;

   vb.normalptr = ctx->Current.Normal;
   vb.ubytecolorptr = 0;
   vb.floatcolorptr = ctx->Current.Color;
   vb.texcoordptr[0] = ctx->Current.Texcoord[0];
   vb.texcoordptr[1] = ctx->Current.Texcoord[1];

   /* Run through and initialize the vertex components in the order
    * the hardware understands:
    */
   if (ind & RADEON_CP_VC_FRMT_N0) {
      vb.normalptr = &vb.vertex[vb.vertex_size].f;
      vb.vertex_size += 3;
      vb.normalptr[0] = ctx->Current.Normal[0];
      vb.normalptr[1] = ctx->Current.Normal[1];
      vb.normalptr[2] = ctx->Current.Normal[2];
   }

   if (ind & RADEON_CP_VC_FRMT_PKCOLOR) {
      vb.ubytecolorptr = &vb.vertex[vb.vertex_size].ub4[0];
      vb.vertex_size += 1;
      UNCLAMPED_FLOAT_TO_RGBA_CHAN( vb.ubytecolorptr, ctx->Current.Color );
   }

   if (ind & RADEON_CP_VC_FRMT_FPCOLOR) {
      assert(!(ind & RADEON_CP_VC_FRMT_PKCOLOR));
      vb.floatcolorptr = &vb.vertex[vb.vertex_size].f;
      vb.vertex_size += 3;
      vb.floatcolorptr[0] = ctx->Current.Color[0];
      vb.floatcolorptr[1] = ctx->Current.Color[1];
      vb.floatcolorptr[2] = ctx->Current.Color[2];

      if (ind & RADEON_CP_VC_FRMT_FPALPHA) {
	 vb.vertex_size += 1;
	 vb.floatcolorptr[3] = ctx->Current.Color[3];
      }
   }
   
   if (ind & RADEON_CP_VC_FRMT_ST0) {
      vb.texcoordptr[0] = &vb.vertex[vb.vertex_size].f;
      vb.vertex_size += 2;
      vb.texcoordptr[0][0] = ctx->Current.Texcoord[0][0];
      vb.texcoordptr[0][1] = ctx->Current.Texcoord[0][1];   
   } 

   if (ind & RADEON_CP_VC_FRMT_ST1) {
      vb.texcoordptr[1] = &vb.vertex[vb.vertex_size].f;
      vb.vertex_size += 2;
      vb.texcoordptr[1][0] = ctx->Current.Texcoord[1][0];
      vb.texcoordptr[1][1] = ctx->Current.Texcoord[1][1];
   } 

   if (rmesa->dma.current.ptr + 12*vb.vertex_size*4 > rmesa->dma.current.end )
      radeonRefillCurrentDmaRegion( rmesa );

   vb.dmaptr = (int *)(rmesa->dma.current.ptr + rmesa->dma.current.address);
   vb.counter = 1;
   vb.initial_counter = vb.counter;
   vb.notify = erase_vertex;
   assert(!rmesa->dma.flush);
   rmesa->dma.flush = radeon_vfmt_dma_flush; /* grab dma.current */


   if (vb.installed_vertex_format != vb.vertex_format) {
      if (RADEON_DEBUG & DEBUG_VFMT)
	 fprintf(stderr, "reinstall on vertex_format change\n");
      _mesa_install_exec_vtxfmt( ctx, &vb.vtxfmt );
      vb.installed_vertex_format = vb.vertex_format;
   }

   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s -- success\n", __FUNCTION__);
   
   return GL_TRUE;
}

static void radeonFlushVertices( GLcontext *ctx, GLuint flags )
{
   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);

   assert(vb.installed);

   if (flags & FLUSH_UPDATE_CURRENT) {
      radeon_copy_to_current( ctx );
      if (RADEON_DEBUG & DEBUG_VFMT)
	 fprintf(stderr, "reinstall on update_current\n");
      _mesa_install_exec_vtxfmt( ctx, &vb.vtxfmt );
   }

   ctx->Driver.NeedFlush = 0;
}

void radeonInvalidateVtxfmt( GLcontext *ctx )
{
   vb.recheck = GL_TRUE;
   vb.fell_back = GL_FALSE;
}


static void
radeonNewList( GLcontext *ctx, GLuint list, GLenum mode )
{
   VFMT_FALLBACK_OUTSIDE_BEGIN_END( __FUNCTION__ );
}

static void radeonValidateVtxfmt( GLcontext *ctx )
{
   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);
   vb.recheck = GL_FALSE;
   if (check_vtx_fmt( ctx )) {
      if (!vb.installed) {
	 if (RADEON_DEBUG & DEBUG_VFMT)
	    fprintf(stderr, "reinstall (new install)\n");
	 _mesa_install_exec_vtxfmt( ctx, &vb.vtxfmt );
	 ctx->Driver.FlushVertices = radeonFlushVertices;
	 ctx->Driver.NewList = radeonNewList;
	 vb.installed = GL_TRUE;
      }
   } 
   else {
      if (RADEON_DEBUG & DEBUG_VFMT)
	 fprintf(stderr, "%s: failed\n", __FUNCTION__);

      if (vb.installed) {
	 if (vb.rmesa->dma.flush)
	    vb.rmesa->dma.flush( vb.rmesa );
	 _tnl_wakeup_exec( ctx );
	 vb.installed = GL_FALSE;
      }
   }      
}



/* Materials:
 */
static void radeon_Materialfv( GLenum face, GLenum pname, 
			       const GLfloat *params )
{
   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);

   if (vb.prim[0] != GL_POLYGON+1) {
      VFMT_FALLBACK( __FUNCTION__ );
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
   
   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);

   if (mode > GL_POLYGON) {
      _mesa_error( ctx, GL_INVALID_ENUM, "glBegin" );
      return;
   }
   if (vb.prim[0] != GL_POLYGON+1) {
      _mesa_error( ctx, GL_INVALID_OPERATION, "glBegin" );
      return;
   }
   
   if (mode == GL_QUADS || mode == GL_LINE_LOOP || mode == GL_POLYGON || 
       (mode == GL_QUAD_STRIP && ctx->Light.ShadeModel == GL_FLAT)) {
      VFMT_FALLBACK_OUTSIDE_BEGIN_END( __FUNCTION__ );
      glBegin( mode );
      return;
   }

   if (ctx->NewState) 
      _mesa_update_state( ctx );

   if (rmesa->NewGLState)
      radeonValidateState( ctx );

   if (vb.recheck) 
      radeonValidateVtxfmt( ctx );

   if (!vb.installed) {
      glBegin( mode );
      return;
   }
   
   
   /* Need to arrange to save vertices here?  Or always copy from dma (yuk)?
    */
   vb.prim[0] = mode;
   vb.primflags = PRIM_BEGIN;

   if (rmesa->dma.current.ptr + 12*vb.vertex_size*4 > rmesa->dma.current.end)
      radeonRefillCurrentDmaRegion( rmesa );

   vb.dmaptr = (int *)(rmesa->dma.current.address + rmesa->dma.current.ptr);
   vb.counter = (rmesa->dma.current.end - rmesa->dma.current.ptr) / 
      (vb.vertex_size * 4);
   vb.counter -= vb.counter & 1;
   vb.initial_counter = vb.counter;
   vb.notify = wrap_buffer;
}



static void radeon_End( void )
{
   radeonContextPtr rmesa = vb.rmesa;
   GLcontext *ctx = vb.context;

   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);

   if (vb.prim[0] == GL_POLYGON+1) {
      _mesa_error( ctx, GL_INVALID_OPERATION, "glEnd" );
      return;
   }
	  
   emit_last_prim( rmesa );
   vb.prim[0] = GL_POLYGON+1;
   vb.counter = 1;
   vb.initial_counter = vb.counter;
   vb.notify = erase_vertex;
}


/* Fallback on difficult entrypoints:
 */
#define PRE_LOOPBACK( FUNC ) VFMT_FALLBACK( __FUNCTION__ )
#define TAG(x) radeon_fallback_##x
#include "vtxfmt_tmp.h"



static GLboolean radeonNotifyBegin( GLcontext *ctx, GLenum p )
{
   if (RADEON_DEBUG & DEBUG_VFMT)
      fprintf(stderr, "%s\n", __FUNCTION__);

   /* Not yet handled:
    */
   if (p == GL_QUADS || p == GL_LINE_LOOP || p == GL_POLYGON || 
       (p == GL_QUAD_STRIP && ctx->Light.ShadeModel == GL_FLAT))
      return GL_FALSE;

   if (ctx->NewState) 
      _mesa_update_state( ctx );

   if (vb.rmesa->NewGLState)
      radeonValidateState( ctx );

   if (vb.recheck) 
      radeonValidateVtxfmt( ctx );

   if (!vb.installed) {
      if (RADEON_DEBUG & DEBUG_VFMT)
	 fprintf(stderr, "%s -- failed\n", __FUNCTION__);
      return GL_FALSE;
   }

   radeon_Begin( p );
   return GL_TRUE;
}



/* At this point, don't expect very many versions of each function to
 * be generated, so not concerned about freeing them?
 */


void radeonInitVtxfmt( GLcontext *ctx )
{
   GLvertexformat *vfmt = &(vb.vtxfmt);

   MEMSET( vfmt, 0, sizeof(GLvertexformat) );

   /* Hook in chooser functions for codegen, etc:
    */
   radeonInitVtxfmtChoosers( vfmt );

   /* Handled fully in supported states, but no codegen:
    */
   vfmt->Materialfv = radeon_Materialfv;
   vfmt->ArrayElement = _ae_loopback_array_elt;	        /* generic helper */
   vfmt->Rectf = _mesa_noop_Rectf;			/* generic helper */
   vfmt->Begin = radeon_Begin;
   vfmt->End = radeon_End;

   /* Fallback for performance reasons:  (Fix with cva/elt path here and
    * dmatmp2.h style primitive-merging)
    *
    * These should call NotifyBegin(), as should _tnl_EvalMesh, to allow
    * a driver-hook.
    */
   vfmt->DrawArrays = radeon_fallback_DrawArrays;
   vfmt->DrawElements = radeon_fallback_DrawElements;
   vfmt->DrawRangeElements = radeon_fallback_DrawRangeElements; 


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

   TNL_CONTEXT(ctx)->Driver.NotifyBegin = radeonNotifyBegin;

   vb.context = ctx;
   vb.rmesa = RADEON_CONTEXT(ctx);
   vb.prim = &ctx->Driver.CurrentExecPrimitive;
   vb.primflags = 0;

   make_empty_list( &vb.dfn_cache.Vertex2f );
   make_empty_list( &vb.dfn_cache.Vertex2fv );
   make_empty_list( &vb.dfn_cache.Vertex3f );
   make_empty_list( &vb.dfn_cache.Vertex3fv );
   make_empty_list( &vb.dfn_cache.Color4ub );
   make_empty_list( &vb.dfn_cache.Color4ubv );
   make_empty_list( &vb.dfn_cache.Color3ub );
   make_empty_list( &vb.dfn_cache.Color3ubv );
   make_empty_list( &vb.dfn_cache.Color4f );
   make_empty_list( &vb.dfn_cache.Color4fv );
   make_empty_list( &vb.dfn_cache.Color3f );
   make_empty_list( &vb.dfn_cache.Color3fv );
   make_empty_list( &vb.dfn_cache.Normal3f );
   make_empty_list( &vb.dfn_cache.Normal3fv );
   make_empty_list( &vb.dfn_cache.TexCoord2f );
   make_empty_list( &vb.dfn_cache.TexCoord2fv );
   make_empty_list( &vb.dfn_cache.TexCoord1f );
   make_empty_list( &vb.dfn_cache.TexCoord1fv );
   make_empty_list( &vb.dfn_cache.MultiTexCoord2fARB );
   make_empty_list( &vb.dfn_cache.MultiTexCoord2fvARB );
   make_empty_list( &vb.dfn_cache.MultiTexCoord1fARB );
   make_empty_list( &vb.dfn_cache.MultiTexCoord1fvARB );

   radeonInitCodegen( &vb.codegen );
}

static void free_funcs( struct dynfn *l )
{
   struct dynfn *f, *tmp;
   foreach_s (f, tmp, l) {
      remove_from_list( f );
      ALIGN_FREE( f->code );
      FREE( f );
   }
}


void radeonDestroyVtxfmt( GLcontext *ctx )
{
   count_funcs();
   free_funcs( &vb.dfn_cache.Vertex2f );
   free_funcs( &vb.dfn_cache.Vertex2fv );
   free_funcs( &vb.dfn_cache.Vertex3f );
   free_funcs( &vb.dfn_cache.Vertex3fv );
   free_funcs( &vb.dfn_cache.Color4ub );
   free_funcs( &vb.dfn_cache.Color4ubv );
   free_funcs( &vb.dfn_cache.Color3ub );
   free_funcs( &vb.dfn_cache.Color3ubv );
   free_funcs( &vb.dfn_cache.Color4f );
   free_funcs( &vb.dfn_cache.Color4fv );
   free_funcs( &vb.dfn_cache.Color3f );
   free_funcs( &vb.dfn_cache.Color3fv );
   free_funcs( &vb.dfn_cache.Normal3f );
   free_funcs( &vb.dfn_cache.Normal3fv );
   free_funcs( &vb.dfn_cache.TexCoord2f );
   free_funcs( &vb.dfn_cache.TexCoord2fv );
   free_funcs( &vb.dfn_cache.TexCoord1f );
   free_funcs( &vb.dfn_cache.TexCoord1fv );
   free_funcs( &vb.dfn_cache.MultiTexCoord2fARB );
   free_funcs( &vb.dfn_cache.MultiTexCoord2fvARB );
   free_funcs( &vb.dfn_cache.MultiTexCoord1fARB );
   free_funcs( &vb.dfn_cache.MultiTexCoord1fvARB );
}
