/* $XFree86$ */ /* -*- mode: c; c-basic-offset: 3 -*- */
/*
 * DRI/Mesa Hardware Device Driver for ATI 3D Rage Pro
 * Copyright (C) 2000 Gareth Hughes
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
 * WITTAWAT YAMWONG, OR ANY OTHER CONTRIBUTORS BE LIABLE FOR ANY CLAIM,
 * DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR
 * OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE
 * OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
 */

/*
 * Authors:
 *   Gareth Hughes <gareth@valinux.com>
 *
 * Based on code by:
 *   Keith Whitwell <keithw@valinux.com>
 */


static const GLubyte *mach64DDGetString( GLcontext *ctx, GLenum name )
{
   switch ( name ) {
   case GL_VENDOR:
      return "Gareth Hughes, VA Linux Systems Inc.";
   case GL_RENDERER:
      return "Mesa DRI Mach64 20000903 (Rage Pro)";
   default:
      return 0;
   }
}

static GLint mach64GetParameteri( const GLcontext *ctx, GLint param )
{
   switch ( param ) {
   case DD_HAVE_HARDWARE_FOG:
      return 1;
   default:
      return 0;
   }
}

static void mach64BufferSize( GLcontext *ctx, GLuint *width, GLuint *height )
{
   mach64ContextPtr mach64ctx = MACH64_CONTEXT( ctx );

   *width = mach64ctx->driDrawable->w;
   *height = mach64ctx->driDrawable->h;
}

void mach64DDInitExtensions( GLcontext *ctx )
{

}

void mach64DDInitDriverFuncs( GLcontext *ctx )
{

}
