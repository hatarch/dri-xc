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
 *    Keith Whitwell <keithw@valinux.com>
 */

#ifdef XF86DRI

#include "api_compat.h"
#include "glapi.h"

/* In some applications (the dri drivers, specifically), core mesa is
 * divorced from the dispatch layer in libGL.so, which contains
 * entrypoints like glVertex3f, etc.
 *
 * It is possible to imagine a situation where a new DRI driver
 * containing new extensions is used with an old libGL.so, which lacks
 * the extension entrypoints.  Thus, if mesa ever calls these
 * functions, then there is a problem as they won't be present in the
 * old libGL.so.
 */

static void GLAPIENTRY _init_FogCoordfEXT( GLfloat f )
{
   _compat_FogCoordfEXT = _glapi_get_proc_address( "glFogCoordfEXT ");
   _compat_FogCoordfEXT( f );
}

static void GLAPIENTRY _init_SecondaryColor3fvEXT( const GLfloat *v )
{
   _compat_SecondaryColor3fvEXT = 
      _glapi_get_proc_address( "glSecondaryColor3fvEXT" );
   _compat_SecondaryColor3fvEXT( v );
}

static void GLAPIENTRY _init_SecondaryColor3fEXT( GLfloat a, 
						  GLfloat b,
						  GLfloat c )
{
   _compat_SecondaryColor3fEXT = 
      _glapi_get_proc_address( "glSecondaryColor3fEXT" );
   _compat_SecondaryColor3fEXT( a, b, c );
}

static void GLAPIENTRY _init_SecondaryColor3ubEXT( GLubyte a,
						   GLubyte b,
						   GLubyte c )
{
   _compat_SecondaryColor3ubEXT = 
      _glapi_get_proc_address( "glSecondaryColor3ubEXT" );
   _compat_SecondaryColor3ubEXT( a, b, c );
}

void (GLAPIENTRY *_compat_FogCoordfEXT)( GLfloat ) = 
_init_FogCoordfEXT;

void (GLAPIENTRY *_compat_SecondaryColor3fvEXT)( const GLfloat * ) = 
_init_SecondaryColor3fvEXT;

void (GLAPIENTRY *_compat_SecondaryColor3fEXT)( GLfloat, GLfloat, GLfloat ) = 
_init_SecondaryColor3fEXT;

void (GLAPIENTRY *_compat_SecondaryColor3ubEXT)( GLubyte, GLubyte, GLubyte ) =
_init_SecondaryColor3ubEXT;

#else
void _api_compat_dummy( void )
{
}
#endif
