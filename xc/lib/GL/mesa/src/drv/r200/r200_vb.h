/* $XFree86$ */
/**************************************************************************

Copyright 2002 Tungsten Graphics Inc, Cedar Park, TX.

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
TUNGSTEN GRAPHICS AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Keith Whitwell <keith@tungstengraphics.com>
 */

#ifndef R200VB_INC
#define R200VB_INC

#include "mtypes.h"
#include "swrast/swrast.h"
#include "r200_context.h"

#define _R200_NEW_VERTEX_STATE (_DD_NEW_SEPARATE_SPECULAR |	\
                                  _DD_NEW_TRI_LIGHT_TWOSIDE |	\
                                  _DD_NEW_TRI_UNFILLED |	\
			          _NEW_TEXTURE |		\
			          _NEW_FOG)

extern void r200CheckTexSizes( GLcontext *ctx );
extern void r200ChooseVertexState( GLcontext *ctx );

extern void r200BuildVertices( GLcontext *ctx, GLuint start, GLuint count,
				 GLuint newinputs );

extern void r200PrintSetupFlags(char *msg, GLuint flags );

extern void r200InitVB( GLcontext *ctx );
extern void r200FreeVB( GLcontext *ctx );

extern void r200_emit_contiguous_verts( GLcontext *ctx,
					  GLuint start,
					  GLuint count );

extern void r200_emit_indexed_verts( GLcontext *ctx,
				       GLuint start,
				       GLuint count );

extern void r200_translate_vertex( GLcontext *ctx, 
				     const r200Vertex *src, 
				     SWvertex *dst );

extern void r200_print_vertex( GLcontext *ctx, const r200Vertex *v );

#endif
