/* -*- mode: c; c-basic-offset: 3 -*-
 *
 * Copyright 2000 Gareth Hughes
 * All Rights Reserved.
 *
 * Permission is hereby granted, free of charge, to any person obtaining a
 * copy of this software and associated documentation files (the "Software"),
 * to deal in the Software without restriction, including without limitation
 * the rights to use, copy, modify, merge, publish, distribute, sublicense,
 * and/or sell copies of the Software, and to permit persons to whom the
 * Software is furnished to do so, subject to the following conditions:
 *
 * The above copyright notice and this permission notice (including the next
 * paragraph) shall be included in all copies or substantial portions of the
 * Software.
 *
 * THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 * IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 * FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT.  IN NO EVENT SHALL
 * GARETH HUGHES BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER
 * IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */
/* $XFree86$ */

/*
 * Authors:
 *	Gareth Hughes <gareth@valinux.com>
 *
 */

static __inline void TAG(triangle)( GLcontext *ctx,
				    GLuint e0, GLuint e1, GLuint e2,
				    GLuint pv )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   struct vertex_buffer *VB = ctx->VB;
   mach64VertexPtr mach64verts = MACH64_DRIVER_DATA(VB)->verts;
   mach64Vertex *v[3];

#if (IND & MACH64_OFFSET_BIT)
   GLfloat offset;
   GLfloat z[3];
#endif

#if (IND & MACH64_TWOSIDE_BIT)
   GLuint c[3];
#endif

   v[0] = &mach64verts[e0];
   v[1] = &mach64verts[e1];
   v[2] = &mach64verts[e2];

#if (IND & MACH64_TWOSIDE_BIT)
   c[0] = v[0]->ui[4];
   c[1] = v[1]->ui[4];
   c[2] = v[2]->ui[4];
#endif

#if (IND & (MACH64_TWOSIDE_BIT | MACH64_OFFSET_BIT))
   {
      GLfloat ex = v[0]->v.x - v[2]->v.x;
      GLfloat ey = v[0]->v.y - v[2]->v.y;
      GLfloat fx = v[1]->v.x - v[2]->v.x;
      GLfloat fy = v[1]->v.y - v[2]->v.y;
      GLfloat cc = ex*fy - ey*fx;

#if (IND & MACH64_TWOSIDE_BIT)
      {
	 GLuint  facing        = (cc > 0.0) ^ ctx->Polygon.FrontBit;
	 GLubyte (*vbcolor)[4] = VB->Color[facing]->data;
	 if (IND & MACH64_FLAT_BIT) {
	    MACH64_COLOR( (char *)&v[0]->ui[4], vbcolor[pv] );
	    v[2]->ui[4] = v[1]->ui[4] = v[0]->ui[4];
	 } else {
	    MACH64_COLOR( (char *)&v[0]->ui[4], vbcolor[e0] );
	    MACH64_COLOR( (char *)&v[1]->ui[4], vbcolor[e1] );
	    MACH64_COLOR( (char *)&v[2]->ui[4], vbcolor[e2] );
	 }
      }
#endif

#if (IND & MACH64_OFFSET_BIT)
      {
	 offset = ctx->Polygon.OffsetUnits * mmesa->depth_scale;
	 z[0] = v[0]->v.z;
	 z[1] = v[1]->v.z;
	 z[2] = v[2]->v.z;
	 if ( cc * cc > 1e-16 ) {
	    GLfloat ez	= z[0] - z[2];
	    GLfloat fz	= z[1] - z[2];
	    GLfloat a	= ey*fz - ez*fy;
	    GLfloat b	= ez*fx - ex*fz;
	    GLfloat ic	= 1.0 / cc;
	    GLfloat ac	= a * ic;
	    GLfloat bc	= b * ic;
	    if ( ac < 0.0f ) ac = -ac;
	    if ( bc < 0.0f ) bc = -bc;
	    offset += MAX2( ac, bc ) * ctx->Polygon.OffsetFactor;
	 }
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
      }
#endif
   }
#endif

   mach64_draw_triangle( mmesa, v[0], v[1], v[2] );

#if (IND & MACH64_OFFSET_BIT)
   v[0]->v.z = z[0];
   v[1]->v.z = z[1];
   v[2]->v.z = z[2];
#endif

#if (IND & MACH64_TWOSIDE_BIT)
   v[0]->ui[4] = c[0];
   v[1]->ui[4] = c[1];
   v[2]->ui[4] = c[2];
#endif
}


static void TAG(quad)( GLcontext *ctx,
		       GLuint e0, GLuint e1, GLuint e2, GLuint e3,
		       GLuint pv )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   struct vertex_buffer *VB = ctx->VB;
   mach64VertexPtr mach64verts = MACH64_DRIVER_DATA(VB)->verts;
   mach64Vertex *v[4];

#if (IND & MACH64_OFFSET_BIT)
   GLfloat offset;
   GLfloat z[4];
#endif

#if (IND & MACH64_TWOSIDE_BIT)
   int c[4];
#endif

   v[0] = &mach64verts[e0];
   v[1] = &mach64verts[e1];
   v[2] = &mach64verts[e2];
   v[3] = &mach64verts[e3];

#if (IND & MACH64_TWOSIDE_BIT)
   c[0] = v[0]->ui[4];
   c[1] = v[1]->ui[4];
   c[2] = v[2]->ui[4];
   c[3] = v[3]->ui[4];
#endif

#if (IND & (MACH64_TWOSIDE_BIT | MACH64_OFFSET_BIT))
   {
      GLfloat ex = v[0]->v.x - v[2]->v.x;
      GLfloat ey = v[0]->v.y - v[2]->v.y;
      GLfloat fx = v[1]->v.x - v[2]->v.x;
      GLfloat fy = v[1]->v.y - v[2]->v.y;
      GLfloat cc = ex*fy - ey*fx;

#if (IND & MACH64_TWOSIDE_BIT)
      {
	 GLuint  facing        = (cc > 0.0) ^ ctx->Polygon.FrontBit;
	 GLubyte (*vbcolor)[4] = VB->Color[facing]->data;
	 if ( IND & MACH64_FLAT_BIT ) {
	    MACH64_COLOR((char *)&v[0]->ui[4], vbcolor[pv]);
	    v[3]->ui[4] = v[2]->ui[4] = v[1]->ui[4] = v[0]->ui[4];
	 } else {
	    MACH64_COLOR((char *)&v[0]->ui[4], vbcolor[e0]);
	    MACH64_COLOR((char *)&v[1]->ui[4], vbcolor[e1]);
	    MACH64_COLOR((char *)&v[2]->ui[4], vbcolor[e2]);
	    MACH64_COLOR((char *)&v[3]->ui[4], vbcolor[e3]);
	 }
      }
#endif

#if (IND & MACH64_OFFSET_BIT)
      {
	 offset = ctx->Polygon.OffsetUnits * mmesa->depth_scale;
	 z[0] = v[0]->v.z;
	 z[1] = v[1]->v.z;
	 z[2] = v[2]->v.z;
	 z[3] = v[3]->v.z;
	 if ( cc * cc > 1e-16 ) {
	    GLfloat ez	= z[0] - z[2];
	    GLfloat fz	= z[1] - z[2];
	    GLfloat a	= ey*fz - ez*fy;
	    GLfloat b	= ez*fx - ex*fz;
	    GLfloat ic	= 1.0 / cc;
	    GLfloat ac	= a * ic;
	    GLfloat bc	= b * ic;
	    if ( ac < 0.0f ) ac = -ac;
	    if ( bc < 0.0f ) bc = -bc;
	    offset += MAX2( ac, bc ) * ctx->Polygon.OffsetFactor;
	 }
	 v[0]->v.z += offset;
	 v[1]->v.z += offset;
	 v[2]->v.z += offset;
	 v[3]->v.z += offset;
      }
#endif
   }
#endif

   mach64_draw_quad( mmesa, v[0], v[1], v[2], v[3] );

#if (IND & MACH64_OFFSET_BIT)
   v[0]->v.z = z[0];
   v[1]->v.z = z[1];
   v[2]->v.z = z[2];
   v[3]->v.z = z[3];
#endif

#if (IND & MACH64_TWOSIDE_BIT)
   v[0]->ui[4] = c[0];
   v[1]->ui[4] = c[1];
   v[2]->ui[4] = c[2];
   v[3]->ui[4] = c[3];
#endif
}


static void TAG(line)( GLcontext *ctx,
		       GLuint e0, GLuint e1,
		       GLuint pv )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   mach64VertexPtr mach64verts = MACH64_DRIVER_DATA(ctx->VB)->verts;
   GLfloat width = ctx->Line.Width;
   mach64Vertex *v[2];

#if (IND & MACH64_OFFSET_BIT)
   GLfloat offset;
   GLfloat z[2];
#endif
#if (IND & MACH64_TWOSIDE_BIT)
   int c[2];
#endif

   v[0] = &mach64verts[e0];
   v[1] = &mach64verts[e1];

#if (IND & MACH64_TWOSIDE_BIT)
   c[0] = v[0]->ui[4];
   c[1] = v[1]->ui[4];
#endif

#if (IND & MACH64_TWOSIDE_BIT)
   {
      GLubyte (*vbcolor)[4] = ctx->VB->ColorPtr->data;
      if ( IND & MACH64_FLAT_BIT ) {
	 MACH64_COLOR( (char *)&v[0]->ui[4], vbcolor[pv] );
	 v[1]->ui[4] = v[0]->ui[4];
      } else {
	 MACH64_COLOR( (char *)&v[0]->ui[4], vbcolor[e0] );
	 MACH64_COLOR( (char *)&v[1]->ui[4], vbcolor[e1] );
      }
   }
#endif

#if (IND & MACH64_OFFSET_BIT)
   offset = ctx->LineZoffset * mmesa->depth_scale;
   z[0] = v[0]->v.z;
   z[1] = v[1]->v.z;
   v[0]->v.z += offset;
   v[1]->v.z += offset;
#endif

   mach64_draw_line( mmesa, v[0], v[1], width );

#if (IND & MACH64_OFFSET_BIT)
   v[0]->v.z = z[0];
   v[1]->v.z = z[1];
#endif

#if (IND & MACH64_TWOSIDE_BIT)
   v[0]->ui[4] = c[0];
   v[1]->ui[4] = c[1];
#endif
}


static void TAG(points)( GLcontext *ctx,
			 GLuint first, GLuint last )
{
   mach64ContextPtr mmesa = MACH64_CONTEXT(ctx);
   struct vertex_buffer *VB = ctx->VB;
   mach64VertexPtr mach64verts = MACH64_DRIVER_DATA(VB)->verts;
   GLfloat size = ctx->Point.Size * 0.5;
   int i;

   for ( i = first ; i < last ; i++ ) {
      if ( VB->ClipMask[i] == 0 ) {
	 if ( IND & (MACH64_TWOSIDE_BIT|MACH64_OFFSET_BIT) ) {
	    mach64Vertex tmp0 = mach64verts[i];

	    if ( IND & MACH64_TWOSIDE_BIT ) {
	       GLubyte (*vbcolor)[4] = VB->ColorPtr->data;
	       MACH64_COLOR((char *)&tmp0.v.color, vbcolor[i]);
	    }
	    if ( IND & MACH64_OFFSET_BIT ) {
	       GLfloat offset = ctx->PointZoffset * mmesa->depth_scale;
	       tmp0.v.z += offset;
	    }
	    mach64_draw_point( mmesa, &tmp0, size );
	 } else
	    mach64_draw_point( mmesa, &mach64verts[i], size );
      }
   }
}


static void TAG(init)( void )
{
   rast_tab[IND].points		= TAG(points);
   rast_tab[IND].line		= TAG(line);
   rast_tab[IND].triangle	= TAG(triangle);
   rast_tab[IND].quad		= TAG(quad);
}

#undef IND
#undef TAG
