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
#include "r128_span.h"

static void r128DDWriteRGBASpan(const GLcontext *ctx,
				GLuint n,
				GLint x, GLint y,
				const GLubyte rgba[][4],
				const GLubyte mask[])
{
}

static void r128DDWriteRGBSpan(const GLcontext *ctx,
			       GLuint n,
			       GLint x, GLint y,
			       const GLubyte rgb[][3],
			       const GLubyte mask[])
{
}

static void r128DDWriteMonoRGBASpan(const GLcontext *ctx,
				    GLuint n,
				    GLint x, GLint y,
				    const GLubyte mask[])
{
}

static void r128DDWriteRGBAPixels(const GLcontext *ctx,
				  GLuint n,
				  const GLint x[], const GLint y[],
				  const GLubyte rgba[][4],
				  const GLubyte mask[])
{
}

static void r128DDWriteMonoRGBAPixels(const GLcontext *ctx,
				      GLuint n,
				      const GLint x[], const GLint y[],
				      const GLubyte mask[])
{
}

static void r128DDReadRGBASpan(const GLcontext *ctx,
			       GLuint n,
			       GLint x, GLint y,
			       GLubyte rgba[][4])
{
}

static void r128DDReadRGBAPixels(const GLcontext *ctx,
				 GLuint n,
				 const GLint x[], const GLint y[],
				 GLubyte rgba[][4],
				 const GLubyte mask[])
{
}

void r128DDInitSpanFuncs(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    switch (r128ctx->r128Screen->depth) {
    case 8: /* Color Index mode not supported */
	ctx->Driver.WriteCI32Span       = NULL;
	ctx->Driver.WriteCI8Span        = NULL;
	ctx->Driver.WriteMonoCISpan     = NULL;
	ctx->Driver.WriteCI32Pixels     = NULL;
	ctx->Driver.WriteMonoCIPixels   = NULL;
	ctx->Driver.ReadCI32Span        = NULL;
	ctx->Driver.ReadCI32Pixels      = NULL;
	break;
    case 15: /* FIXME? */
    case 16:
	ctx->Driver.WriteRGBASpan       = r128DDWriteRGBASpan;
	ctx->Driver.WriteRGBSpan        = r128DDWriteRGBSpan;
	ctx->Driver.WriteMonoRGBASpan   = r128DDWriteMonoRGBASpan;
	ctx->Driver.WriteRGBAPixels     = r128DDWriteRGBAPixels;
	ctx->Driver.WriteMonoRGBAPixels = r128DDWriteMonoRGBAPixels;
	ctx->Driver.ReadRGBASpan        = r128DDReadRGBASpan;
	ctx->Driver.ReadRGBAPixels      = r128DDReadRGBAPixels;
	break;
    case 24: /* FIXME? */
    case 32:
	ctx->Driver.WriteRGBASpan       = r128DDWriteRGBASpan;
	ctx->Driver.WriteRGBSpan        = r128DDWriteRGBSpan;
	ctx->Driver.WriteMonoRGBASpan   = r128DDWriteMonoRGBASpan;
	ctx->Driver.WriteRGBAPixels     = r128DDWriteRGBAPixels;
	ctx->Driver.WriteMonoRGBAPixels = r128DDWriteMonoRGBAPixels;
	ctx->Driver.ReadRGBASpan        = r128DDReadRGBASpan;
	ctx->Driver.ReadRGBAPixels      = r128DDReadRGBAPixels;
	break;
    }
}
