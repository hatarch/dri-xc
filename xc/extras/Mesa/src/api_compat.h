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

#ifndef API_COMPAT_H
#define API_COMPAT_H

#ifdef XF86DRI

#include "mtypes.h"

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
extern void (GLAPIENTRY *_compat_FogCoordfEXT)( const GLfloat );
extern void (GLAPIENTRY *_compat_SecondaryColor3fvEXT)( const GLfloat * );
extern void (GLAPIENTRY *_compat_SecondaryColor3fEXT)( GLfloat, 
						       GLfloat, GLfloat );
extern void (GLAPIENTRY *_compat_SecondaryColor3ubEXT)( GLubyte, 
							GLubyte, GLubyte );

#else

/* Otherwise, just alias these to the GL entrypoints.
 */
#define _compat_FogCoordfEXT glFogCoordfEXT
#define _compat_SecondaryColor3fvEXT glSecondaryColor3fvEXT
#define _compat_SecondaryColor3fEXT glSecondaryColor3fEXT
#define _compat_SecondaryColor3ubEXT glSecondaryColor3ubEXT

#endif
#endif
