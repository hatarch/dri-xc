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
#include "r128_cce.h"
#include "r128_clear.h"
#include "r128_vb.h"
#include "r128_dd.h"

static GLbitfield r128DDClear(GLcontext *ctx, GLbitfield mask, GLboolean all,
			      GLint x, GLint y, GLint width, GLint height)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    if (mask & GL_COLOR_BUFFER_BIT) {
	r128ClearColorBuffer(r128ctx, all, x, y, width, height);
	mask &= ~GL_COLOR_BUFFER_BIT;
    }

    if (mask & GL_DEPTH_BUFFER_BIT) {
	r128ClearDepthBuffer(r128ctx, all, x, y, width, height);
	mask &= ~GL_DEPTH_BUFFER_BIT;
    }

#if 0
    if (mask & GL_STENCIL_BUFFER_BIT) {
	r128ClearStencilBuffer(r128ctx, all, x, y, width, height);
	mask &= ~GL_STENCIL_BUFFER_BIT;
    }
#endif

    return mask;
}

static void r128DDGetBufferSize(GLcontext *ctx, GLuint *width, GLuint *height)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    *width  = r128ctx->driDrawable->w;
    *height = r128ctx->driDrawable->h;
}

static const GLubyte *r128DDGetString(GLcontext *ctx, GLenum name)
{
    switch (name) {
    case GL_VENDOR:
	return (GLubyte *)"ATI Technologies Inc. and Precision Insight Inc.";
    case GL_RENDERER:
	return (GLubyte *)"DRI-ATI Rage 128";
    default:
	return NULL;
    }
}

static void r128DDFinish(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    R128CCEWaitForIdle(r128ctx->r128Screen);
}

static void r128DDFlush(GLcontext *ctx)
{
    /* Nothing to do here since all commands are automatically flushed */
}

static GLint r128DDGetParameteri(const GLcontext *ctx, GLint param)
{
    switch (param) {
#if 0
    case DD_MAX_TEXTURE_SIZE:
	return 2048; /* FIXME ?? */
    case DD_MAX_TEXTURES:
	return 2; /* FIXME ?? */
    case DD_HAVE_HARDWARE_FOG:
	return 1; /* FIXME ?? */
#endif
    default:
	return 0;
    }
}

void r128DDInitExtensions(GLcontext *ctx)
{
}

void r128DDInitDriverFuncs(GLcontext *ctx)
{
    ctx->Driver.Clear         = r128DDClear;

    ctx->Driver.GetBufferSize = r128DDGetBufferSize;
    ctx->Driver.GetString     = r128DDGetString;
    ctx->Driver.Finish        = r128DDFinish;
    ctx->Driver.Flush         = r128DDFlush;

    ctx->Driver.Error         = NULL;
    ctx->Driver.GetParameteri = r128DDGetParameteri;

    ctx->Driver.DrawPixels    = NULL;
    ctx->Driver.Bitmap        = NULL;

    ctx->Driver.RegisterVB    = r128DDRegisterVB;
    ctx->Driver.UnregisterVB  = r128DDUnregisterVB;
}
