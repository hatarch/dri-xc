/* $Id$ */

/*
 * Mesa 3-D graphics library
 * Version:  3.5
 * 
 * Copyright (C) 1999  Brian Paul   All Rights Reserved.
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
 */


static GLuint NAME( GLcontext *ctx,
		    GLfloat t, 
		    GLuint out, GLuint in,
		    GLboolean force_boundary )
{
   struct vertex_buffer *VB = &TNL_CONTEXT(ctx)->vb;
   GLuint dst = VB->LastClipped++;

/*     if (dst>749) dst = 749; */

   ASSERT(VB->ClipPtr->data != ctx->Array.Vertex.Ptr);
   ASSERT((VB->ClipPtr->flags & VEC_NOT_WRITEABLE) == 0);
   LINTERP_SZ( t, VB->ClipPtr->data, dst, out, in, VB->ClipPtr->size );		

   if (IND & INTERP_RGBA) {
      ASSERT(VB->ColorPtr[0]->data != ctx->Array.Color.Ptr);
      LINTERP_RGBA( 4, t, 
		   VB->ColorPtr[0]->data[dst], 
		   VB->ColorPtr[0]->data[out],
		   VB->ColorPtr[0]->data[in] );
      
      if (VB->ColorPtr[1]) {
	 LINTERP_RGBA( 4, t, 
		      VB->ColorPtr[1]->data[dst], 
		      VB->ColorPtr[1]->data[out],
		      VB->ColorPtr[1]->data[in] );
      }      

      if (IND & INTERP_SPEC) {
	 LINTERP_RGBA( 3, t, 
		      VB->SecondaryColorPtr[0]->data[dst], 
		      VB->SecondaryColorPtr[0]->data[out],
		      VB->SecondaryColorPtr[0]->data[in] );
	 
	 if (VB->SecondaryColorPtr[1]) {
	    LINTERP_RGBA( 3, t, 
			 VB->SecondaryColorPtr[1]->data[dst], 
			 VB->SecondaryColorPtr[1]->data[out],
			 VB->SecondaryColorPtr[1]->data[in] );
	 }
      }
   }

   if (IND & INTERP_TEX) {
      GLuint i;
      for (i = 0 ; i < ctx->Const.MaxTextureUnits ; i++) {
	 if (ctx->Texture.Unit[i]._ReallyEnabled) {
	    
/*  	    fprintf(stderr, "unit %d VB %p Array %p\n", i, */
/*  		    VB->TexCoordPtr[i]->data, ctx->Array.TexCoord[i].Ptr); */
/*  	    ASSERT(VB->TexCoordPtr[i]->data != ctx->Array.TexCoord[i].Ptr); */
	    LINTERP_SZ( t, 
			VB->TexCoordPtr[i]->data, 
			dst, out, in, 
			VB->TexCoordPtr[i]->size );
	 }
      }
   }

   if (IND & INTERP_FOG) {
      VB->FogCoordPtr->data[dst] = 
	 LINTERP( t, 
		  VB->FogCoordPtr->data[out],
		  VB->FogCoordPtr->data[in] );
   }

   if (IND & INTERP_INDEX) {
      VB->IndexPtr[0]->data[dst] = (GLuint) (GLint) 
	 LINTERP( t, 
		  (GLfloat) VB->IndexPtr[0]->data[out],
		  (GLfloat) VB->IndexPtr[0]->data[in] );
      
      if (VB->IndexPtr[1])
	 VB->IndexPtr[1]->data[dst] = (GLuint) (GLint) 
	    LINTERP( t, 
		     (GLfloat) VB->IndexPtr[1]->data[out],
		     (GLfloat) VB->IndexPtr[1]->data[in] );
   }
   
   if (IND & INTERP_EDGE) {
      VB->EdgeFlagPtr->data[dst] = VB->EdgeFlagPtr->data[out] || force_boundary;
   }

   return dst;
}


#undef IND
#undef NAME
