/*
 * GLX Hardware Device Driver for Intel i810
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
 *
 */
/* $XFree86: xc/lib/GL/mesa/src/drv/i810/i810tris.h,v 1.8 2000/12/04 19:21:43 dawes Exp $ */

#ifndef I810TRIS_INC
#define I810TRIS_INC

#include "mtypes.h"
#include "i810ioctl.h"
#include "i810vb.h"

extern void i810TrifuncInit( void );
extern void i810PrintRenderState( const char *msg, GLuint state );
extern void i810ChooseRenderState( GLcontext *ctx );
extern void i810RenderStart( GLcontext *ctx );
extern void i810RenderFinish( GLcontext *ctx );
extern void i810RenderPrimitive( GLcontext *ctx, GLenum prim );
extern void i810RenderClippedLine( GLcontext *ctx, GLuint ii, GLuint jj );
extern void i810RenderClippedPoly( GLcontext *ctx, const GLuint *elts,
				   GLuint n );


#define I810_UNFILLED_BIT    0x1
#define I810_OFFSET_BIT	     0x2
#define I810_TWOSIDE_BIT     0x4
#define I810_FALLBACK_BIT    0x8
#define I810_MAX_TRIFUNC     0x10



#define _I810_NEW_RENDERSTATE (_DD_NEW_LINE_STIPPLE |		\
			       _DD_NEW_TRI_UNFILLED |		\
			       _DD_NEW_TRI_LIGHT_TWOSIDE |	\
			       _DD_NEW_TRI_OFFSET |		\
			       _DD_NEW_TRI_STIPPLE |		\
			       _NEW_POLYGONSTIPPLE)



#endif
