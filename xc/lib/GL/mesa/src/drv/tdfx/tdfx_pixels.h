/* $XFree86$ */ /* -*- c-basic-offset: 3 -*- */

/*
 * Authors:
 *
 * Hacked by:
 *   Gareth Hughes <gareth@valinux.com>
 *
 */

#ifndef __TDFX_PIXELS_H__
#define __TDFX_PIXELS_H__

#ifdef GLX_DIRECT_RENDERING

#include "context.h"

extern GLboolean
tdfx_bitmap_R5G6B5( GLcontext *ctx, GLint px, GLint py,
		    GLsizei width, GLsizei height,
		    const struct gl_pixelstore_attrib *unpack,
		    const GLubyte *bitmap );

extern GLboolean
tdfx_bitmap_R8G8B8A8( GLcontext *ctx, GLint px, GLint py,
		      GLsizei width, GLsizei height,
		      const struct gl_pixelstore_attrib *unpack,
		      const GLubyte *bitmap );

extern GLboolean
tdfx_readpixels_R5G6B5( GLcontext *ctx, GLint x, GLint y,
			GLsizei width, GLsizei height,
			GLenum format, GLenum type,
			const struct gl_pixelstore_attrib *packing,
			GLvoid *dstImage );

extern GLboolean
tdfx_readpixels_R8G8B8A8( GLcontext *ctx, GLint x, GLint y,
			  GLsizei width, GLsizei height,
			  GLenum format, GLenum type,
			  const struct gl_pixelstore_attrib *packing,
			  GLvoid *dstImage );

extern GLboolean
tdfx_drawpixels_R8G8B8A8( GLcontext *ctx, GLint x, GLint y,
			  GLsizei width, GLsizei height,
			  GLenum format, GLenum type,
			  const struct gl_pixelstore_attrib *unpack,
			  const GLvoid *pixels );

extern GLboolean
tdfx_drawpixels_R8G8B8A8_v2( GLcontext *ctx, GLint x, GLint y,
			     GLsizei width, GLsizei height,
			     GLenum format, GLenum type,
			     const struct gl_pixelstore_attrib *unpack,
			     const GLvoid *pixels );

#endif
#endif
