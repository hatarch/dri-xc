/* $Id$ */

/*
 * Mesa 3-D graphics library
 * Version:  3.5
 *
 * Copyright (C) 1999-2001  Brian Paul   All Rights Reserved.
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
 * BRIAN PAUL BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN
 * AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN
 * CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 *
 * Authors:
 *    Gareth Hughes <gareth@valinux.com>
 */

/* Template for immediate mode vertex functions.
 *
 * NOTE: These are just hacked up versions.  The transform, cliptest and
 * (currently missing) projection will be handled by separate functions.
 * Need to get it working and time this first...
 */

#define DBG 0

#if defined(USE_IEEE)
#define TYPE GLuint
#define ZERO 0
#define ONE IEEE_ONE
#else
#define TYPE GLfloat
#define ZERO 0.0
#define ONE 1.0
#endif

#define VERTEX2( x, y )							\
{									\
   TYPE *__obj = (TYPE *) &(CURRENT_VERTEX);				\
   COPY_FLOAT( __obj[0], x );						\
   COPY_FLOAT( __obj[1], y );						\
   __obj[2] = ZERO;							\
   __obj[3] = ONE;							\
}

#define VERTEX3( x, y, z )						\
{									\
   TYPE *__obj = (TYPE *) &(CURRENT_VERTEX);				\
   COPY_FLOAT( __obj[0], x );						\
   COPY_FLOAT( __obj[1], y );						\
   COPY_FLOAT( __obj[2], z );						\
   __obj[3] = ONE;							\
}

#define VERTEX4( x, y, z, w )						\
{									\
   TYPE *__obj = (TYPE *) &(CURRENT_VERTEX);				\
   COPY_FLOAT( __obj[0], x );						\
   COPY_FLOAT( __obj[1], y );						\
   COPY_FLOAT( __obj[2], z );						\
   COPY_FLOAT( __obj[3], w );						\
}


static void TAG(Vertex2f)( GLfloat ox, GLfloat oy )
{
   GET_CURRENT_VERTEX;
   VERTEX2( ox, oy );

   if ( DBG ) fprintf( stderr, __FUNCTION__ "\n" );

   {
      const GLfloat * const m = ctx->_ModelProjectMatrix.m;
      v->clip[0] = m[0] * ox + m[4] * oy + m[12];
      v->clip[1] = m[1] * ox + m[5] * oy + m[13];
      v->clip[2] = m[2] * ox + m[6] * oy + m[14];
      v->clip[2] = m[3] * ox + m[7] * oy + m[15];
   }

   {
      GLubyte mask = 0;
      if ( v->clip[0] >  v->clip[3] ) mask |= CLIP_RIGHT_BIT;
      if ( v->clip[0] < -v->clip[3] ) mask |= CLIP_LEFT_BIT;
      if ( v->clip[1] >  v->clip[3] ) mask |= CLIP_TOP_BIT;
      if ( v->clip[1] < -v->clip[3] ) mask |= CLIP_BOTTOM_BIT;
      if ( v->clip[2] >  v->clip[3] ) mask |= CLIP_FAR_BIT;
      if ( v->clip[2] < -v->clip[3] ) mask |= CLIP_NEAR_BIT;
      v->mask = mask;
   }

   SAVE_VERTEX;
}

static void TAG(Vertex2fv)( const GLfloat *obj )
{
   GET_CURRENT_VERTEX;
   VERTEX2( obj[0], obj[1] );

   {
      const GLfloat * const m = ctx->_ModelProjectMatrix.m;
      v->clip[0] = m[0] * obj[0] + m[4] * obj[1] + m[12];
      v->clip[1] = m[1] * obj[0] + m[5] * obj[1] + m[13];
      v->clip[2] = m[2] * obj[0] + m[6] * obj[1] + m[14];
      v->clip[3] = m[3] * obj[0] + m[7] * obj[1] + m[15];
   }

   {
      GLubyte mask = 0;
      if ( v->clip[0] >  v->clip[3] ) mask |= CLIP_RIGHT_BIT;
      if ( v->clip[0] < -v->clip[3] ) mask |= CLIP_LEFT_BIT;
      if ( v->clip[1] >  v->clip[3] ) mask |= CLIP_TOP_BIT;
      if ( v->clip[1] < -v->clip[3] ) mask |= CLIP_BOTTOM_BIT;
      if ( v->clip[2] >  v->clip[3] ) mask |= CLIP_FAR_BIT;
      if ( v->clip[2] < -v->clip[3] ) mask |= CLIP_NEAR_BIT;
      v->mask = mask;
   }

   SAVE_VERTEX;
}


static void TAG(Vertex3f)( GLfloat ox, GLfloat oy, GLfloat oz )
{
   GET_CURRENT_VERTEX;
   VERTEX3( ox, oy, oz );

   {
      const GLfloat * const m = ctx->_ModelProjectMatrix.m;
      v->clip[0] = m[0] * ox + m[4] * oy + m[8]  * oz + m[12];
      v->clip[1] = m[1] * ox + m[5] * oy + m[9]  * oz + m[13];
      v->clip[2] = m[2] * ox + m[6] * oy + m[10] * oz + m[14];
      v->clip[3] = m[3] * ox + m[7] * oy + m[11] * oz + m[15];
   }

   {
      GLubyte mask = 0;
      if ( v->clip[0] >  v->clip[3] ) mask |= CLIP_RIGHT_BIT;
      if ( v->clip[0] < -v->clip[3] ) mask |= CLIP_LEFT_BIT;
      if ( v->clip[1] >  v->clip[3] ) mask |= CLIP_TOP_BIT;
      if ( v->clip[1] < -v->clip[3] ) mask |= CLIP_BOTTOM_BIT;
      if ( v->clip[2] >  v->clip[3] ) mask |= CLIP_FAR_BIT;
      if ( v->clip[2] < -v->clip[3] ) mask |= CLIP_NEAR_BIT;
      v->mask = mask;
   }

   SAVE_VERTEX;
}

static void TAG(Vertex3fv)( const GLfloat *obj )
{
   GET_CURRENT_VERTEX;
   VERTEX3( obj[0], obj[1], obj[2] );

   {
      const GLfloat * const m = ctx->_ModelProjectMatrix.m;
      v->clip[0] = m[0] * obj[0] + m[4] * obj[1] + m[8]  * obj[2] + m[12];
      v->clip[1] = m[1] * obj[0] + m[5] * obj[1] + m[9]  * obj[2] + m[13];
      v->clip[2] = m[2] * obj[0] + m[6] * obj[1] + m[10] * obj[2] + m[14];
      v->clip[3] = m[3] * obj[0] + m[7] * obj[1] + m[11] * obj[2] + m[15];
   }

   {
      GLubyte mask = 0;
      if ( v->clip[0] >  v->clip[3] ) mask |= CLIP_RIGHT_BIT;
      if ( v->clip[0] < -v->clip[3] ) mask |= CLIP_LEFT_BIT;
      if ( v->clip[1] >  v->clip[3] ) mask |= CLIP_TOP_BIT;
      if ( v->clip[1] < -v->clip[3] ) mask |= CLIP_BOTTOM_BIT;
      if ( v->clip[2] >  v->clip[3] ) mask |= CLIP_FAR_BIT;
      if ( v->clip[2] < -v->clip[3] ) mask |= CLIP_NEAR_BIT;
      v->mask = mask;
   }

   SAVE_VERTEX;
}


static void TAG(Vertex4f)( GLfloat ox, GLfloat oy, GLfloat oz, GLfloat ow )
{
   GET_CURRENT_VERTEX;
   VERTEX4( ox, oy, oz, ow );

   {
      const GLfloat * const m = ctx->_ModelProjectMatrix.m;
      v->clip[0] = m[0] * ox + m[4] * oy + m[8]  * oz + m[12] * ow;
      v->clip[1] = m[1] * ox + m[5] * oy + m[9]  * oz + m[13] * ow;
      v->clip[2] = m[2] * ox + m[6] * oy + m[10] * oz + m[14] * ow;
      v->clip[3] = m[3] * ox + m[7] * oy + m[11] * oz + m[15] * ow;
   }

   {
      GLubyte mask = 0;
      if ( v->clip[0] >  v->clip[3] ) mask |= CLIP_RIGHT_BIT;
      if ( v->clip[0] < -v->clip[3] ) mask |= CLIP_LEFT_BIT;
      if ( v->clip[1] >  v->clip[3] ) mask |= CLIP_TOP_BIT;
      if ( v->clip[1] < -v->clip[3] ) mask |= CLIP_BOTTOM_BIT;
      if ( v->clip[2] >  v->clip[3] ) mask |= CLIP_FAR_BIT;
      if ( v->clip[2] < -v->clip[3] ) mask |= CLIP_NEAR_BIT;
      v->mask = mask;
   }

   SAVE_VERTEX;
}

static void TAG(Vertex4fv)( const GLfloat *obj )
{
   GET_CURRENT_VERTEX;
   VERTEX4( obj[0], obj[1], obj[2], obj[3] );

   {
      const GLfloat * const m = ctx->_ModelProjectMatrix.m;
      v->clip[0] = m[0] * obj[0] + m[4] * obj[1] + m[8]  * obj[2] + m[12] * obj[3];
      v->clip[1] = m[1] * obj[0] + m[5] * obj[1] + m[9]  * obj[2] + m[13] * obj[3];
      v->clip[2] = m[2] * obj[0] + m[6] * obj[1] + m[10] * obj[2] + m[14] * obj[3];
      v->clip[3] = m[3] * obj[0] + m[7] * obj[1] + m[11] * obj[2] + m[15] * obj[3];
   }

   {
      GLubyte mask = 0;
      if ( v->clip[0] >  v->clip[3] ) mask |= CLIP_RIGHT_BIT;
      if ( v->clip[0] < -v->clip[3] ) mask |= CLIP_LEFT_BIT;
      if ( v->clip[1] >  v->clip[3] ) mask |= CLIP_TOP_BIT;
      if ( v->clip[1] < -v->clip[3] ) mask |= CLIP_BOTTOM_BIT;
      if ( v->clip[2] >  v->clip[3] ) mask |= CLIP_FAR_BIT;
      if ( v->clip[2] < -v->clip[3] ) mask |= CLIP_NEAR_BIT;
      v->mask = mask;
   }

   SAVE_VERTEX;
}



#ifndef PRESERVE_VERTEX_DEFS
#undef GET_CURRENT
#undef GET_CURRENT_VERTEX
#undef CURRENT_VERTEX
#undef SAVE_VERTEX
#endif
#undef PRESERVE_VERTEX_DEFS
#undef IND
#undef TAG
