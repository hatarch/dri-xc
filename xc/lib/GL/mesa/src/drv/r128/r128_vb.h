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

#ifndef _R128_VB_H_
#define _R128_VB_H_

#ifdef GLX_DIRECT_RENDERING

typedef struct {
    GLubyte b;
    GLubyte g;
    GLubyte r;
    GLubyte a;
} r128Color;

typedef struct {
    GLfloat   x, y, z;
    GLfloat   rhw;
    r128Color dif_argb;
    r128Color spec_frgb;
    GLfloat   tu1;
    GLfloat   tv1;
    GLfloat   tu2;
    GLfloat   tv2;
    GLfloat   rhw2;
} r128_vertex;

typedef union {
    r128_vertex v;
    float       f[16];
} r128Vertex, *r128VertexPtr;

typedef struct {
   GLvector1ui    clipped_elements;
   r128VertexPtr  verts;
   int            last_vert;
   GLuint        *primitive;
   GLuint        *next_primitive;
   void          *vert_store;
   GLuint         size;
} *r128VertexBufferPtr;

#define R128_DRIVER_DATA(vb) ((r128VertexBufferPtr)((vb)->driver_data))

#define R128_SPEC_BIT       0x01
#define R128_FOG_BIT        0x02
#define R128_ALPHA_BIT      0x04 /* GL_BLEND, not used */
#define R128_TEX1_BIT       0x08
#define R128_TEX0_BIT       0x10        
#define R128_RGBA_BIT       0x20
#define R128_WIN_BIT        0x40

extern void r128SetupInit(void);
extern void r128ChooseRasterSetupFunc(GLcontext *ctx);
extern void r128DDRegisterVB(struct vertex_buffer *VB);
extern void r128DDUnregisterVB(struct vertex_buffer *VB);

#endif
#endif /* _R128_VB_H_ */
