/* $XFree86$ */
/**************************************************************************

Copyright 2001 VA Linux Systems Inc., Fremont, California.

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
 */

#ifndef SISVB_INC
#define SISVB_INC

#include "mtypes.h"
#include "swrast/swrast.h"

#define _SIS_NEW_VERTEX (_NEW_TEXTURE |			\
			  _DD_NEW_SEPARATE_SPECULAR |		\
			  _DD_NEW_TRI_UNFILLED |		\
			  _DD_NEW_TRI_LIGHT_TWOSIDE |		\
			  _NEW_FOG)


extern void sisChooseVertexState( GLcontext *ctx );
extern void sisCheckTexSizes( GLcontext *ctx );
extern void sisBuildVertices( GLcontext *ctx,
			       GLuint start,
			       GLuint count,
			       GLuint newinputs );


extern void sis_emit_contiguous_verts( GLcontext *ctx,
					GLuint start,
					GLuint count );

extern void sis_translate_vertex( GLcontext *ctx,
				   const sisVertex *src,
				   SWvertex *dst );

extern void sisInitVB( GLcontext *ctx );
extern void sisFreeVB( GLcontext *ctx );

extern void sis_print_vertex( GLcontext *ctx, const sisVertex *v );
extern void sisPrintSetupFlags(char *msg, GLuint flags );

#endif
