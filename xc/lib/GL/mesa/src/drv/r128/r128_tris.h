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

#ifndef _R128_TRIS_H_
#define _R128_TRIS_H_

#ifdef GLX_DIRECT_RENDERING

#include "r128_vb.h"

#define R128_FLAT_BIT        0x01
#define R128_OFFSET_BIT      0x02
#define R128_TWOSIDE_BIT     0x04
#define R128_FALLBACK_BIT    0x08

extern __inline void r128DrawTriangleVB(r128ContextPtr r128ctx,
					r128Vertex *v0,
					r128Vertex *v1,
					r128Vertex *v2);
extern __inline void r128DrawLineVB(r128ContextPtr r128ctx,
				    r128Vertex *tmp0, r128Vertex *tmp1,
				    float width);
extern __inline void r128DrawPointVB(r128ContextPtr r128ctx,
				     r128Vertex *tmp, float size);

extern void r128ChooseRenderState(GLcontext *ctx);
extern void r128TriangleFuncsInit(void);

#endif
#endif /* _R128_TRIS_H_ */
