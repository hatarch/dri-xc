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

/* Template for immediate mode texture coordinate functions.
 */

#ifndef DO_PROJ_TEX
#define DO_PROJ_TEX
#endif

#if defined(USE_IEEE)
#define TYPE GLuint
#define ZERO 0
#define ONE IEEE_ONE
#else
#define TYPE GLfloat
#define ZERO 0.0
#define ONE 1.0
#endif

#define TEXCOORD1( s )							\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( 0 ));				\
   COPY_FLOAT( tc[0], s );						\
   tc[1] = ZERO;							\
   tc[2] = ZERO;							\
   tc[3] = ONE;								\
}

#define TEXCOORD2( s, t )						\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( 0 ));				\
   COPY_FLOAT( tc[0], s );						\
   COPY_FLOAT( tc[1], t );						\
   tc[2] = ZERO;							\
   tc[3] = ONE;								\
}

#define TEXCOORD3( s, t, r )						\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( 0 ));				\
   COPY_FLOAT( tc[0], s );						\
   COPY_FLOAT( tc[1], t );						\
   COPY_FLOAT( tc[2], r );						\
   tc[3] = ONE;								\
}

#define TEXCOORD4( s, t, r, q )						\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( 0 ));				\
   COPY_FLOAT( tc[0], s );						\
   COPY_FLOAT( tc[1], t );						\
   COPY_FLOAT( tc[2], r );						\
   COPY_FLOAT( tc[3], q );						\
}


#define MULTI_TEXCOORD1( unit, s )					\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( unit ));			\
   COPY_FLOAT( tc[0], s );						\
   tc[1] = ZERO;							\
   tc[2] = ZERO;							\
   tc[3] = ONE;								\
}

#define MULTI_TEXCOORD2( unit, s, t )					\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( unit ));			\
   COPY_FLOAT( tc[0], s );						\
   COPY_FLOAT( tc[1], t );						\
   tc[2] = ZERO;							\
   tc[3] = ONE;								\
}

#define MULTI_TEXCOORD3( unit, s, t, r )				\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( unit ));			\
   COPY_FLOAT( tc[0], s );						\
   COPY_FLOAT( tc[1], t );						\
   COPY_FLOAT( tc[2], r );						\
   tc[3] = ONE;								\
}

#define MULTI_TEXCOORD4( unit, s, t, r, q )				\
{									\
   TYPE *tc = (TYPE *) &(CURRENT_TEXTURE( unit ));			\
   COPY_FLOAT( tc[0], s );						\
   COPY_FLOAT( tc[1], t );						\
   COPY_FLOAT( tc[2], r );						\
   COPY_FLOAT( tc[3], q );						\
}


static void TAG(TexCoord1f)( GLfloat s )
{
   GET_CURRENT;
   TEXCOORD1( s );
}

static void TAG(TexCoord1fv)( const GLfloat *v )
{
   GET_CURRENT;
   TEXCOORD1( v[0] );
}

static void TAG(TexCoord2f)( GLfloat s, GLfloat t )
{
   GET_CURRENT;
   TEXCOORD2( s, t );
}

static void TAG(TexCoord2fv)( const GLfloat *v )
{
   GET_CURRENT;
   TEXCOORD2( v[0], v[1] );
}

static void TAG(TexCoord3f)( GLfloat s, GLfloat t, GLfloat r )
{
   GET_CURRENT;
   TEXCOORD3( s, t, r );
}

static void TAG(TexCoord3fv)( const GLfloat *v )
{
   GET_CURRENT;
   TEXCOORD3( v[0], v[1], v[2] );
}


static void TAG(MultiTexCoord1fARB)( GLenum target, GLfloat s )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD1( unit, s );
   }
}

static void TAG(MultiTexCoord1fvARB)( GLenum target, const GLfloat *v )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD1( unit, v[0] );
   }
}

static void TAG(MultiTexCoord2fARB)( GLenum target, GLfloat s, GLfloat t )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD2( unit, s, t );
   }
}

static void TAG(MultiTexCoord2fvARB)( GLenum target, const GLfloat *v )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD2( unit, v[0], v[1] );
   }
}

static void TAG(MultiTexCoord3fARB)( GLenum target, GLfloat s,
				     GLfloat t, GLfloat r )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD3( unit, s, t, r );
   }
}

static void TAG(MultiTexCoord3fvARB)( GLenum target, const GLfloat *v )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD3( unit, v[0], v[1], v[2] );
   }
}


/* =============================================================
 * Non-projected texture vertex format:
 */

static void TAG(TexCoord4f)( GLfloat s, GLfloat t, GLfloat r, GLfloat q )
{
   GET_CURRENT;
   DO_PROJ_TEX;
   TEXCOORD4( s, t, r, q );
}

static void TAG(TexCoord4fv)( const GLfloat *v )
{
   GET_CURRENT;
   DO_PROJ_TEX;
   TEXCOORD4( v[0], v[1], v[2], v[3] );
}


static void TAG(MultiTexCoord4fARB)( GLenum target, GLfloat s,
				     GLfloat t, GLfloat r, GLfloat q )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      DO_PROJ_TEX;
      MULTI_TEXCOORD4( unit, s, t, r, q );
   }
}

static void TAG(MultiTexCoord4fvARB)( GLenum target, const GLfloat *v )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      DO_PROJ_TEX;
      MULTI_TEXCOORD4( unit, v[0], v[1], v[2], v[3] );
   }
}


/* =============================================================
 * Projected texture vertex format:
 */

static void TAG(proj_TexCoord4f)( GLfloat s, GLfloat t, GLfloat r, GLfloat q )
{
   GET_CURRENT;
   TEXCOORD4( s, t, r, q );
}

static void TAG(proj_TexCoord4fv)( const GLfloat *v )
{
   GET_CURRENT;
   TEXCOORD4( v[0], v[1], v[2], v[3] );
}


static void TAG(proj_MultiTexCoord4fARB)( GLenum target, GLfloat s,
					  GLfloat t, GLfloat r, GLfloat q )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD4( unit, s, t, r, q );
   }
}

static void TAG(proj_MultiTexCoord4fvARB)( GLenum target, const GLfloat *v )
{
   GET_CURRENT;
   GLuint unit = (GLuint)target - (GLuint)GL_TEXTURE0_ARB;

   if ( unit < NUM_TEXTURE_UNITS ) {
      MULTI_TEXCOORD4( unit, v[0], v[1], v[2], v[3] );
   }
}


/* =============================================================
 * Projected texture helper functions:
 */

static void TAG(install_exec_tex4)( GLcontext *ctx )
{
   ctx->Exec->TexCoord4f = TAG(TexCoord4f);
   ctx->Exec->TexCoord4fv = TAG(TexCoord4fv);
   ctx->Exec->MultiTexCoord4fARB = TAG(MultiTexCoord4fARB);
   ctx->Exec->MultiTexCoord4fvARB = TAG(MultiTexCoord4fvARB);
}

static void TAG(install_exec_proj_tex4)( GLcontext *ctx )
{
   ctx->Exec->TexCoord4f = TAG(proj_TexCoord4f);
   ctx->Exec->TexCoord4fv = TAG(proj_TexCoord4fv);
   ctx->Exec->MultiTexCoord4fARB = TAG(proj_MultiTexCoord4fARB);
   ctx->Exec->MultiTexCoord4fvARB = TAG(proj_MultiTexCoord4fvARB);
}


#undef GET_CURRENT
#undef CURRENT_TEXTURE
#undef NUM_TEXTURE_UNITS
#undef DO_PROJ_TEX
#undef TAG
