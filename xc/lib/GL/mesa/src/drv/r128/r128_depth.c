/* $XFree86$ */
/**************************************************************************

Copyright 1999, 2000 ATI Technologies Inc. and Precision Insight, Inc.,
                                               Cedar Park, Texas. 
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
ATI, PRECISION INSIGHT AND/OR THEIR SUPPLIERS BE LIABLE FOR ANY CLAIM,
DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE
USE OR OTHER DEALINGS IN THE SOFTWARE.

**************************************************************************/

/*
 * Authors:
 *   Kevin E. Martin <kevin@precisioninsight.com>
 *
 */

#include "r128_init.h"
#include "r128_mesa.h"
#include "r128_depth.h"

static void r128DDAllocDepthBuffer(GLcontext *ctx)
{
}

static GLuint r128DDDepthTestSpan(GLcontext *ctx,
				  GLuint n,
				  GLint x, GLint y, const GLdepth z[],
				  GLubyte mask[])
{
    return 1;
}

static void r128DDDepthTestPixels(GLcontext *ctx,
				  GLuint n,
				  const GLint x[], const GLint y[],
				  const GLdepth z[], GLubyte mask[])
{
}

static void r128DDReadDepthSpanFloat(GLcontext *ctx,
				     GLuint n,
				     GLint x, GLint y, GLfloat depth[])
{
}

static void r128DDReadDepthSpanInt(GLcontext *ctx,
				   GLuint n,
				   GLint x, GLint y, GLdepth depth[])
{
}


void r128DDInitDepthFuncs(GLcontext *ctx)
{
    ctx->Driver.AllocDepthBuffer   = r128DDAllocDepthBuffer;
    ctx->Driver.DepthTestSpan      = r128DDDepthTestSpan;
    ctx->Driver.DepthTestPixels    = r128DDDepthTestPixels;
    ctx->Driver.ReadDepthSpanFloat = r128DDReadDepthSpanFloat;
    ctx->Driver.ReadDepthSpanInt   = r128DDReadDepthSpanInt;
}
