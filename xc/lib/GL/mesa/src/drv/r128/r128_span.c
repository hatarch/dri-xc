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
#include "r128_xmesa.h"
#include "r128_context.h"
#include "r128_lock.h"
#include "r128_state.h"
#include "r128_reg.h"
#include "r128_cce.h"
#include "r128_span.h"

/* Null functions for span functions not yet implemented */

static void r128DDWriteRGBASpan(const GLcontext *ctx,
				GLuint n,
				GLint x, GLint y,
				const GLubyte rgba[][4],
				const GLubyte mask[]) {}
static void r128DDWriteRGBSpan(const GLcontext *ctx,
			       GLuint n,
			       GLint x, GLint y,
			       const GLubyte rgb[][3],
			       const GLubyte mask[]) {}
static void r128DDWriteMonoRGBASpan(const GLcontext *ctx,
				    GLuint n,
				    GLint x, GLint y,
				    const GLubyte mask[]) {}
static void r128DDWriteRGBAPixels(const GLcontext *ctx,
				  GLuint n,
				  const GLint x[], const GLint y[],
				  const GLubyte rgba[][4],
				  const GLubyte mask[]) {}
static void r128DDWriteMonoRGBAPixels(const GLcontext *ctx,
				      GLuint n,
				      const GLint x[], const GLint y[],
				      const GLubyte mask[]) {}
static void r128DDReadRGBASpan(const GLcontext *ctx,
			       GLuint n,
			       GLint x, GLint y,
			       GLubyte rgba[][4]) {}
static void r128DDReadRGBAPixels(const GLcontext *ctx,
				 GLuint n,
				 const GLint x[], const GLint y[],
				 GLubyte rgba[][4],
				 const GLubyte mask[]) {}

/* 16bpp-specific span functions */

#define DBG 0

#define HW_LOCK()                                                           \
    r128ContextPtr r128ctx  = R128_CONTEXT(ctx);                            \
    r128ScreenPtr  r128scrn = r128ctx->r128Screen;                          \
    LOCK_HARDWARE(r128ctx);                                                 \
    R128WaitForIdle(r128scrn);

#define LOCAL_VARS                                                          \
    __DRIdrawablePrivate *dPriv = r128ctx->driDrawable;                     \
    GLuint pitch = r128scrn->fbStride;                                      \
    GLuint height = dPriv->h;                                               \
    char *buf = (char *)(r128scrn->fb +                                     \
			 (r128ctx->bufX + dPriv->x) * (r128scrn->bpp/8) +   \
			 (r128ctx->bufY + dPriv->y) * pitch)

#define INIT_MONO_PIXEL(p)                                                  \
    GLushort p = R128_CONTEXT(ctx)->Color;

#define CLIPPIXEL(_x,_y) (_x >= minx && _x <= maxx &&                       \
			  _y >= miny && _y <= maxy)

#define CLIPSPAN(_x,_y,_n,_x1,_n1,_i)                                       \
    if (_y < miny || _y >= maxy) _n1 = 0, _x1 = x;                          \
    else {                                                                  \
	_n1 = _n;                                                           \
	_x1 = _x;                                                           \
	if (_x1 < minx) _i += (minx - _x1), _x1 = minx;                     \
	if (_x1 + _n1 > maxx) n1 -= (_x1 + n1 - maxx);                      \
    }

#define HW_CLIPLOOP()                                                       \
    do {                                                                    \
	__DRIdrawablePrivate *dPriv = r128ctx->driDrawable;                 \
	int _nc = dPriv->numClipRects;                                      \
	while (_nc--) {                                                     \
	    int minx = dPriv->pClipRects[_nc].x1 - dPriv->x;                \
	    int miny = dPriv->pClipRects[_nc].y1 - dPriv->y;                \
	    int maxx = dPriv->pClipRects[_nc].x2 - dPriv->x;                \
	    int maxy = dPriv->pClipRects[_nc].y2 - dPriv->y;

#define HW_ENDCLIPLOOP()                                                    \
	}                                                                   \
    } while (0)

#define HW_UNLOCK()                                                         \
    UNLOCK_HARDWARE(r128ctx);


#define Y_FLIP(_y) (height - _y)
#define WRITE_RGBA(_x, _y, r, g, b, a)                                      \
    *(GLushort *)(buf + (_x)*2 + (_y)*pitch) = ((((int)r & 0xf8) << 8) |    \
						(((int)g & 0xfc) << 3) |    \
						(((int)b & 0xf8) >> 3))
#define WRITE_PIXEL(_x, _y, p)                                              \
    *(GLushort *)(buf + (_x)*2 + (_y)*pitch) = p

#define READ_RGBA(rgba, _x, _y)                                             \
    do {                                                                    \
	GLushort p = *(GLushort *)(buf + (_x)*2 + (_y)*pitch);              \
	rgba[0] = (p >> 8) & 0xf8;                                          \
	rgba[1] = (p >> 3) & 0xfc;                                          \
	rgba[2] = (p << 3) & 0xf8;                                          \
	rgba[3] = 255; /* or 0? */                                          \
    } while(0)

#define TAG(x) r128DD##x##565
#include "spantmp.h"


/* Initialize the driver's span functions */
void r128DDInitSpanFuncs(GLcontext *ctx)
{
    r128ContextPtr r128ctx = R128_CONTEXT(ctx);

    switch (r128ctx->r128Screen->depth) {
    case 8: /* Color Index mode not supported */
	break;
    case 16:
	ctx->Driver.WriteRGBASpan       = r128DDWriteRGBASpan565;
	ctx->Driver.WriteRGBSpan        = r128DDWriteRGBSpan565;
	ctx->Driver.WriteMonoRGBASpan   = r128DDWriteMonoRGBASpan565;
	ctx->Driver.WriteRGBAPixels     = r128DDWriteRGBAPixels565;
	ctx->Driver.WriteMonoRGBAPixels = r128DDWriteMonoRGBAPixels565;
	ctx->Driver.ReadRGBASpan        = r128DDReadRGBASpan565;
	ctx->Driver.ReadRGBAPixels      = r128DDReadRGBAPixels565;
	break;
    case 15: /* FIXME */
    case 24: /* FIXME */
    case 32: /* FIXME */
	ctx->Driver.WriteRGBASpan       = r128DDWriteRGBASpan;
	ctx->Driver.WriteRGBSpan        = r128DDWriteRGBSpan;
	ctx->Driver.WriteMonoRGBASpan   = r128DDWriteMonoRGBASpan;
	ctx->Driver.WriteRGBAPixels     = r128DDWriteRGBAPixels;
	ctx->Driver.WriteMonoRGBAPixels = r128DDWriteMonoRGBAPixels;
	ctx->Driver.ReadRGBASpan        = r128DDReadRGBASpan;
	ctx->Driver.ReadRGBAPixels      = r128DDReadRGBAPixels;
	break;
    }

    ctx->Driver.WriteCI32Span           = NULL;
    ctx->Driver.WriteCI8Span            = NULL;
    ctx->Driver.WriteMonoCISpan         = NULL;
    ctx->Driver.WriteCI32Pixels         = NULL;
    ctx->Driver.WriteMonoCIPixels       = NULL;
    ctx->Driver.ReadCI32Span            = NULL;
    ctx->Driver.ReadCI32Pixels          = NULL;
}
