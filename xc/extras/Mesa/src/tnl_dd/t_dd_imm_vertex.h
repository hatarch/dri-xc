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

/* Template for immediate mode vertices.
 */


static void TAG(save_vertex)( GLcontext *ctx, TNL_VERTEX *v )
{
   LOCAL_VARS;

#if (IND & VTX_NORMAL)
   COPY_FLOAT( v->normal[0], CURRENT_NORMAL( 0 ) );
   COPY_FLOAT( v->normal[1], CURRENT_NORMAL( 1 ) );
   COPY_FLOAT( v->normal[2], CURRENT_NORMAL( 2 ) );
#endif

#if (IND & VTX_RGBA)
#ifdef COLOR_IS_FLOAT
   COPY_4FV( v->color, (GLfloat *)&(CURRENT_COLOR) );
#else
   COPY_4UBV( v->color, (GLubyte *)&(CURRENT_COLOR) );
#endif
#endif

#if (IND & VTX_SPEC)
   COPY_4UBV( v->specular, (GLubyte *)&(CURRENT_SPECULAR) );
#endif

#if (IND & VTX_TEX0)
   COPY_FLOAT( v->texture[0][0], CURRENT_TEXTURE( 0, 0 ) );
   COPY_FLOAT( v->texture[0][1], CURRENT_TEXTURE( 0, 1 ) );
   COPY_FLOAT( v->texture[0][2], CURRENT_TEXTURE( 0, 2 ) );
   COPY_FLOAT( v->texture[0][3], CURRENT_TEXTURE( 0, 3 ) );
#endif

#if (IND & VTX_TEX1)
   COPY_FLOAT( v->texture[1][0], CURRENT_TEXTURE( 1, 0 ) );
   COPY_FLOAT( v->texture[1][1], CURRENT_TEXTURE( 1, 1 ) );
   COPY_FLOAT( v->texture[1][2], CURRENT_TEXTURE( 1, 2 ) );
   COPY_FLOAT( v->texture[1][3], CURRENT_TEXTURE( 1, 3 ) );
#endif

   FLUSH_VERTEX;
}

static void TAG(interpolate_vertex)( GLfloat t,
				     TNL_VERTEX *O,
				     const TNL_VERTEX *I,
				     const TNL_VERTEX *J )
{
   O->clip[0] = LINTERP( t, I->clip[0], J->clip[0] );
   O->clip[1] = LINTERP( t, I->clip[1], J->clip[1] );
   O->clip[2] = LINTERP( t, I->clip[2], J->clip[2] );
   O->clip[3] = LINTERP( t, I->clip[3], J->clip[3] );

#if (IND & VTX_NORMAL)
   O->normal[0] = LINTERP( t, I->normal[0], J->normal[0] );
   O->normal[1] = LINTERP( t, I->normal[1], J->normal[1] );
   O->normal[2] = LINTERP( t, I->normal[2], J->normal[2] );
#endif

#if (IND & VTX_RGBA)
      INTERP_RGBA( t, O->color, I->color, J->color );
#endif

#if (IND & VTX_SPEC)
      INTERP_RGBA( t, O->specular, I->specular, J->specular );
#endif

#if (IND & VTX_TEX0)
   O->texture[0][0] = LINTERP( t, I->texture[0][0], J->texture[0][0] );
   O->texture[0][1] = LINTERP( t, I->texture[0][1], J->texture[0][1] );
   O->texture[0][2] = LINTERP( t, I->texture[0][2], J->texture[0][2] );
   O->texture[0][3] = LINTERP( t, I->texture[0][3], J->texture[0][3] );
#endif

#if (IND & VTX_TEX1)
   O->texture[1][0] = LINTERP( t, I->texture[1][0], J->texture[1][0] );
   O->texture[1][1] = LINTERP( t, I->texture[1][1], J->texture[1][1] );
   O->texture[1][2] = LINTERP( t, I->texture[1][2], J->texture[1][2] );
   O->texture[1][3] = LINTERP( t, I->texture[1][3], J->texture[1][3] );
#endif
}

static void TAG(init_vert)( void )
{
   vert_tab[IND].save_vertex = TAG(save_vertex);
   vert_tab[IND].interpolate_vertex = TAG(interpolate_vertex);
}

#ifndef PRESERVE_VERTEX_DEFS
#undef LOCAL_VARS
#undef CURRENT_NORMAL
#undef CURRENT_COLOR
#undef COLOR_IS_FLOAT
#undef CURRENT_SPECULAR
#undef CURRENT_TEXTURE
#undef FLUSH_VERTEX
#endif
#undef PRESERVE_VERTEX_DEFS
#undef IND
#undef TAG
