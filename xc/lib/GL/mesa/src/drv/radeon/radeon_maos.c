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

#include "glheader.h"
#include "mtypes.h"
#include "colormac.h"
#include "mem.h"
#include "mmath.h"
#include "macros.h"

#include "swrast_setup/swrast_setup.h"
#include "math/m_translate.h"
#include "tnl/tnl.h"
#include "tnl/t_context.h"

#include "radeon_context.h"
#include "radeon_vb.h"
#include "radeon_ioctl.h"
#include "radeon_state.h"

/* Usage:
 *   - from radeon_tcl_render
 *   - call radeonEmitArrays to ensure uptodate arrays in dma
 *   - emit primitives (new type?) which reference the data
 *       -- need to use elts for lineloop, quads, quadstrip/flat
 *       -- other primitives are all well-formed (need tristrip-1,fake-poly)
 *
 */
static void emit_vec3( GLcontext *ctx,
		       struct radeon_dma_region *rvb,
		       char *data,
		       int stride,
		       int count )
{
   int i;
   char *out = (char *)rvb->start;

   for (i = 0; i < count; i++) {
      out[0] = *data;
      out[1] = *(data+1);
      out[2] = *(data+2);
      out[3] = 0xFF;
      out += 4;
      data += stride;
   }
}



static void emit_vec4( GLcontext *ctx,
		       struct radeon_dma_region *rvb,
		       char *data,
		       int stride,
		       int count )
{
   int i;
   int *out = (int *)rvb->start;

   if (stride == 4)
      memcpy( out, data, count*4 );
   else
      for (i = 0; i < count; i++) {
	 *out++ = *(int *)data;
	 data += stride;
      }
}

static void emit_vec8( GLcontext *ctx,
		       struct radeon_dma_region *rvb,
		       char *data,
		       int stride,
		       int count )
{
   int i;
   int *out = (int *)rvb->start;

   if (stride == 8)
      memcpy( out, data, count*8 );
   else
      for (i = 0; i < count; i++) {
	 out[0] = *(int *)data;
	 out[1] = *(int *)(data+4);
	 out += 2;
	 data += stride;
      }
}

static void emit_vec12( GLcontext *ctx,
		       struct radeon_dma_region *rvb,
		       char *data,
		       int stride,
		       int count )
{
   int i;
   int *out = (int *)rvb->start;

   if (stride == 12)
      memcpy( out, data, count*12 );
   else
      for (i = 0; i < count; i++) {
	 out[0] = *(int *)data;
	 out[1] = *(int *)(data+4);
	 out[2] = *(int *)(data+8);
	 out += 3;
	 data += stride;
      }
}

static void emit_vec16( GLcontext *ctx,
			struct radeon_dma_region *rvb,
			char *data,
			int stride,
			int count )
{
   int i;
   int *out = (int *)rvb->start;

   if (stride == 16)
      memcpy( out, data, count*16 );
   else
      for (i = 0; i < count; i++) {
	 out[0] = *(int *)data;
	 out[1] = *(int *)(data+4);
	 out[2] = *(int *)(data+8);
	 out[3] = *(int *)(data+12);
	 out += 4;
	 data += stride;
      }
}


static void emit_vector( GLcontext *ctx,
			 struct radeon_dma_region *rvb,
			 char *data,
			 int stride,
			 int count,
			 int size )
{
   radeonContextPtr rmesa = RADEON_CONTEXT(ctx);

   /* Release the old vector, grab space for a new one.
    */
   if (rvb->buf)
      radeonReleaseDmaRegion( rmesa, rvb );

   radeonAllocDmaRegion( rmesa, rvb, size * count, 
			 32 );	/* alignment? */

   /* Emit the data
    */
   switch (size) {
   case 3:
      emit_vec3( ctx, rvb, data, stride, count );
      break;
   case 4:
      emit_vec4( ctx, rvb, data, stride, count );
      break;
   case 8:
      emit_vec8( ctx, rvb, data, stride, count );
      break;
   case 12:
      emit_vec12( ctx, rvb, data, stride, count );
      break;
   case 16:
      emit_vec16( ctx, rvb, data, stride, count );
      break;
   default:
      ASSERT(0);
      exit(1);
      break;
   }
}

/* Build a packet which describes the active arrays.  Equivalent to
 * choosing a vertex format.
 */
void radeonSetupArrays( GLcontext *ctx )
{
   if (vfmt & RADEON_CP_VC_FRMT_Z) {
      objsize = 3;
      if (vfmt & RADEON_CP_VC_FRMT_W0) 
	 objsize = 4;
   }
   if (vfmt & RADEON_CP_VC
   
}

/* Emit any changed arrays to new agp memory, re-emit a packet to
 * update the arrays.  
 */
void radeonEmitArrays( GLcontext *ctx, GLuint start, GLuint count,
		       GLuint newinputs )
{
   radeonContextPtr rmesa = RADEON_CONTEXT( ctx );
   drmRadeonCmdHeader *cmd;

   if (!newinputs && vfmt == last_vfmt) 
      return;

   if (1) {
      if (newinputs & VERT_OBJ_ANY) 
	 emit_vector( ctx, 
		      &(rmesa->dma.obj), 
		      (char *)VB->ObjPtr->data,
		      VB->ObjPtr->size,
		      VB->ObjPtr->stride,
		      count);

      /* Note array details:
       */
      component[nr].start = GET_START(rmesa->dma.obj);
      component[nr].stride = VB->ObjPtr->size * sizeof(GLfloat);
      nr++;
   }
   

   if (DO_NORM) {
      if (newinputs & VERT_NORM)
	 emit_vector( ctx, 
		      &(rmesa->dma.norm), 
		      (char *)VB->NormalPtr->data,
		      12,
		      VB->NormalPtr->stride,
		      count);

      component[nr].start = GET_START(rmesa->dma.norm);
      component[nr].stride = 3 * sizeof(GLfloat);
      nr++;
   }


   if (DO_RGBA) {
      if (newinputs & VERT_RGBA) {
	 if (VB->ColorPtr[0]->Type != GL_UNSIGNED_BYTE)
	    radeon_import_float_colors( ctx );

	 emit_vector( ctx, 
		      &(rmesa->dma.rbga), 
		      (char *)VB->ColorPtr[0]->data,
		      VB->ColorPtr[0]->size,
		      VB->ColorPtr[0]->stride,
		      count);
      }

      component[nr].start = GET_START(rmesa->dma.rgba);
      component[nr].stride = 4 * sizeof(GLubyte);
      nr++;
   }
      
   if (DO_TEX0) {
      /* Does radeon cope with sz==1?  Probably not.  How about
       * sz == 4 - should this be emitted as stq or strq?
       */
      if (newinputs & VERT_TEX0)
	 emit_vector( ctx, 
		      &(rmesa->dma.tex[0]), 
		      (char *)VB->TexCoordPtr[0]->data,
		      VB->TexCoordPtr[0]->size,
		      VB->TexCoordPtr[0]->stride,
		      count );

      component[nr].start = GET_START(rmesa->dma.tex[0]);
      component[nr].stride = VB->TexCoordPtr[0]->size  * sizeof(GLfloat);
      nr++;
   }

   if (DO_TEX1) {
      if (newinputs & VERT_TEX1)
	 emit_vector( ctx, 
		      &(rmesa->dma.tex[1]), 
		      (char *)VB->TexCoordPtr[1]->data,
		      VB->TexCoordPtr[1]->size,
		      VB->TexCoordPtr[1]->stride,
		      count );
	 
      component[nr].start = GET_START(rmesa->dma.tex[1]);
      component[nr].stride = VB->TexCoordPtr[1]->size  * sizeof(GLfloat);
      nr++;
   }


   /* Start the cmdbuf command to update maos data.  Each emit_vector
    * adds a line to the command.
    */
   char *tmp = radeonAllocCmdBuf( rmesa, 
				  sizeof(*cmd) + (nr/2 + nr%2) * sizeof(int),
				  __FUNCTION__ );

   cmd = (drmRadeonCmdHeader *)tmp;
   cmd->maos.packet_id = RADEON_UPDATE_MAOS;
   cmd->maos.nr = nr;
   tmp += sizeof(cmd);

   for (i = 0 ; i+1 < nr ; i += 2) {
   }
   if (i < nr) {
   }
}


void radeonInitMAOS( GLcontext *ctx )
{
}


void radeonFreeMAOS( GLcontext *ctx )
{
}
